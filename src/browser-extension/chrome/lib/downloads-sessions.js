import { chromeCall } from './chrome-async.js';
import { serializeTab } from './tabs-windows.js';

export function serializeDownload(item) {
  return {
    id: item.id,
    filename: item.filename || '',
    url: item.url || '',
    finalUrl: item.finalUrl || undefined,
    mime: item.mime || undefined,
    state: item.state || 'in_progress',
    paused: Boolean(item.paused),
    canResume: Boolean(item.canResume),
    danger: item.danger && item.danger !== 'safe' ? item.danger : undefined,
    error: item.error || undefined,
    bytesReceived: typeof item.bytesReceived === 'number' ? item.bytesReceived : 0,
    totalBytes: typeof item.totalBytes === 'number' ? item.totalBytes : -1,
    startTime: item.startTime || undefined,
    estimatedEndTime: item.estimatedEndTime || undefined,
    exists: Boolean(item.exists),
  };
}

export async function searchDownloads({ query, limit }) {
  const q = {
    orderBy: ['-startTime'],
    limit: limit || 150,
  };
  if (query && query.trim().length > 0) {
    q.query = query.trim().split(/\s+/);
  }
  const items = await chromeCall((opts, cb) => chrome.downloads.search(opts, cb), q);
  return items.map(serializeDownload);
}

export async function pauseDownload({ downloadId }) {
  await chromeCall((id, cb) => chrome.downloads.pause(id, cb), downloadId);
}

export async function resumeDownload({ downloadId }) {
  await chromeCall((id, cb) => chrome.downloads.resume(id, cb), downloadId);
}

export async function cancelDownload({ downloadId }) {
  await chromeCall((id, cb) => chrome.downloads.cancel(id, cb), downloadId);
}

export async function eraseDownload({ downloadId }) {
  await chromeCall((q, cb) => chrome.downloads.erase(q, cb), { id: downloadId });
}

export async function removeDownloadFile({ downloadId }) {
  await chromeCall((id, cb) => chrome.downloads.removeFile(id, cb), downloadId);
}

export async function openDownload({ downloadId }) {
  await chromeCall((id, cb) => chrome.downloads.open(id, cb), downloadId);
}

export function showDownload({ downloadId }) {
  chrome.downloads.show(downloadId);
}

export async function getRecentlyClosed({ maxResults }) {
  const limit = Math.min(Math.max(maxResults || 25, 1), chrome.sessions?.MAX_SESSION_RESULTS || 25);
  const sessions = await chromeCall((opts, cb) => chrome.sessions.getRecentlyClosed(opts, cb), {
    maxResults: limit,
  });

  return sessions
    .map((entry) => {
      // Chrome reports sessions.lastModified in seconds since epoch on most builds
      const rawTs = entry.lastModified || 0;
      const lastModified = rawTs > 0 && rawTs < 1e12 ? rawTs * 1000 : rawTs;

      if (entry.tab) {
        return {
          sessionId: entry.tab.sessionId || '',
          lastModified,
          isWindow: false,
          tab: serializeTab(entry.tab),
        };
      }
      if (entry.window) {
        const tabs = Array.isArray(entry.window.tabs) ? entry.window.tabs.map(serializeTab) : [];
        return {
          sessionId: entry.window.sessionId || '',
          lastModified,
          isWindow: true,
          windowTabs: tabs,
        };
      }
      return null;
    })
    .filter((item) => item !== null && item.sessionId.length > 0);
}

export async function restoreSession({ sessionId }) {
  await chromeCall((id, cb) => chrome.sessions.restore(id, cb), sessionId);
}

export async function queryReadingList() {
  if (!chrome.readingList?.query) return [];
  const entries = await chromeCall((q, cb) => chrome.readingList.query(q, cb), {});
  return entries.map((e) => ({
    url: e.url,
    title: e.title || e.url,
    hasBeenRead: Boolean(e.hasBeenRead),
    creationTime: e.creationTime || 0,
    lastUpdateTime: e.lastUpdateTime || 0,
  }));
}

export async function addReadingListEntry({ url, title }) {
  if (!chrome.readingList?.addEntry) throw new Error('Reading list is not supported by this browser');
  await chromeCall((e, cb) => chrome.readingList.addEntry(e, cb), {
    url,
    title: title || url,
    hasBeenRead: false,
  });
}

export async function updateReadingListEntry({ url, hasBeenRead }) {
  if (!chrome.readingList?.updateEntry) throw new Error('Reading list is not supported by this browser');
  await chromeCall((e, cb) => chrome.readingList.updateEntry(e, cb), { url, hasBeenRead });
}

export async function removeReadingListEntry({ url }) {
  if (!chrome.readingList?.removeEntry) throw new Error('Reading list is not supported by this browser');
  await chromeCall((e, cb) => chrome.readingList.removeEntry(e, cb), { url });
}
