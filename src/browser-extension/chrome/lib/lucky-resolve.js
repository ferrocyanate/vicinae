// Chromium-native Google "I'm Feeling Lucky" resolver & Redirect Notice guard.
// Runs over Chrome's own HTTP/3 QUIC / BoringSSL network stack with the user's real cookies,
// aborting immediately on 302 Location so 0 bytes are downloaded from destination sites.

const LUCKY_CACHE_MAX = 128;
const LUCKY_CACHE_TTL_MS = 10 * 60 * 1000;
const LUCKY_FETCH_TIMEOUT_MS = 2200;
const LUCKY_FALLBACK_TTL_MS = 15 * 1000;
const GOOGLE_URL_PATTERN = '*://*.google.com/*';

const luckyCache = new Map(); // normalizedUrl -> { url, expiresAt }
const inFlightLucky = new Map(); // normalizedUrl -> Promise<{ targetUrl?: string, challenged: boolean }>
const activeFetchesByUrl = new Map(); // urlVariant -> fetchState
const luckyFallbackTabs = new Map(); // tabId -> expiresAt

let recentFallbackUntil = 0;

function safeHref(raw) {
  try {
    return new URL(raw).href;
  } catch {
    return raw;
  }
}

export function isGoogleMainSearchHost(hostLower) {
  return /^(?:www\.)?google\.(?:com|[a-z]{2,}(?:\.[a-z]{2})?)$/.test(hostLower);
}

export function isGoogleDomain(hostLower) {
  if (isGoogleMainSearchHost(hostLower)) return true;
  if (hostLower.endsWith('.google.com')) return true;
  return /^[a-z0-9-]+\.google\.[a-z]{2,}(?:\.[a-z]{2})?$/.test(hostLower);
}

export function isGoogleLuckyUrl(raw) {
  try {
    const u = new URL(raw);
    return isGoogleDomain(u.hostname.toLowerCase()) && u.searchParams.has('btnI');
  } catch {
    return false;
  }
}

function extractRawQueryParam(search, keyName) {
  if (!search || search.length < 2) return null;
  const trimmed = search.startsWith('?') ? search.slice(1) : search;
  for (const part of trimmed.split('&')) {
    const eq = part.indexOf('=');
    const k = eq >= 0 ? part.slice(0, eq) : part;
    if (k !== keyName) continue;
    const rawVal = eq >= 0 ? part.slice(eq + 1) : '';
    try {
      return decodeURIComponent(rawVal);
    } catch {
      return rawVal;
    }
  }
  return null;
}

export function classifyGoogleLuckyTarget(rawUrl, depth = 0) {
  if (depth >= 4 || !rawUrl || typeof rawUrl !== 'string') return { kind: 'invalid' };
  const trimmed = rawUrl.trim();
  if (!trimmed || trimmed.startsWith('#') || /^(?:javascript|data):/i.test(trimmed)) {
    return { kind: 'invalid' };
  }

  let u;
  try {
    u = new URL(trimmed, 'https://www.google.com/');
  } catch {
    return { kind: 'invalid' };
  }

  const proto = u.protocol.toLowerCase();
  if (proto !== 'http:' && proto !== 'https:') return { kind: 'invalid' };

  const host = u.hostname.toLowerCase();
  if (!host) return { kind: 'invalid' };

  if (isGoogleDomain(host)) {
    const path = u.pathname.toLowerCase();
    if (path === '/url') {
      const target = extractRawQueryParam(u.search, 'q') || extractRawQueryParam(u.search, 'url');
      if (target) return classifyGoogleLuckyTarget(target, depth + 1);
      return { kind: 'hop', url: u.href };
    }
    if (
      path.startsWith('/sorry') ||
      path.startsWith('/httpservice') ||
      path.startsWith('/preferences') ||
      path === '/webhp' ||
      (isGoogleMainSearchHost(host) && path.startsWith('/search') && u.searchParams.has('q'))
    ) {
      return { kind: 'challenged' };
    }
  }

  return { kind: 'target', url: u.href };
}

function getCachedTarget(key) {
  const entry = luckyCache.get(key);
  if (!entry) return null;
  if (Date.now() >= entry.expiresAt) {
    luckyCache.delete(key);
    return null;
  }
  // Touch LRU position
  luckyCache.delete(key);
  luckyCache.set(key, entry);
  return entry.url;
}

function setCachedTarget(key, targetUrl) {
  if (!targetUrl) return;
  if (luckyCache.size >= LUCKY_CACHE_MAX && !luckyCache.has(key)) {
    const oldest = luckyCache.keys().next().value;
    if (oldest !== undefined) luckyCache.delete(oldest);
  }
  luckyCache.delete(key);
  luckyCache.set(key, { url: targetUrl, expiresAt: Date.now() + LUCKY_CACHE_TTL_MS });
}

