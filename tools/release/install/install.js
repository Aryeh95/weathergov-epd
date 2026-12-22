const el = (id) => document.getElementById(id);
const steps = ['choose', 'connect', 'setup'];
const tabs = [...document.querySelectorAll('nav button')];
const channels = {
  stable: ['Stable', 'Recommended for everyday use.'],
  beta: ['Beta', 'Preview release. Some features are still being tested.'],
  dev: ['Development', 'Early build. Expect changes and occasional bugs.'],
};
const repository = 'https://github.com/Aryeh95/weathergov-epd';
let releases,
  selected,
  ready = false;
const release = () => releases[el('release').selectedIndex];

function show(step, focus = true) {
  steps.forEach((id, i) => {
    el(id).hidden = i !== step;
    tabs[i].disabled = i >= step;
    if (i === step) tabs[i].setAttribute('aria-current', 'step');
    else tabs[i].removeAttribute('aria-current');
  });
  if (focus) {
    el(steps[step]).querySelector('h1').focus({ preventScroll: true });
    window.scrollTo(0, 0);
  }
}
function card(item, title, subtitle, action, click) {
  const button = document.createElement('button');
  button.className = 'card';
  button.innerHTML = '<span class="frame"><img alt=""></span><b></b><small></small><span></span>';
  button.querySelector('img').src = item.preview;
  button.querySelector('b').textContent = title;
  button.querySelector('small').textContent = subtitle;
  button.lastChild.textContent = action + ' →';
  button.onclick = click;
  return button;
}
function updateAction() {
  el('controls').hidden = !ready || !selected;
  el('blocked').hidden = ready;
  el('blocked').textContent = el('compat').textContent;
}
// Once the install window has been open, setting up is the likely next step.
function offerSetup(likely) {
  el('next').className = likely ? 'primary' : 'link';
}
function review(item) {
  selected = item;
  el('allPorts').checked = false;
  offerSetup(false);
  el('portStatus').textContent = '';
  el('sample').src = item.preview;
  el('chosen').textContent = item.board;
  el('details').textContent = [item.panel, release().version, channels[release().channel][0]].join(' · ');
  el('install').dataset.manifest = release().version + '/' + item.profile + '.json';
  updateAction();
  show(1);
}
function chooseBoard(group, focus = true) {
  if (group.length === 1) return review(group[0]);
  el('boards').hidden = true;
  el('options').hidden = false;
  el('model').textContent = group[0].board;
  const hardware = group[0].id === 'firebeetle';
  el('hint').textContent = hardware
    ? 'Choose the colours your 7.5″ panel supports. These builds are for 800 × 480 panels only.'
    : 'Both layouts run on this board. Choose how you want the forecast displayed.';
  el('panels').replaceChildren(
    ...group.map((item) =>
      card(item, item.panel, item.description, hardware ? 'Choose panel' : 'Choose layout', () =>
        review(item),
      ),
    ),
  );
  if (focus) el('model').focus();
}
function allBoards() {
  selected = null;
  el('install').dataset.manifest = '';
  updateAction();
  el('boards').hidden = false;
  el('options').hidden = true;
  show(0, false);
}
function render(id) {
  allBoards();
  const r = release();
  const [name, description] = channels[r.channel];
  el('channel').textContent = name;
  el('channel').dataset.channel = r.channel;
  el('kind').textContent = description;
  el('notes').href = repository + '/releases/tag/' + r.version;
  const groups = new Map();
  for (const item of r.boards) {
    if (!groups.has(item.id)) groups.set(item.id, []);
    groups.get(item.id).push(item);
  }
  el('boards').replaceChildren(
    ...[...groups.values()].map((group) => {
      const item = group[0];
      const single = group.length === 1;
      const hardware = item.id === 'firebeetle';
      return card(
        item,
        item.board,
        single ? item.panel : item.summary,
        single ? 'Review selection' : hardware ? 'Choose panel' : 'Choose layout',
        () => chooseBoard(group),
      );
    }),
  );
  if (groups.has(id)) {
    // Even a direct link must get an explicit hardware choice before USB.
    const group = groups.get(id);
    if (group.length > 1) chooseBoard(group, false);
    else {
      el('boards').hidden = true;
      el('options').hidden = false;
      el('model').textContent = group[0].board;
      el('hint').textContent = 'Confirm that the board and display match your hardware.';
      el('panels').replaceChildren(
        card(group[0], group[0].panel, group[0].description, 'Review selection', () => review(group[0])),
      );
    }
  }
}
function start(list) {
  const order = ['stable', 'beta', 'dev'];
  // The release builder sorts newest first within each channel.
  releases = order.flatMap((channel) => list.filter((r) => r.channel === channel && r.boards.length));
  if (!releases.length) throw Error('No installable releases');
  el('release').replaceChildren(...releases.map((r) => new Option(r.version, r.version)));
  el('release').onchange = () => render();
  render(new URLSearchParams(location.search).get('board')?.toLowerCase());
  el('loading').hidden = true;
  el('versions').hidden = false;
}
function change() {
  const id = selected?.id;
  render(id);
  show(0);
}
tabs[0].onclick = change;
tabs[1].onclick = () => show(1);
el('change').onclick = change;
el('next').onclick = () => show(2);
el('back').onclick = el('again').onclick = () => {
  allBoards();
  show(0);
};
el('reload').onclick = () => location.reload();
show(0, false);

