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
  // Prefer distinctive Chromium forks before generic Google Chrome / Chromium brands,
  // since forks (e.g. Helium) often retain Google Chrome / Chromium compatibility tokens.
  const preferredOrder = [
    ['Helium', 'Helium'],
    ['Brave', 'Brave'],
    ['Vivaldi', 'Vivaldi'],
    ['Opera', 'Opera'],
    ['Thorium', 'Thorium'],
    ['Arc', 'Arc'],
    ['Microsoft Edge', 'Microsoft Edge'],
    ['Google Chrome', 'Chrome'],
    ['Chromium', 'Chromium'],
  ];
  for (const [needle, labelName] of preferredOrder) {
    const match = brands.find((b) => b.brand && b.brand.toLowerCase().includes(needle.toLowerCase()));
    if (match) {
      baseName = labelName;
      version = match.version;
      break;
    }
  }

  if (baseName === 'Chromium') {
    const customBrand = brands.find((b) => b.brand && !/Not.?A.?Brand|Chromium|Google Chrome/i.test(b.brand));
    if (customBrand) {
      baseName = customBrand.brand;
      version = customBrand.version || version;
    }
  }

  if (!version) {
    const match = navigator.userAgent.match(/(?:Helium|Brave|Edg|OPR|Vivaldi|Chrome)\/(\d+(?:\.\d+)*)/);
    if (match) version = match[1];
  }

  const label = typeof vicinaeProfileLabel === 'string' ? vicinaeProfileLabel.trim() : '';
  const name = label ? `${baseName} (${label})` : baseName;

  return { id, name, version };
}
