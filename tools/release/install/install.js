// The installer page's lists. releases.json and the manifests it points
// to are written by tools/release/release.mjs.
const el = id => document.getElementById(id);
const KIND = {
  stable: 'The tested version.',
  beta: 'A beta: complete, but still being tried out.',
  dev: 'A development version: the newest changes, tried the least.',
};
let releases = [];

const release = () => releases[el('release').selectedIndex];

// fills a list, keeping what was chosen if it is still there
function fill(list, options) {
  const chosen = list.value;
  list.replaceChildren(...options);
  if (options.some(o => o.value === chosen)) list.value = chosen;
}

// Nothing is chosen for you: the first board of the list, installed on
// another one by mistake, leaves a display that shows nothing.
const choose = text => new Option(text, '');

function showPanel() {
  const profile = el('panel').value;
  el('install').manifest = release().version + '/' + profile + '.json';
  el('install').hidden = !profile;
  el('first').hidden = !!profile;
  el('chosen').textContent = profile
    ? 'For: ' + el('board').value + ', ' + el('panel').selectedOptions[0].text + ', ' + release().version : '';
}

function showBoard() {
  const panels = release().boards.filter(b => b.board === el('board').value)
    .map(b => new Option(b.panel, b.profile));
  fill(el('panel'), panels.length === 1 ? panels
    : [choose(panels.length ? 'Choose the panel' : 'Choose the board first'), ...panels]);
  el('panel').disabled = !panels.length;
  showPanel();
}

function showRelease() {
  el('kind').textContent = KIND[release().channel];
  fill(el('board'), [choose('Choose your board'), ...[...new Set(release().boards.map(b => b.board))].map(name => new Option(name, name))]);
  showBoard();
}

try {
  const reply = await fetch('releases.json', { cache: 'no-store' });
  if (!reply.ok) throw Error('HTTP ' + reply.status);
  releases = await reply.json();
  if (!releases.length) throw Error('No releases');
  // the newest of the most stable kind there is
  const first = ['stable', 'beta', 'dev'].map(kind => releases.findIndex(r => r.channel === kind)).find(i => i >= 0);
  el('release').append(...releases.map((r, i) => new Option(r.version, r.version, i === first, i === first)));
  el('release').onchange = showRelease;
  el('board').onchange = showBoard;
  el('panel').onchange = showPanel;
  showRelease();
  el('loading').hidden = true;
  el('choices').hidden = false;
} catch (e) {
  console.error(e);
  el('loading').textContent = 'The list of releases cannot be loaded. Check your internet connection and reload the page.';
}
