const CLOSE_DELAY_MS = 1200;

const PERMISSIONS = {
  bookmarks: {
    request: { permissions: ['bookmarks'] },
    title: 'Access your bookmarks from Vicinae',
    description:
      'Vicinae needs access to bookmarks so you can search, navigate folders, create, edit, and organize bookmarks directly from your launcher.',
  },
  history: {
    request: { permissions: ['history'] },
    title: 'Access your browsing history from Vicinae',
    description:
      'Vicinae needs access to history so you can search visits and delete selected ranges or URLs directly from your launcher.',
  },
  downloads: {
    request: { permissions: ['downloads', 'downloads.open'] },
    title: 'Manage your downloads from Vicinae',
    description:
      'Vicinae needs downloads access to show live download progress, pause/resume/cancel transfers, rename completed files, and reveal or open them.',
  },
  'downloads.open': {
    request: { permissions: ['downloads', 'downloads.open'] },
    title: 'Open completed downloads from Vicinae',
    description: 'Allows Vicinae to open downloaded files in their default application.',
  },
  sessions: {
    request: { permissions: ['sessions'] },
    title: 'Restore recently closed tabs & windows',
    description:
      'Vicinae needs sessions access to list Chromium recently closed tabs and windows and restore them with one keystroke.',
  },
  readingList: {
    request: { permissions: ['readingList'] },
    title: 'Access your Chromium Reading List',
    description: 'Vicinae needs Reading List access to view, add, mark read, or remove Reading List entries.',
  },
  '<all_urls>': {
    request: { origins: ['<all_urls>'] },
    title: 'Enable Media Controls & In-Page Search',
    description:
      'Allows Vicinae to control HTML5 video/audio playback (seek, speed, play/pause, PiP) and fill site search boxes via "/" without any background polling.',
  },
};

const titleEl = document.getElementById('title');
const descriptionEl = document.getElementById('description');
const allowBtn = document.getElementById('allowBtn');

const rawParam = new URLSearchParams(location.search).get('permission');
const permission = rawParam === 'media' ? '<all_urls>' : rawParam;
const info = PERMISSIONS[permission];

function setDescription(text, state = '') {
  descriptionEl.textContent = text;
  descriptionEl.className = `description ${state}`;
}

function showGranted() {
  allowBtn.hidden = true;
  setDescription('Access granted, you can go back to Vicinae.', 'success');
  setTimeout(() => {
    chrome.tabs.getCurrent((tab) => {
      if (tab?.id !== undefined) chrome.tabs.remove(tab.id);
    });
  }, CLOSE_DELAY_MS);
}

if (!info) {
  titleEl.textContent = 'Unknown permission';
  setDescription(`Vicinae requested an unknown permission: ${rawParam}`, 'error');
} else {
  titleEl.textContent = info.title;
  setDescription(info.description);

  chrome.permissions.contains(info.request, (granted) => {
    if (granted) {
      showGranted();
      return;
    }
    allowBtn.hidden = false;
  });

  allowBtn.addEventListener('click', () => {
    chrome.permissions.request(info.request, (granted) => {
      if (granted) {
        showGranted();
      } else {
        setDescription('Access was not granted. You can try again at any time.', 'error');
      }
    });
  });
}
