const statusPin = document.getElementById('statusPin');
const statusText = document.getElementById('statusText');
const toggleBtn = document.getElementById('toggleBtn');
const profileInput = document.getElementById('profileLabelInput');

let currentState = 'disconnected';

function setStatus(state, text) {
  statusPin.className = 'status-pin ' + state;
  statusText.className = 'status-text ' + state;
  statusText.textContent = text;
}

function updateFromState(state, manuallyDisconnected) {
  currentState = state;
  if (state === 'connected') {
    setStatus('connected', 'Connected');
    toggleBtn.textContent = 'Disconnect';
    toggleBtn.className = 'disconnect';
  } else if (state === 'error') {
    setStatus('error', 'Connection failed');
    toggleBtn.textContent = 'Reconnect';
    toggleBtn.className = 'connect';
  } else if (state === 'connecting' && !manuallyDisconnected) {
    setStatus('disconnected', 'Connecting...');
    toggleBtn.textContent = 'Disconnect';
    toggleBtn.className = 'disconnect';
  } else {
    setStatus('disconnected', 'Not connected');
    toggleBtn.textContent = 'Connect';
    toggleBtn.className = 'connect';
  }
}

chrome.runtime.sendMessage({ type: 'get_connection_state' }, (response) => {
  if (response) {
    updateFromState(response.state, response.manuallyDisconnected);
  }
});

toggleBtn.addEventListener('click', () => {
  if (currentState === 'connected' || currentState === 'connecting') {
    chrome.runtime.sendMessage({ type: 'disconnect_connection' });
  } else {
    chrome.runtime.sendMessage({ type: 'retry_connection' });
  }
});

chrome.runtime.onMessage.addListener((message) => {
  if (message.source === 'connection_state') {
    updateFromState(message.state, message.manuallyDisconnected);
  }
});

chrome.storage.local.get(['vicinaeProfileLabel'], (res) => {
  if (typeof res?.vicinaeProfileLabel === 'string') {
    profileInput.value = res.vicinaeProfileLabel;
  }
});

profileInput.addEventListener('change', () => {
  chrome.storage.local.set({ vicinaeProfileLabel: profileInput.value.trim() }, () => {
    chrome.runtime.sendMessage({ type: 'profile_label_changed' });
  });
});

function bindPermissionToggle(toggle, requestObj) {
  const refresh = () => {
    chrome.permissions.contains(requestObj, (granted) => {
      toggle.checked = Boolean(granted);
    });
  };

  toggle.addEventListener('change', () => {
    if (toggle.checked) {
      chrome.permissions.request(requestObj, refresh);
    } else {
      chrome.permissions.remove(requestObj, refresh);
    }
  });

  refresh();
}

bindPermissionToggle(document.getElementById('bookmarksToggle'), { permissions: ['bookmarks'] });
bindPermissionToggle(document.getElementById('historyToggle'), { permissions: ['history'] });
bindPermissionToggle(document.getElementById('downloadsToggle'), {
  permissions: ['downloads', 'downloads.open'],
});
bindPermissionToggle(document.getElementById('sessionsToggle'), { permissions: ['sessions'] });
bindPermissionToggle(document.getElementById('readingListToggle'), { permissions: ['readingList'] });
bindPermissionToggle(document.getElementById('allUrlsToggle'), { origins: ['<all_urls>'] });
