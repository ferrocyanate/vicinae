import { chromeCall, hasPermission } from './chrome-async.js';

function isScriptableUrl(url) {
  return typeof url === 'string' && (url.startsWith('http://') || url.startsWith('https://'));
}

// Self-contained function executed inside page context via chrome.scripting.executeScript
function pageMediaController(action, value) {
  function collectMedia(root, out = []) {
    for (const el of root.querySelectorAll('video, audio')) {
      out.push(el);
    }
    for (const host of root.querySelectorAll('*')) {
      if (host.shadowRoot) {
        collectMedia(host.shadowRoot, out);
      }
    }
    return out;
  }

  function pickPrimary(elements) {
    if (elements.length === 0) return null;
    const playing = elements.find((el) => !el.paused && !el.ended && el.readyState > 0);
    if (playing) return playing;
    const withSource = elements.find((el) => el.readyState > 0 || (el.duration && isFinite(el.duration)));
    return withSource || elements[0];
  }

  const elements = collectMedia(document);
  const el = pickPrimary(elements);
  if (!el) return null;

  if (action === 'toggle') {
    if (el.paused) {
      el.play().catch(() => {});
    } else {
      el.pause();
    }
  } else if (action === 'play') {
    el.play().catch(() => {});
  } else if (action === 'pause') {
    el.pause();
  } else if (action === 'seekBy' && typeof value === 'number') {
    const dur = Number.isFinite(el.duration) ? el.duration : Infinity;
    el.currentTime = Math.max(0, Math.min(dur, (el.currentTime || 0) + value));
  } else if (action === 'seekTo' && typeof value === 'number') {
    const dur = Number.isFinite(el.duration) ? el.duration : Infinity;
    el.currentTime = Math.max(0, Math.min(dur, value));
  } else if (action === 'setRate' && typeof value === 'number') {
    el.playbackRate = Math.max(0.25, Math.min(4.0, value));
  } else if (action === 'adjustRate' && typeof value === 'number') {
    const nextRate = Math.round(((el.playbackRate || 1.0) + value) * 100) / 100;
    el.playbackRate = Math.max(0.25, Math.min(4.0, nextRate));
  } else if (action === 'toggleMute') {
    el.muted = !el.muted;
  } else if (action === 'togglePiP') {
    if (document.pictureInPictureElement) {
      document.exitPictureInPicture().catch(() => {});
    } else if (el.tagName === 'VIDEO' && typeof el.requestPictureInPicture === 'function') {
      el.requestPictureInPicture().catch(() => {});
    }
  }

  const meta = navigator.mediaSession?.metadata;
  return {
    mediaTitle: meta?.title || undefined,
    artist: meta?.artist || undefined,
    paused: Boolean(el.paused),
    muted: Boolean(el.muted),
    volume: typeof el.volume === 'number' ? el.volume : 1.0,
    currentTime: Number.isFinite(el.currentTime) ? el.currentTime : 0,
    duration: Number.isFinite(el.duration) ? el.duration : 0,
    playbackRate: typeof el.playbackRate === 'number' ? el.playbackRate : 1.0,
    hasVideo: el.tagName === 'VIDEO',
  };
}

