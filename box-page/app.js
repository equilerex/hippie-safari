// Login, the four views, and what goes on around them.
import { card } from './box.js';
import { showFiles, uploadFiles } from './files-view.js';
import { showTelemetry } from './logs-view.js';
import { showSchedule } from './schedule-view.js';
import { showTexts } from './texts-view.js';
import { $, page, button, say, work, ask, showLogin } from './ui.js';

const VIEWS = { files: showFiles, schedule: showSchedule, telemetry: showTelemetry, texts: showTexts };
let view = 'files';
let lastTouchMs = Date.now();

function openView(name) {
  view = name;
  for (const tab of document.querySelectorAll('nav button')) {
    if (tab.dataset.view === view) tab.setAttribute('aria-current', 'page');
    else tab.removeAttribute('aria-current');
  }
  return VIEWS[view]();
}

page.open = openView;

async function enter() {
  $('login').hidden = true;
  $('desk').hidden = false;
  await openView(view);
}

$('login').onsubmit = async (event) => {
  event.preventDefault();
  const isIn = await work('Opening', async () => {
    await card.login($('password').value);
    return true;
  });
  if (!isIn) return;
  $('password').value = '';
  await enter();
};

for (const tab of document.querySelectorAll('nav button')) {
  tab.onclick = async () => {
    if (page.busy) return say('Wait until the box is done.', true);
    if (page.unsaved && await ask('Leave without saving?', [], [['Leave', true, 'danger']]) !== true) return;
    page.unsaved = false;
    openView(tab.dataset.view);
  };
}

$('restartNow').onclick = async () => {
  if (page.unsaved && await ask('Restart without saving?', [], [['Restart', true, 'danger']]) !== true) return;
  await work('The box restarts. If your phone leaves the Wi-Fi, join it again.', async () => {
    await card.restart();
    await new Promise((resolve) => setTimeout(resolve, 6000));
    for (let attempt = 0; attempt < 40; attempt++) {
      try {
        if ((await fetch('/health', { cache: 'no-store', signal: AbortSignal.timeout?.(3000) })).ok) return;
      } catch { /* Not back yet */ }
      await new Promise((resolve) => setTimeout(resolve, 1500));
    }
    throw new Error('The box does not answer yet. Join its Wi-Fi again and reload this page.');
  });
  page.unsaved = false;
  showLogin();
};

for (const name of ['dragover', 'drop', 'dragleave']) {
  document.addEventListener(name, (event) => {
    if (name === 'dragleave' && event.relatedTarget) return;
    event.preventDefault();
    const canDrop = view === 'files' && !$('desk').hidden && !page.folder.startsWith('/trash') && event.dataTransfer?.types.includes('Files');
    $('view').classList.toggle('dropping', name === 'dragover' && canDrop);
    if (name === 'drop' && canDrop && !page.busy) uploadFiles([...event.dataTransfer.files]);
  });
}

for (const name of ['pointerdown', 'keydown']) document.addEventListener(name, () => { lastTouchMs = Date.now(); });
// The box restarts by itself 5 minutes after the last request. Not while somebody fills in a form.
setInterval(() => {
  if (!page.busy && !document.hidden && !$('desk').hidden && Date.now() - lastTouchMs < 10 * 60000) card.state().catch(() => {});
}, 60000);
addEventListener('beforeunload', (event) => { if (page.busy || page.unsaved) event.preventDefault(); });

card.state().then(enter, showLogin);