function settleFetch(state, result) {
  if (state.settled) return;
  state.settled = true;
  clearTimeout(state.timer);
  clearTimeout(state.postFetchTimer);
  for (const k of state.keys) {
    if (activeFetchesByUrl.get(k) === state) activeFetchesByUrl.delete(k);
  }
  try {
    state.abortController.abort();
  } catch {}
  state.resolve(result);
}

function trackStateKey(state, urlKey) {
  if (!urlKey) return;
  state.keys.add(urlKey);
  activeFetchesByUrl.set(urlKey, state);
}

export function registerLuckyListeners() {
  if (!chrome.webRequest?.onBeforeRedirect) return;

  const filter = { urls: [GOOGLE_URL_PATTERN] };

  chrome.webRequest.onBeforeRedirect.addListener((details) => {
    if (details.tabId !== -1) return;
    const state = activeFetchesByUrl.get(details.url) ?? activeFetchesByUrl.get(safeHref(details.url));
    if (!state || state.settled) return;

    const classified = classifyGoogleLuckyTarget(details.redirectUrl);
    if (classified.kind === 'target') {
      setCachedTarget(state.cacheKey, classified.url);
      settleFetch(state, { targetUrl: classified.url, challenged: false });
    } else if (classified.kind === 'challenged') {
      settleFetch(state, { challenged: true });
    } else if (classified.kind === 'hop') {
      trackStateKey(state, classified.url);
      trackStateKey(state, details.redirectUrl);
    } else {
      settleFetch(state, { challenged: false });
    }
  }, filter);

  chrome.webRequest.onErrorOccurred.addListener((details) => {
    if (details.tabId !== -1) return;
    const state = activeFetchesByUrl.get(details.url) ?? activeFetchesByUrl.get(safeHref(details.url));
    if (!state || state.settled) return;
    settleFetch(state, { challenged: false });
  }, filter);
}

export function resolveGoogleLucky(url) {
  if (!isGoogleLuckyUrl(url)) {
    return Promise.resolve({ challenged: false });
  }

  const cacheKey = safeHref(url);
  const cached = getCachedTarget(cacheKey);
  if (cached) {
    return Promise.resolve({ targetUrl: cached, challenged: false });
  }

  if (inFlightLucky.has(cacheKey)) {
    return inFlightLucky.get(cacheKey);
  }

  const promise = new Promise((resolve) => {
    const ac = new AbortController();
    const state = {
      cacheKey,
      abortController: ac,
      resolve,
      settled: false,
      keys: new Set(),
      timer: null,
      postFetchTimer: null,
    };

    trackStateKey(state, url);
    trackStateKey(state, cacheKey);

    state.timer = setTimeout(() => {
      settleFetch(state, { challenged: false });
    }, LUCKY_FETCH_TIMEOUT_MS);

    fetch(url, {
      method: 'GET',
      mode: 'no-cors',
      credentials: 'include',
      signal: ac.signal,
    })
      .then(() => {
        if (state.settled) return;
        // Allow a brief tick for onBeforeRedirect IPC delivery before concluding no 302 occurred.
        state.postFetchTimer = setTimeout(() => {
          settleFetch(state, { challenged: false });
        }, 25);
      })
      .catch(() => {
        settleFetch(state, { challenged: false });
      });
  }).finally(() => {
    inFlightLucky.delete(cacheKey);
  });

  inFlightLucky.set(cacheKey, promise);
  return promise;
}

export function markLuckyFallbackWindow() {
  recentFallbackUntil = Date.now() + 3000;
}

export function trackLuckyFallbackTab(tabId) {
  if (typeof tabId !== 'number' || tabId < 0) return;
  luckyFallbackTabs.set(tabId, Date.now() + LUCKY_FALLBACK_TTL_MS);
}

export function maybeInterceptLuckyFallbackTab(tabId, changeInfoUrl) {
  if (typeof tabId !== 'number' || !changeInfoUrl) return;
  const now = Date.now();
  const expires = luckyFallbackTabs.get(tabId);
  const activeForTab = (typeof expires === 'number' && now <= expires) || now <= recentFallbackUntil;
  if (expires !== undefined && now > expires) luckyFallbackTabs.delete(tabId);
  if (!activeForTab) return;

  try {
    const u = new URL(changeInfoUrl);
    if (!isGoogleDomain(u.hostname.toLowerCase()) || u.pathname.toLowerCase() !== '/url') return;
    const classified = classifyGoogleLuckyTarget(changeInfoUrl);
    if (classified.kind === 'target') {
      luckyFallbackTabs.delete(tabId);
      chrome.tabs.update(tabId, { url: classified.url }).catch(() => {});
    }
  } catch {}
}