let serial;
let busy = false;
async function connect(consoleOnly) {
  if (busy || !selected || !ready) return;
  const board = selected.id;
  const manifest = el('install').dataset.manifest;
  const msg = el('portStatus');
  msg.textContent = '';
  busy = true;
  el('connect').inert = true;
  document.querySelector('nav').inert = true;
  let port,
    opened = false;
  try {
    // Keep requestPort in the button's user gesture. Do not prompt on selection.
    port = await serial.requestPort(board, el('allPorts').checked);
    if (!port) return;
    await port.open({ baudRate: 115200, bufferSize: 8192 });
    opened = true;
    if (consoleOnly) await serial.logs(port);
    else {
      await serial.install(port, manifest);
      offerSetup(true);
    }
  } catch (e) {
    if (e.name === 'NotFoundError') {
      msg.textContent =
        serial.webSerial && !el('allPorts').checked
          ? 'No port selected. If yours is missing, try Show all ports and connect again.'
          : 'No port selected. Check the cable and wake the board, then try again.';
    } else {
      msg.textContent = 'Could not connect. Close other serial monitors and try again. ' + e.message;
    }
  } finally {
    if (opened) {
      try {
        await port.close();
      } catch {
        msg.textContent = 'Port disconnected or still in use. Reconnect the cable if needed.';
      }
    }
    busy = false;
    el('connect').inert = false;
    document.querySelector('nav').inert = false;
    const next = el('next').className === 'primary' && !consoleOnly;
    el(next ? 'next' : consoleOnly ? 'console' : 'install').focus({ preventScroll: !next });
  }
}
el('install').onclick = () => connect(false);
el('console').onclick = () => connect(true);

async function initUSB() {
  const status = el('compat');
  status.dataset.ready = 'false';
  if (!window.isSecureContext) status.textContent = 'Open the HTTPS installer to use USB.';
  else if (!('serial' in navigator || 'usb' in navigator))
    status.textContent =
      'This browser cannot connect over USB. You can browse layouts here, then install using Chrome, Edge or Firefox on a computer.';
  else {
    try {
      serial = await import('./serial.js');
      el('filter').hidden = !serial.webSerial;
      el('filterHelp').textContent = serial.webSerial
        ? 'Normally only likely USB ports are listed. Use this option if your board is missing.'
        : 'This browser lists devices supported by the USB drivers.';
      ready = true;
      status.dataset.ready = 'true';
      status.textContent = 'USB supported. Choose a port when you install or open the console.';
    } catch {
      status.textContent = 'USB tools failed to load. Reload this page to try again.';
      fail('USB installation unavailable.');
    }
  }
  updateAction();
}
function fail(message) {
  el('failure').hidden = false;
  el('failure').querySelector('span').textContent = message;
}
initUSB();
try {
  const response = await fetch('releases.json', { cache: 'no-store' });
  if (!response.ok) throw Error('Release list unavailable');
  start(await response.json());
} catch {
  el('loading').hidden = true;
  fail('Couldn’t load the firmware list. Check your internet connection.');
}