// Self-contained function executed inside page context to focus/fill search boxes
function pageFocusSearchInput(query, submit) {
  function isVisible(el) {
    if (!el || el.disabled || el.readOnly) return false;
    const style = window.getComputedStyle(el);
    if (style.display === 'none' || style.visibility === 'hidden' || style.opacity === '0') {
      return false;
    }
    const rect = el.getBoundingClientRect();
    return rect.width > 12 && rect.height > 10;
  }

  function collectInputs(root, out = []) {
    const sel =
      'input[type="search"], input[name="q"], input[name="search_query"], ' +
      'input[role="searchbox"], [role="searchbox"], input:not([type]), ' +
      'input[type="text"], textarea[name="q"]';
    for (const el of root.querySelectorAll(sel)) {
      out.push(el);
    }
    for (const host of root.querySelectorAll('*')) {
      if (host.shadowRoot) collectInputs(host.shadowRoot, out);
    }
    return out;
  }

  function scoreInput(el) {
    let score = 0;
    const type = (el.getAttribute('type') || '').toLowerCase();
    const role = (el.getAttribute('role') || '').toLowerCase();
    const name = (el.getAttribute('name') || '').toLowerCase();
    const placeholder = (el.getAttribute('placeholder') || '').toLowerCase();
    const aria = (el.getAttribute('aria-label') || '').toLowerCase();
    const id = (el.id || '').toLowerCase();

    if (type === 'search' || role === 'searchbox') score += 50;
    if (name === 'q' || name === 'search_query' || name === 'query' || name === 'search') score += 40;
    if (aria.includes('search') || placeholder.includes('search') || id.includes('search')) score += 30;
    if (el.closest('header, nav, [role="search"]')) score += 15;
    if (type === 'password' || type === 'hidden' || type === 'email') score -= 100;
    return score;
  }

  const visible = collectInputs(document).filter(isVisible);
  visible.sort((a, b) => scoreInput(b) - scoreInput(a));
  const target = visible[0];
  if (!target) {
    return { ok: false, reason: 'No visible search input found on page' };
  }

  target.scrollIntoView({ block: 'center', inline: 'center' });
  target.focus({ preventScroll: true });

  if (typeof query === 'string' && query.length > 0) {
    if ('value' in target) {
      const proto = target.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
      const descriptor = Object.getOwnPropertyDescriptor(proto, 'value');
      if (descriptor?.set) {
        descriptor.set.call(target, query);
      } else {
        target.value = query;
      }
      target.dispatchEvent(new Event('input', { bubbles: true, cancelable: true }));
      target.dispatchEvent(new Event('change', { bubbles: true, cancelable: true }));
    } else if (target.isContentEditable) {
      target.textContent = query;
      target.dispatchEvent(new InputEvent('input', { bubbles: true, data: query }));
    }

    if (submit) {
      const enterOpts = { key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, cancelable: true };
      target.dispatchEvent(new KeyboardEvent('keydown', enterOpts));
      target.dispatchEvent(new KeyboardEvent('keypress', enterOpts));
      target.dispatchEvent(new KeyboardEvent('keyup', enterOpts));
      const form = target.closest('form');
      if (form) {
        if (typeof form.requestSubmit === 'function') {
          form.requestSubmit();
        } else {
          form.submit();
        }
      }
    }
  }

  return { ok: true };
}

const knownMediaTabIds = new Set();

async function probeTabMedia(tab) {
  if (!tab.id || !isScriptableUrl(tab.url)) return null;
  try {
    const results = await chrome.scripting.executeScript({
      target: { tabId: tab.id, allFrames: false },
      args: ['inspect', null],
      func: pageMediaController,
    });
    const payload = results?.[0]?.result;
    if (!payload) {
      knownMediaTabIds.delete(tab.id);
      return null;
    }

    const hasRealMedia =
      Boolean(tab.audible) ||
      (payload.duration > 0 && (!payload.paused || payload.currentTime > 0 || knownMediaTabIds.has(tab.id)));
    if (!hasRealMedia) {
      return null;
    }

    knownMediaTabIds.add(tab.id);
    return {
      tabId: tab.id,
      windowId: tab.windowId,
      pageTitle: tab.title || tab.url || '',
      pageUrl: tab.url || '',
      mediaTitle: payload.mediaTitle,
      artist: payload.artist,
      paused: Boolean(payload.paused),
      muted: Boolean(payload.muted || tab.mutedInfo?.muted),
      volume: payload.volume,
      currentTime: payload.currentTime,
      duration: payload.duration,
      playbackRate: payload.playbackRate,
      hasVideo: payload.hasVideo,
      updatedAtMs: Date.now(),
    };
  } catch {
    return null;
  }
}

export async function getMediaSessions() {
  const tabs = await chromeCall((q, cb) => chrome.tabs.query(q, cb), {});
  const canScript = await hasPermission('<all_urls>');

  if (!canScript) {
    // Graceful fallback using native audible/muted tab signals until <all_urls> is granted
    return tabs
      .filter((t) => t.id !== undefined && t.audible)
      .map((t) => ({
        tabId: t.id,
        windowId: t.windowId,
        pageTitle: t.title || t.url || '',
        pageUrl: t.url || '',
        paused: false,
        muted: Boolean(t.mutedInfo?.muted),
        volume: 1.0,
        currentTime: 0,
        duration: 0,
        playbackRate: 1.0,
        hasVideo: false,
        updatedAtMs: Date.now(),
      }));
  }

  const candidateTabs = tabs.filter(
    (t) => isScriptableUrl(t.url) && !t.discarded && (t.audible || knownMediaTabIds.has(t.id) || t.active),
  );
  const toProbe = candidateTabs.slice(0, 12);
  const probed = await Promise.all(toProbe.map(probeTabMedia));
  return probed.filter(Boolean);
}

