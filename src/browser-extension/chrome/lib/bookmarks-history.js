import { chromeCall } from './chrome-async.js';

function flattenBookmarksTree(nodes, folderPath = []) {
  const results = [];
  for (const node of nodes) {
    const isFolder = !node.url;
    if (!isFolder && (node.url.startsWith('place:') || node.url.startsWith('javascript:'))) {
      continue;
    }
    // Skip root synthetic id "0" which has empty title
    if (node.id !== '0') {
      results.push({
        id: node.id,
        parentId: node.parentId || undefined,
        index: typeof node.index === 'number' ? node.index : undefined,
        title: node.title || (isFolder ? 'Untitled Folder' : node.url || ''),
        url: node.url || '',
        folder: folderPath,
        dateAdded: node.dateAdded || 0,
        isFolder,
      });
    }
    if (Array.isArray(node.children) && node.children.length > 0) {
      const nextPath = node.title ? [...folderPath, node.title] : folderPath;
      results.push(...flattenBookmarksTree(node.children, nextPath));
    }
  }
  return results;
}

export async function getBookmarks() {
  const tree = await chromeCall((cb) => chrome.bookmarks.getTree(cb));
  return flattenBookmarksTree(tree);
}

export async function createBookmark({ parentId, title, url }) {
  const details = { title };
  if (parentId) details.parentId = parentId;
  if (url) details.url = url;
  const node = await chromeCall((d, cb) => chrome.bookmarks.create(d, cb), details);
  return {
    id: node.id,
    parentId: node.parentId || undefined,
    index: typeof node.index === 'number' ? node.index : undefined,
    title: node.title || '',
    url: node.url || '',
    folder: [],
    dateAdded: node.dateAdded || Date.now(),
    isFolder: !node.url,
  };
}

export async function updateBookmark({ id, title, url }) {
  const changes = { title };
  if (typeof url === 'string' && url.length > 0) changes.url = url;
  await chromeCall((nodeId, c, cb) => chrome.bookmarks.update(nodeId, c, cb), id, changes);
}

export async function moveBookmark({ id, parentId, index }) {
  const dest = { parentId };
  if (typeof index === 'number' && index >= 0) dest.index = index;
  await chromeCall((nodeId, d, cb) => chrome.bookmarks.move(nodeId, d, cb), id, dest);
}

export async function removeBookmark({ bookmarkId }) {
  await chromeCall((id, cb) => chrome.bookmarks.removeTree(id, cb), bookmarkId);
}

export async function searchHistory({ query, maxResults }) {
  const items = await chromeCall((q, cb) => chrome.history.search(q, cb), {
    text: query || '',
    startTime: 0,
    maxResults: maxResults || 200,
  });
  return items.map((item) => ({
    id: item.id,
    title: item.title || item.url || '',
    url: item.url || '',
    lastVisitTime: item.lastVisitTime || 0,
    visitCount: item.visitCount || 0,
    typedCount: item.typedCount || 0,
  }));
}

export async function removeHistoryUrl({ url }) {
  await chromeCall((d, cb) => chrome.history.deleteUrl(d, cb), { url });
}

export async function clearHistory() {
  await chromeCall((cb) => chrome.history.deleteAll(cb));
}

export async function clearHistoryRange({ startTime, endTime }) {
  await chromeCall((range, cb) => chrome.history.deleteRange(range, cb), {
    startTime,
    endTime,
  });
}
