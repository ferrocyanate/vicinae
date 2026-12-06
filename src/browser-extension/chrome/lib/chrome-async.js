// Promisified Chrome WebExtension helpers & permission normalization

export function chromeCall(fn, ...args) {
  return new Promise((resolve, reject) => {
    fn(...args, (result) => {
      const err = chrome.runtime.lastError;
      if (err) {
        reject(new Error(err.message || String(err)));
        return;
      }
      resolve(result);
    });
  });
}

export function toPermissionObject(permission) {
  if (permission === '<all_urls>' || permission === 'media') {
    return { origins: ['<all_urls>'] };
  }
  if (permission === 'downloads') {
    return { permissions: ['downloads', 'downloads.open'] };
  }
  return { permissions: [permission] };
}

export async function getGrantedPermissionsList() {
  const perms = await chromeCall((cb) => chrome.permissions.getAll(cb));
  const list = [...(perms?.permissions || [])];
  if (perms?.origins?.includes('<all_urls>')) {
    list.push('<all_urls>');
  }
  return list;
}

export async function hasPermission(permission) {
  return chromeCall((req, cb) => chrome.permissions.contains(req, cb), toPermissionObject(permission));
}

export async function detectBrowserIdentity() {
  const { vicinaeBrowserId, vicinaeProfileLabel } = await chromeCall(
    (keys, cb) => chrome.storage.local.get(keys, cb),
    ['vicinaeBrowserId', 'vicinaeProfileLabel'],
  );

  let id = vicinaeBrowserId;
  if (!id) {
    id = crypto.randomUUID();
    await chromeCall((obj, cb) => chrome.storage.local.set(obj, cb), { vicinaeBrowserId: id });
  }

  let baseName = 'Chromium';
  let version;
  const brands = navigator.userAgentData?.brands || [];
  const preferredOrder = ['Brave', 'Google Chrome', 'Vivaldi', 'Opera', 'Thorium', 'Helium', 'Chromium'];
  for (const candidate of preferredOrder) {
    const match = brands.find((b) => b.brand === candidate);
    if (match) {
      baseName = match.brand === 'Google Chrome' ? 'Chrome' : match.brand;
      version = match.version;
      break;
    }
  }

  if (!version) {
    const match = navigator.userAgent.match(/(?:Chrome|Edg|OPR|Brave)\/(\d+(?:\.\d+)*)/);
    if (match) version = match[1];
  }

  const label = typeof vicinaeProfileLabel === 'string' ? vicinaeProfileLabel.trim() : '';
  const name = label ? `${baseName} (${label})` : baseName;

  return { id, name, version };
}