export async function controlMedia({ tabId, action, value }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  const canScript = await hasPermission('<all_urls>');

  if (!canScript) {
    if (action === 'toggleMute') {
      await chromeCall((id, p, cb) => chrome.tabs.update(id, p, cb), tabId, {
        muted: !tab.mutedInfo?.muted,
      });
      return getMediaSessions();
    }
    throw new Error('Grant "<all_urls>" host permission in Vicinae Companion to control page media playback');
  }

  if (!isScriptableUrl(tab.url)) {
    throw new Error('Media control is unavailable on internal browser pages');
  }

  const results = await chrome.scripting.executeScript({
    target: { tabId, allFrames: false },
    args: [action, value ?? null],
    func: pageMediaController,
  });

  if (!results?.[0]?.result) {
    throw new Error('No controllable media element found in this tab');
  }

  return getMediaSessions();
}

export async function scanPageInputs({ tabId }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  const canScript = await hasPermission('<all_urls>');
  if (!canScript) {
    throw new Error('Grant "<all_urls>" host permission to scan page inputs');
  }
  if (!isScriptableUrl(tab.url)) {
    throw new Error('Cannot scan inputs on internal browser pages');
  }

  const results = await chrome.scripting.executeScript({
    target: { tabId },
    func: () => {
      function isVisible(el) {
        if (!el || el.disabled || el.readOnly) return false;
        const style = window.getComputedStyle(el);
        if (style.display === 'none' || style.visibility === 'hidden' || style.opacity === '0') {
          return false;
        }
        const rect = el.getBoundingClientRect();
        return rect.width > 12 && rect.height > 10;
      }

      function collectInputs(root, out = []) {
        const sel =
          'input[type="search"], input[name="q"], input[name="search_query"], ' +
          'input[role="searchbox"], [role="searchbox"], input[role="combobox"], ' +
          'input:not([type]), input[type="text"], input[type="url"], ' +
          'input[type="email"], textarea, [contenteditable="true"]';
        for (const el of root.querySelectorAll(sel)) out.push(el);
        for (const host of root.querySelectorAll('*')) {
          if (host.shadowRoot) collectInputs(host.shadowRoot, out);
        }
        return out;
      }

      function scoreInput(el) {
        let score = 0;
        const type = (el.getAttribute('type') || '').toLowerCase();
        const role = (el.getAttribute('role') || '').toLowerCase();
        const name = (el.getAttribute('name') || '').toLowerCase();
        const placeholder = (el.getAttribute('placeholder') || '').toLowerCase();
        const aria = (el.getAttribute('aria-label') || '').toLowerCase();
        const id = (el.id || '').toLowerCase();
        if (type === 'search' || role === 'searchbox') score += 50;
        if (name === 'q' || name === 'search_query' || name === 'query' || name === 'search') score += 40;
        if (aria.includes('search') || placeholder.includes('search') || id.includes('search')) score += 30;
        if (el.closest('header, nav, [role="search"]')) score += 15;
        if (type === 'password' || type === 'hidden' || type === 'email') score -= 100;
        return score;
      }

      function labelFor(el, index) {
        const aria = el.getAttribute('aria-label')?.trim();
        if (aria) return aria;
        const placeholder = el.getAttribute('placeholder')?.trim();
        if (placeholder) return placeholder;
        const name = el.getAttribute('name')?.trim();
        if (name) return `Field: ${name}`;
        if (el.id) return `#${el.id}`;
        return `Input #${index + 1}`;
      }

      const seen = new Set();
      const visible = collectInputs(document).filter((el) => {
        if (seen.has(el)) return false;
        seen.add(el);
        return isVisible(el);
      });
      visible.sort((a, b) => scoreInput(b) - scoreInput(a));

      return visible.slice(0, 15).map((el, idx) => {
        let vid = el.getAttribute('data-vicinae-input-id');
        if (!vid) {
          vid = `vici-${idx}-${Date.now().toString(36)}`;
          el.setAttribute('data-vicinae-input-id', vid);
        }
        const value = 'value' in el ? String(el.value ?? '') : String(el.textContent ?? '');
        return {
          id: vid,
          label: labelFor(el, idx),
          value,
        };
      });
    },
  });

  return results?.[0]?.result || [];
}

export async function executePageSearch({ tabId, inputId, query, submit }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  await chromeCall((id, props, cb) => chrome.tabs.update(id, props, cb), tabId, { active: true });
  if (typeof tab.windowId === 'number') {
    await chromeCall((id, props, cb) => chrome.windows.update(id, props, cb), tab.windowId, { focused: true });
  }

  const canScript = await hasPermission('<all_urls>');
  if (!canScript) {
    throw new Error('Grant "<all_urls>" host permission to inject search text into pages');
  }
  if (!isScriptableUrl(tab.url)) {
    throw new Error('Cannot inject search text into internal browser pages');
  }

  const results = await chrome.scripting.executeScript({
    target: { tabId },
    args: [inputId || '', query || '', Boolean(submit)],
    func: (targetInputId, textQuery, doSubmit) => {
      function applyToTarget(target) {
        target.scrollIntoView({ block: 'center', inline: 'center' });
        target.focus({ preventScroll: true });

        if (typeof textQuery === 'string' && textQuery.length > 0) {
          if ('value' in target) {
            const proto =
              target.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
            const descriptor = Object.getOwnPropertyDescriptor(proto, 'value');
            if (descriptor?.set) {
              descriptor.set.call(target, textQuery);
            } else {
              target.value = textQuery;
            }
            target.dispatchEvent(new Event('input', { bubbles: true, cancelable: true }));
            target.dispatchEvent(new Event('change', { bubbles: true, cancelable: true }));
          } else if (target.isContentEditable) {
            target.textContent = textQuery;
            target.dispatchEvent(new InputEvent('input', { bubbles: true, data: textQuery }));
          }

          if (doSubmit) {
            const enterOpts = {
              key: 'Enter',
              code: 'Enter',
              keyCode: 13,
              which: 13,
              bubbles: true,
              cancelable: true,
            };
            target.dispatchEvent(new KeyboardEvent('keydown', enterOpts));
            target.dispatchEvent(new KeyboardEvent('keypress', enterOpts));
            target.dispatchEvent(new KeyboardEvent('keyup', enterOpts));
            const form = target.closest('form');
            if (form) {
              if (typeof form.requestSubmit === 'function') {
                form.requestSubmit();
              } else {
                form.submit();
              }
            }
          }
        }
      }

      if (targetInputId) {
        const direct = document.querySelector(`[data-vicinae-input-id="${CSS.escape(targetInputId)}"]`);
        if (direct) {
          applyToTarget(direct);
          return { ok: true };
        }
      }
      return { ok: false, reason: 'Target input no longer visible on page' };
    },
  });

  const outcome = results?.[0]?.result;
  if (!outcome?.ok) {
    // Fallback to heuristic focusTabAndSearch if stamped element re-rendered
    const fallbackResults = await chrome.scripting.executeScript({
      target: { tabId },
      args: [query || '', Boolean(submit)],
      func: pageFocusSearchInput,
    });
    if (!fallbackResults?.[0]?.result?.ok) {
      throw new Error(outcome?.reason || fallbackResults?.[0]?.result?.reason || 'Failed to execute input search');
    }
  }
}

export async function focusTabAndSearch({ tabId, query, submit }) {
  const tab = await chromeCall((id, cb) => chrome.tabs.get(id, cb), tabId);
  await chromeCall((id, props, cb) => chrome.tabs.update(id, props, cb), tabId, { active: true });
  if (typeof tab.windowId === 'number') {
    await chromeCall((id, props, cb) => chrome.windows.update(id, props, cb), tab.windowId, { focused: true });
  }

  const canScript = await hasPermission('<all_urls>');
  if (!canScript) {
    throw new Error('Grant "<all_urls>" host permission to inject search text into pages');
  }
  if (!isScriptableUrl(tab.url)) {
    throw new Error('Cannot inject search text into internal browser pages');
  }

  const results = await chrome.scripting.executeScript({
    target: { tabId },
    args: [query || '', Boolean(submit)],
    func: pageFocusSearchInput,
  });
  const outcome = results?.[0]?.result;
  if (!outcome?.ok) {
    throw new Error(outcome?.reason || 'Failed to focus search box in page');
  }
}

export async function searchDefault({ query, disposition }) {
  if (!chrome.search?.query) {
    throw new Error('chrome.search API is unavailable');
  }
  const dispMap = {
    currentTab: 'CURRENT_TAB',
    newTab: 'NEW_TAB',
    newWindow: 'NEW_WINDOW',
  };
  await chromeCall((opts, cb) => chrome.search.query(opts, cb), {
    text: query,
    disposition: dispMap[disposition] || 'NEW_TAB',
  });
}
