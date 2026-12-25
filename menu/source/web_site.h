// SPDX-License-Identifier: GPL-2.0-or-later
// Made by tools/embed_web.py from web/: not to be edited.
#pragma once

#include <cstddef>

namespace Web {
struct SiteFile {
    const char* path;
    const char* type;
    const char* data;
    std::size_t size;
};
inline constexpr SiteFile kSiteFiles[] = {
    {"/", "text/html; charset=utf-8",
R"NX2WEB(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>nx2-flow</title>
<link rel="stylesheet" href="/app.css">
<script src="/app.js" defer></script>
</head>
<body>
<header id="top" hidden>
  <div class="brand">nx2-flow</div>
  <nav>
    <a href="#home" data-i18n="Home">Home</a>
    <a href="#games" data-i18n="Library">Library</a>
    <a href="#send" data-i18n="Send games">Send games</a>
    <a href="#files" data-i18n="Files">Files</a>
  </nav>
  <div class="right">
    <select id="lang" aria-label="Language"><option value="en">English</option><option value="es">Español</option></select>
    <button id="logout" class="ghost" data-i18n="Log out">Log out</button>
  </div>
</header>
<main id="main"></main>
<div id="toast" role="status" hidden></div>
</body>
</html>
)NX2WEB",
     858},
    {"/app.js", "text/javascript; charset=utf-8",
R"NX2WEB(// SPDX-License-Identifier: GPL-2.0-or-later
// nx2-flow's web manager: the page (menu/source/web.h has what it is for). Plain JavaScript, nothing from outside.
'use strict';

// ---------------------------------------------------------------------------------------------- words

const ES = {
  'Home': 'Inicio', 'Library': 'Biblioteca', 'Send games': 'Enviar juegos', 'Files': 'Archivos', 'Log out': 'Cerrar sesión',
  'Password': 'Contraseña', 'Log in': 'Entrar', 'Wrong password': 'Contraseña incorrecta',
  'The password is in the console: Settings > Transfer > Web manager.': 'La contraseña está en la consola: Ajustes > Transferencia > Gestor web.',
  'Menu': 'Menú', 'SD card': 'Tarjeta SD', 'free of': 'libres de', 'Games': 'Juegos', 'Games folder': 'Carpeta de juegos',
  'Last runs that ended badly': 'Últimos arranques que acabaron mal', 'None. Every game ended well.': 'Ninguno. Todos los juegos acabaron bien.',
  'Search': 'Buscar', 'No games.': 'No hay juegos.', 'Settings': 'Ajustes', 'Patches': 'Parches', 'Logs': 'Registros', 'Saves': 'Partidas',
  'Save': 'Guardar', 'Saved': 'Guardado', 'Default': 'Por defecto', 'Other settings': 'Otros ajustes', 'Add a setting': 'Añadir un ajuste',
  'key': 'clave', 'value': 'valor', 'Add': 'Añadir', 'Remove': 'Quitar', 'On': 'Activado', 'Off': 'Desactivado', 'Some on': 'Algunos activados',
  'No patches yet.': 'Aún no hay parches.', 'Send a patch (.ips, .ips32, .pchtxt)': 'Enviar un parche (.ips, .ips32, .pchtxt)',
  'Folder name': 'Nombre de la carpeta', 'Send': 'Enviar', 'Detailed log': 'Registro detallado',
  'Logs every system call, for reports. Slows down loading.': 'Registra cada llamada al sistema, para informes. Hace la carga más lenta.',
  'View': 'Ver', 'Download': 'Descargar', 'No logs yet: start the game once.': 'Aún no hay registros: arranca el juego una vez.',
  'No saves on the card.': 'No hay partidas en la tarjeta.', 'Download as .zip': 'Descargar como .zip',
  'Drop NUP, NSP or XCI files here, or': 'Suelta aquí archivos NUP, NSP o XCI, o', 'choose them': 'elígelos',
  'They go to': 'Van a', 'On a FAT32 card a file of 4 GB or more is sent in parts (.001, .002...).': 'En una tarjeta FAT32, un archivo de 4 GB o más se envía en partes (.001, .002...).',
  'A send cut short goes on from where it was: send the same file again.': 'Un envío interrumpido sigue donde se quedó: vuelve a enviar el mismo archivo.',
  'Waiting': 'En espera', 'Sending': 'Enviando', 'Done': 'Hecho', 'Failed': 'Falló', 'Stop': 'Parar', 'Stopped': 'Parado',
  'Name': 'Nombre', 'Size': 'Tamaño', 'Changed': 'Modificado', 'New folder': 'Carpeta nueva', 'Upload files': 'Subir archivos',
  'Rename': 'Renombrar', 'Delete': 'Borrar', 'New name': 'Nombre nuevo',
  'Delete it? This can\'t be undone.': '¿Borrarlo? No se puede deshacer.', 'Sure? It is deleted for good.': '¿Seguro? Se borra para siempre.',
  'Empty folder.': 'Carpeta vacía.', 'The menu looks for games again by itself.': 'El menú vuelve a buscar juegos solo.',
  'Changes count from the game\'s next start.': 'Los cambios cuentan desde el siguiente arranque del juego.',
  'version': 'versión', 'starts with': 'arranca con', 'Title id': 'Title id', 'Folder': 'Carpeta', 'Speed': 'Velocidad',
  'Not on the shelf (no game of this id is listed).': 'No está en la estantería (no hay ningún juego con este id).',
  'Error': 'Error', 'Logged out': 'Sesión cerrada', 'Back': 'Volver',
};
let lang = localStorage.getItem('nx2-lang') || ((navigator.language || 'en').toLowerCase().startsWith('es') ? 'es' : 'en');
const t = (s) => (lang === 'es' && ES[s]) || s;

// ---------------------------------------------------------------------------------------------- little helpers

const $ = (sel, root = document) => root.querySelector(sel);
function el(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v === undefined || v === null || v === false) continue;
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'text') e.textContent = v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const kid of kids.flat()) {
    if (kid === null || kid === undefined || kid === false) continue;
    e.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
  }
  return e;
}
function size(n) {
  if (n >= 2 ** 30) return (n / 2 ** 30).toFixed(1) + ' GB';
  if (n >= 2 ** 20) return (n / 2 ** 20).toFixed(1) + ' MB';
  return Math.ceil(n / 1024) + ' KB';
}
function when(s) { return s ? new Date(s * 1000).toLocaleString(lang) : ''; }
let toastTimer;
function toast(text, error) {
  const box = $('#toast');
  box.textContent = text;
  box.className = error ? 'error' : '';
  box.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => (box.hidden = true), error ? 6000 : 2500);
}
const q = (o) => Object.entries(o).map(([k, v]) => encodeURIComponent(k) + '=' + encodeURIComponent(v)).join('&');

// Every call: JSON back; X-Nx2 on what changes something (web.h: a page of another site can't send it).
async function api(call, args = {}, opts = {}) {
  const method = opts.method || 'GET';
  const headers = method === 'GET' ? {} : { 'X-Nx2': '1' };
  let body = opts.body;
  if (opts.form) {
    headers['Content-Type'] = 'application/x-www-form-urlencoded';
    body = q(opts.form);
  }
  const res = await fetch('/api/' + call + (Object.keys(args).length ? '?' + q(args) : ''), { method, headers, body, signal: opts.signal });
  if (res.status === 401 && call !== 'login') { showLogin(); throw new Error(t('Log in')); }
  const data = await res.json().catch(() => ({}));
  if (!res.ok && !opts.any) throw Object.assign(new Error(data.error || res.statusText), { status: res.status, data });
  return opts.any ? { status: res.status, data } : data;
}

// ---------------------------------------------------------------------------------------------- pages

const main = () => $('#main');
function page(...kids) { main().replaceChildren(...kids); }

function showLogin() {
  $('#top').hidden = true;
  const input = el('input', { type: 'password', autocomplete: 'current-password', placeholder: t('Password'), autofocus: true });
  const said = el('div', { class: 'bad' });
  const go = async (e) => {
    e.preventDefault();
    try {
      await api('login', {}, { method: 'POST', form: { password: input.value } });
      route();
    } catch (err) { said.textContent = t('Wrong password'); input.select(); }
  };
  page(el('form', { class: 'card login', onsubmit: go },
    el('h1', {}, 'nx2-flow'),
    el('div', { class: 'dim' }, t('The password is in the console: Settings > Transfer > Web manager.')),
    input, said, el('button', { class: 'primary', type: 'submit' }, t('Log in'))));
  input.focus();
}

async function homePage() {
  const h = await api('home');
  const used = h.total ? (h.total - h.free) / h.total : 0;
  const bar = el('div', { class: 'bar' }, el('div'));
  bar.firstChild.style.width = (used * 100).toFixed(1) + '%';
  const crashes = h.crashes.length
    ? el('table', {}, h.crashes.map((c) => el('tr', { class: 'click', onclick: () => (location.hash = '#game/' + c.id) },
        el('td', {}, el('strong', {}, c.title || c.id), el('div', { class: 'dim' }, c.id)),
        el('td', {}, el('div', { class: 'bad' }, c.record || c.ended), c.record ? el('div', { class: 'dim' }, c.ended) : null),
        el('td', { class: 'num dim' }, when(c.when)))))
    : el('div', { class: 'dim' }, t('None. Every game ended well.'));
  page(el('h1', {}, t('Home')),
    el('div', { class: 'stats' },
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('Menu')), el('div', { class: 'big' }, h.version)),
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('SD card') + (h.fs ? ' (' + h.fs.toUpperCase() + ')' : '')),
        el('div', { class: 'big' }, size(h.free)), el('div', { class: 'dim' }, t('free of') + ' ' + size(h.total)), bar)NX2WEB"
R"NX2WEB(),
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('Games')), el('div', { class: 'big' }, h.games),
        el('div', { class: 'dim' }, t('Games folder') + ': ' + h.games_folder))),
    el('h2', {}, t('Last runs that ended badly')), el('div', { class: 'card' }, crashes));
}

function icon(g) {
  return g.icon ? el('img', { class: 'pic', src: '/api/icon?id=' + g.id, alt: '', loading: 'lazy' }) : el('div', { class: 'pic none' }, '🎮');
}

async function gamesPage() {
  const games = await api('games');
  const grid = el('div', { class: 'grid' });
  const search = el('input', { type: 'search', placeholder: t('Search') });
  const draw = () => {
    const s = search.value.trim().toLowerCase();
    const shown = games.filter((g) => !s || (g.title + ' ' + g.id).toLowerCase().includes(s));
    grid.replaceChildren(...(shown.length ? shown.map((g) => el('a', { class: 'tile', href: '#game/' + g.id },
      icon(g), el('div', { class: 'name' }, g.title || g.id), el('div', { class: 'sub' }, [g.form, g.version].filter(Boolean).join(' · ')))) :
      [el('div', { class: 'dim' }, t('No games.'))]));
  };
  search.addEventListener('input', draw);
  draw();
  page(el('div', { class: 'row spread' }, el('h1', {}, t('Library')), search), grid);
}

async function gamePage(id, tab = 'settings') {
  const info = await api('game', { id });
  const g = info.game;
  const tabs = ['settings', 'patches', 'logs', 'saves'];
  const names = { settings: t('Settings'), patches: t('Patches'), logs: t('Logs'), saves: t('Saves') };
  const body = el('div');
  const bar = el('div', { class: 'tabs' }, tabs.map((k) => el('button', { class: k === tab ? 'on' : '', onclick: () => (location.hash = '#game/' + id + '/' + k) }, names[k])));
  const head = el('div', { class: 'row' },
    el('div', { class: 'tile', style: null }, icon(g)),
    el('div', {}, el('h1', {}, g.title || id),
      el('div', { class: 'dim' }, [id, g.form, g.version && t('version') + ' ' + g.version, g.size && size(g.size), g.starts && t('starts with') + ' ' + g.starts].filter(Boolean).join(' · ')),
      g.title ? null : el('div', { class: 'warn' }, t('Not on the shelf (no game of this id is listed).')),
      el('div', { class: 'dim' }, t('Folder') + ': ' + info.folder)));
  head.firstChild.style.width = '110px';
  page(el('a', { href: '#games', class: 'dim' }, '← ' + t('Library')), head, bar, body);
  if (tab === 'settings') settingsTab(body, id, info);
  if (tab === 'patches') patchesTab(body, id, info);
  if (tab === 'logs') logsTab(body, id, info);
  if (tab === 'saves') savesTab(body, id, info);
}

function settingsTab(body, id, info) {
  const now = new Map(info.cfg);
  const wanted = new Map(info.cfg);
  const known = new Set(info.options.map((o) => o.key));
  const saveBtn = el('button', { class: 'primary', disabled: true }, t('Save'));
  const mark = (row, key) => {
    row.classList.toggle('changed', (wanted.get(key) || '') !== (now.get(key) || ''));
    saveBtn.disabled = [...new Set([...wanted.keys(), ...now.keys()])].every((k) => (wanted.get(k) || '') === (now.get(k) || ''));
  };
  const list = el('div', { class: 'card' });
  let group = null;
  for (const o of info.options) {
    if (o.group !== group) { group = o.group; list.append(el('h2', {}, o.group)); }
    const row = el('div', { class: 'setting' });
    let input;
    const value = now.get(o.key) || '';
    if (o.values.length) {
      input = el('select', {}, o.values.map((v, k) => el('option', { value: v, selected: v === value }, o.shown[k] || v || t('Default'))));
      if (!o.values.includes(value)) input.prepend(el('option', { value, selected: true }, value));
    } else {
      input = el('input', { type: 'text', value, placeholder: t('Default') });
    }
    input.addEventListener('input', () => { wanted.set(o.key, input.value); mark(row, o.key); });
    input.addEventListener('change', () => { wanted.set(o.key, input.value); mark(row, o.key); });
    row.append(el('div', { class: 'key' }, o.label, el('code', {}, o.key)), input, el('div', { class: 'help' }, o.help.replace(/\x02/g, ' ')));
    list.append(row);
  }
  // (the keys of game.cfg the menu offers no row for: kept, and changed as text)
  const others = el('div', { class: 'card' }, el('h2', {}, t('Other settings')));
  const otherRow = (key) => {
    const row = el('div', { class: 'setting' });
    const input = el('input', { type: 'text', value: now.get(key) || wanted.get(key) || '' });
    input.addEventListener('input', () => { wanted.set(key, input.value); mark(row, key); });
    row.append(el('div', { class: 'key' }, el('code', {}, key)), el('div', { class: 'row' }, input,
      el('button', { class: 'ghost danger', onclick: () => { wanted.set(key, ''); input.value = ''; mark(row, key); } }, t('Remove'))));
    return row;
  };
  for (const [k] of info.cfg) if (!known.has(k)) others.append(otherRow(k));
  const newKey = el('input', { type: 'text', placeholder: t('key') });
  const newValue = el('input', { type: 'text', placeholder: t('value') });
  others.append(el('div', { class: 'row' }, t('Add a setting') + ':', newKey, '=', newValue, el('button', {
    onclick: () => {
      const k = newKey.value.trim();
      if (!k || /[=\s#]/.test(k)) return;
      wanted.set(k, newValue.value.trim());
      const row = otherRow(k);
      others.insertBefore(row, others.lastChild);
      mark(row, k);
      newKey.value = newValue.value = '';
    },
  }, t('Add'))));
  saveBtn.addEventListener('click', async () => {
    const form = {};
    for (const k of new Set([...wanted.keys(), ...now.keys()])) if ((wanted.get(k) || '') !== (now.get(k) || '')) form['set.' + k] = wanted.get(k) || '';
    try {
      await api('game/cfg', { id }, { method: 'POST', form });
      toast(t('Saved') + '. ' + t('Changes count from the game\'s next start.'));
      gamePage(id, 'settings');
    } catch (e) { toast(t('Error') + ': ' + e.message, true); }
  });
  body.replaceChildren(el('div', { class: 'row spread' }, el('div', { class: 'dim' }, t('Changes count from the game\'s next start.')), saveBtn), list, others);
}

function patchesTab(body, id, info) {
  const rows = info.patches.length ? el('table', {}, info.patches.map((p) => {
    const state = p.on && p.off ? t('Some on') : p.on ? t('On') : t('Off');
    return el('tr', {},
      el('td', {}, el('strong', {}, p.name || '(exefs_patches/)'), p.group ? el('span', { class: 'pill' }, p.group) : null),
      el('td', { class: p.on ? 'ok' : 'dim' }, state),
      el('td', { class: 'num' }, el('button', {
        onclick: async () => {
          try { await api('game/patch', { id, folder: p.name, on: p.on ? 0 : 1 }, { method: 'POST' }); gamePage(id, 'patches'); }
          catch (e) { toast(e.message, true); }
        },
      }, p.on ? t('Off') : t('On'))));
  })) : el('div', { class: 'dim' }, t('No patches yet.'));
  const folder = el('input', { type: 'text', placeholder: t('Folder name') });
  const file = el('input', { type: 'file', accept: '.ips,.ips32,.pchtxt', multiple: true });
  const send = el('button', {
    class: 'primary', onclick: async () => {
      const name = folder.value.trim() || (file.files[0] && file.files[0].name.replace(/\.[^.]+$/, ''));
      if (!name || !file.files.length) return;
      try {
        for (const f of file.files) await api('game/patchfile', { id, folder: name, name: f.name }, { method: 'PUT', body: f });
        toast(t('Saved') + '. ' + t('Changes count from the game\'s next start.'));
        gamePage(id, 'patches');
      } catch (e) { toast(e.message, true); }
    },
  }, t('Send'));
  body.replaceChildren(el('div', { class: 'card' }, rows),
    el('div', { class: 'card' }, el('h2', {}, t('Send a patch (.ips, .ips32, .pchtxt)')), el('div', { class: 'row' }, folder, file, send)));
}

function logsTab(body, id, info) {
  const view = el('pre', { class: 'log', hidden: true });
  const debug = el('button', {
    onclick: async () => {
      try { await api('game/debug', { id, on: info.deb)NX2WEB"
R"NX2WEB(ug ? 0 : 1 }, { method: 'POST' }); gamePage(id, 'logs'); }
      catch (e) { toast(e.message, true); }
    },
  }, info.debug ? t('Off') : t('On'));
  const rows = info.logs.length ? el('table', {}, info.logs.map((l) => el('tr', {},
    el('td', {}, el('strong', {}, l.name)), el('td', { class: 'dim' }, when(l.when)), el('td', { class: 'num' }, size(l.size)),
    el('td', { class: 'num' },
      el('button', {
        onclick: async () => {
          const res = await fetch('/api/game/log?' + q({ id, name: l.name }), { headers: l.size > 2 ** 21 ? { Range: 'bytes=-2097152' } : {} });
          view.textContent = await res.text();
          view.hidden = false;
          if (l.name !== 'crash.txt') view.scrollTop = view.scrollHeight;
        },
      }, t('View')), ' ',
      el('a', { class: 'button', href: '/api/game/log?' + q({ id, name: l.name, dl: 1 }) }, t('Download'))))))
    : el('div', { class: 'dim' }, t('No logs yet: start the game once.'));
  body.replaceChildren(
    el('div', { class: 'card row spread' }, el('div', {}, el('strong', {}, t('Detailed log') + ': '), info.debug ? t('On') : t('Off'),
      el('div', { class: 'dim' }, t('Logs every system call, for reports. Slows down loading.'))), debug),
    el('div', { class: 'card' }, rows), view);
}

function savesTab(body, id, info) {
  body.replaceChildren(el('div', { class: 'card' }, info.slots.length ? el('table', {}, info.slots.map((s) => el('tr', {},
    el('td', {}, el('strong', {}, s)),
    el('td', { class: 'num' }, el('a', { class: 'button', href: '/api/game/slot.zip?' + q({ id, slot: s }) }, t('Download as .zip'))))))
    : el('div', { class: 'dim' }, t('No saves on the card.'))));
}

// ---- send games

const PART = 4294901760;    // (a FAT32 card's parts: web.cpp's kFat32Part)
const PIECE = 8 * 2 ** 20;  // (one request)
const queue = [];
let sending = false;
let home = null;

async function sendPage() {
  home = await api('home');
  const pick = el('input', { type: 'file', multiple: true, accept: '.nsp,.xci,.nup', hidden: true });
  const drop = el('div', { class: 'drop' }, t('Drop NUP, NSP or XCI files here, or') + ' ', el('a', { href: '#', onclick: (e) => { e.preventDefault(); pick.click(); } }, t('choose them')), '.');
  const add = (files) => { for (const f of files) queue.push({ file: f, state: 'Waiting', done: 0, dir: home.games_folder }); drawQueue(); run(); };
  pick.addEventListener('change', () => add(pick.files));
  drop.addEventListener('dragover', (e) => { e.preventDefault(); drop.classList.add('over'); });
  drop.addEventListener('dragleave', () => drop.classList.remove('over'));
  drop.addEventListener('drop', (e) => { e.preventDefault(); drop.classList.remove('over'); add(e.dataTransfer.files); });
  page(el('h1', {}, t('Send games')),
    el('div', { class: 'card' }, drop, pick,
      el('p', { class: 'dim' }, t('They go to') + ' ' + home.games_folder + ' (' + size(home.free) + ' ' + t('free of') + ' ' + size(home.total) + '). ' +
        (home.fs === 'fat32' ? t('On a FAT32 card a file of 4 GB or more is sent in parts (.001, .002...).') + ' ' : '') +
        t('A send cut short goes on from where it was: send the same file again.') + ' ' + t('The menu looks for games again by itself.'))),
    el('div', { class: 'card queue', id: 'queue', hidden: !queue.length }));
  drawQueue();
}

function drawQueue() {
  const box = $('#queue');
  if (!box) return;
  box.hidden = !queue.length;
  box.replaceChildren(...queue.map((j) => {
    const bar = el('div', { class: 'bar' }, el('div'));
    bar.firstChild.style.width = ((j.done / j.file.size) * 100 || 0).toFixed(1) + '%';
    return el('div', { class: 'item' },
      el('div', { class: 'row spread' }, el('strong', {}, j.file.name),
        el('span', { class: j.state === 'Failed' ? 'bad' : j.state === 'Done' ? 'ok' : 'dim' },
          t(j.state) + (j.state === 'Sending' ? ' · ' + size(j.done) + ' / ' + size(j.file.size) + (j.speed ? ' · ' + size(j.speed) + '/s' : '') : '') + (j.why ? ': ' + j.why : '')),
        j.state === 'Sending' || j.state === 'Waiting' ? el('button', { class: 'ghost', onclick: () => { j.stop = true; if (j.abort) j.abort.abort(); j.state = 'Stopped'; drawQueue(); } }, t('Stop')) : null),
      bar);
  }));
}

async function run() {
  if (sending) return;
  sending = true;
  try {
    for (let j; (j = queue.find((x) => x.state === 'Waiting'));) await sendOne(j);
  } finally { sending = false; }
}

async function sendOne(j) {
  j.state = 'Sending';
  drawQueue();
  const f = j.file;
  const parts = home.fs === 'fat32' && f.size >= 2 ** 32 ? Math.ceil(f.size / PART) : 1;
  const started = Date.now();
  let sentNow = 0;
  try {
    for (let p = 0; p < parts; p++) {
      const name = parts > 1 ? f.name + '.' + String(p + 1).padStart(3, '0') : f.name;
      const path = j.dir.replace(/\/$/, '') + '/' + name;
      const from = p * PART, total = Math.min(f.size, from + PART) - from;
      const st = await api('upload', { path });
      let have = st.done ? total : st.have;
      j.done = from + have;
      while (have < total) {
        if (j.stop) return;
        j.abort = new AbortController();
        const piece = f.slice(from + have, from + Math.min(total, have + PIECE));
        const r = await api('upload', { path, offset: have, total }, { method: 'PUT', body: piece, any: true, signal: j.abort.signal });
        if (r.status === 409 && r.data.have !== undefined) { have = r.data.have; continue; }
        if (r.status !== 200) throw new Error(r.data.error || r.status);
        sentNow += r.data.have - have;
        have = r.data.have;
        j.done = from + have;
        j.speed = sentNow / Math.max(0.5, (Date.now() - started) / 1000);
        drawQueue();
      }
    }
    j.state = 'Done';
  } catch (e) {
    if (!j.stop) { j.state = 'Failed'; j.why = e.message; }
  }
  drawQueue();
}

// ---- the card's files

async function filesPage(path = '/') {
  const list = await api('files', { path });
  const join = (name) => (list.path === '/' ? '' : list.path) + '/' + name;
  const crumbs = el('div', { class: 'crumbs' }, el('a', { href: '#files' }, 'sd:/'));
  let at = '';
  for (const part of list.path.split('/').filter(Boolean)) {
    at += '/' + part;
    crumbs.append(el('a', { href: '#files' + encodeURI(at) }, part), ' / ');
  }
  const upload = el('input', { type: 'file', multiple: true, hidden: true });
  upload.addEventListener('change', async () => {
    for (const f of upload.files) {
      const job = { file: f, state: 'Waiting', done: 0, dir: list.path };
      queue.push(job);
      home = home || (await api('home'));
      await sendOne(job);
      if (job.state !== 'Done') toast(f.name + ': ' + (job.why || t(job.state)), true);
    }
    filesPage(list.path);
  });
  const rows = list.items.map((i) => el('tr', { class: i.folder ? 'click' : '', onclick: i.folder ? () => (location.hash = '#files' + encodeURI(join(i.name))) : null },
    el('td', {}, i.folder ? '📁 ' : '📄 ', i.name), el('td', { class: 'num dim' }, i.folder ? '' : size(i.size)),
    el('td', { class: 'num dim' }, when(i.when)),
    el('td', { class: 'num', onclick: (e) => e.stopPropagation() },
      i.folder ? null : el('a', { class: 'button', href: '/api/file?' + q({ path: join(i.name) }) }, t('Download')), ' ',
      el('button', { class: 'ghost', onclick: async () => {
        const to = prompt(t('New name'), i.name);
        if (!to || to === i.name || /[/\\:]/.test(to)) return;
        try { await api('rename', { from: join(i.name), to: join(to) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(e.message, true); }
      } }, t('Rename')), ' ',
      el('button', { class: 'ghost danger', onclick: async () => {
        if (!confirm(i.name + '\n' + t('Delete it? This can\'t be undone.')) || (i.folder && !confirm(t('Sure? It is deleted for good.')))) return;
        try { await api('delete', { path: join(i.name) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(e.message, true); }
      })NX2WEB"
R"NX2WEB( }, t('Delete')))));
  page(el('div', { class: 'row spread' }, el('h1', {}, t('Files')), el('div', { class: 'row' },
      el('button', { onclick: async () => {
        const name = prompt(t('New folder'));
        if (!name || /[/\\:]/.test(name)) return;
        try { await api('mkdir', { path: join(name) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(e.message, true); }
      } }, t('New folder')),
      el('button', { onclick: () => upload.click() }, t('Upload files')), upload)),
    el('div', { class: 'card' }, crumbs, rows.length ? el('table', {}, el('tr', {}, el('th', {}, t('Name')), el('th', { class: 'num' }, t('Size')), el('th', { class: 'num' }, t('Changed')), el('th')), rows)
      : el('div', { class: 'dim' }, t('Empty folder.'))));
}

// ---------------------------------------------------------------------------------------------- where the page is

async function route() {
  const hash = decodeURIComponent(location.hash.slice(1)) || 'home';
  const [name, ...rest] = hash.split('/');
  $('#top').hidden = false;
  for (const a of document.querySelectorAll('nav a')) a.classList.toggle('on', a.getAttribute('href') === '#' + (name === 'game' ? 'games' : name));
  try {
    if (name === 'games') await gamesPage();
    else if (name === 'game') await gamePage(rest[0], rest[1]);
    else if (name === 'send') await sendPage();
    else if (name === 'files') await filesPage('/' + rest.join('/'));
    else await homePage();
  } catch (e) {
    if ($('#top').hidden) return;  // (the login is shown)
    page(el('div', { class: 'card bad' }, t('Error') + ': ' + e.message));
  }
}

function translateStatic() {
  document.documentElement.lang = lang;
  for (const e of document.querySelectorAll('[data-i18n]')) e.textContent = t(e.dataset.i18n);
  $('#lang').value = lang;
}

document.addEventListener('DOMContentLoaded', async () => {
  translateStatic();
  $('#lang').addEventListener('change', () => { lang = $('#lang').value; localStorage.setItem('nx2-lang', lang); translateStatic(); route(); });
  $('#logout').addEventListener('click', async () => { await api('logout', {}, { method: 'POST' }).catch(() => {}); toast(t('Logged out')); showLogin(); });
  window.addEventListener('hashchange', route);
  window.addEventListener('beforeunload', (e) => { if (queue.some((j) => j.state === 'Sending')) e.preventDefault(); });
  const hello = await api('hello').catch(() => ({}));
  if (hello.authed) route(); else showLogin();
});
)NX2WEB",
     26522},
    {"/app.css", "text/css; charset=utf-8",
R"NX2WEB(/* nx2-flow's web manager. No fonts or pictures from outside: the console's network has no internet. */
:root {
  --bg: #15171c; --panel: #1f232b; --line: #2e333d; --text: #e8eaee; --dim: #9aa1ad;
  --accent: #e60012; --accent2: #ff4d5b; --ok: #3ccf7a; --warn: #f2b53a; --bad: #ff5c5c;
  --radius: 10px;
  color-scheme: dark;
}
@media (prefers-color-scheme: light) {
  :root { --bg: #f3f4f7; --panel: #ffffff; --line: #dde0e6; --text: #1b1e24; --dim: #5c6370; color-scheme: light; }
}
* { box-sizing: border-box; }
[hidden] { display: none !important; }
html, body { margin: 0; background: var(--bg); color: var(--text); font: 15px/1.45 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
a { color: inherit; }
header { position: sticky; top: 0; z-index: 5; display: flex; align-items: center; gap: 18px; padding: 10px 18px;
  background: var(--panel); border-bottom: 1px solid var(--line); flex-wrap: wrap; }
.brand { font-weight: 700; letter-spacing: .5px; }
.brand::before { content: ""; display: inline-block; width: 10px; height: 10px; border-radius: 50%; background: var(--accent); margin-right: 8px; }
nav { display: flex; gap: 4px; flex-wrap: wrap; }
nav a { text-decoration: none; padding: 6px 12px; border-radius: 8px; color: var(--dim); }
nav a.on, nav a:hover { color: var(--text); background: var(--line); }
header .right { margin-left: auto; display: flex; gap: 8px; align-items: center; }
main { max-width: 1100px; margin: 0 auto; padding: 18px; }
h1 { font-size: 22px; margin: 4px 0 14px; }
h2 { font-size: 17px; margin: 22px 0 10px; }
.card { background: var(--panel); border: 1px solid var(--line); border-radius: var(--radius); padding: 14px 16px; margin-bottom: 14px; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 12px; }
.tile { background: var(--panel); border: 1px solid var(--line); border-radius: var(--radius); padding: 10px; cursor: pointer; text-decoration: none; display: block; }
.tile:hover { border-color: var(--accent); }
.tile .pic { width: 100%; aspect-ratio: 1; border-radius: 8px; background: var(--line); object-fit: cover; display: block; }
.tile .pic.none { display: flex; align-items: center; justify-content: center; color: var(--dim); font-size: 30px; }
.tile .name { margin-top: 8px; font-weight: 600; font-size: 14px; overflow: hidden; text-overflow: ellipsis; display: -webkit-box; -webkit-line-clamp: 2; -webkit-box-orient: vertical; }
.tile .sub { color: var(--dim); font-size: 12px; }
.stats { display: grid; grid-template-columns: repeat(auto-fit, minmax(180px, 1fr)); gap: 12px; }
.stat .big { font-size: 24px; font-weight: 700; }
.stat .label { color: var(--dim); font-size: 13px; }
.bar { height: 8px; border-radius: 4px; background: var(--line); overflow: hidden; margin-top: 8px; }
.bar > div { height: 100%; background: var(--accent); width: 0; transition: width .2s; }
.dim { color: var(--dim); }
.bad { color: var(--bad); } .ok { color: var(--ok); } .warn { color: var(--warn); }
button, .button { font: inherit; padding: 7px 14px; border-radius: 8px; border: 1px solid var(--line); background: var(--line); color: var(--text); cursor: pointer; text-decoration: none; display: inline-block; }
button:hover, .button:hover { border-color: var(--dim); }
button.primary { background: var(--accent); border-color: var(--accent); color: #fff; }
button.primary:hover { background: var(--accent2); }
button.danger { color: var(--bad); }
button.ghost { background: transparent; }
button:disabled { opacity: .5; cursor: default; }
input[type=text], input[type=password], input[type=search], select, textarea { font: inherit; padding: 7px 10px; border-radius: 8px; border: 1px solid var(--line); background: var(--bg); color: var(--text); }
input[type=search] { width: 100%; max-width: 360px; }
.row { display: flex; gap: 10px; align-items: center; flex-wrap: wrap; }
.spread { justify-content: space-between; }
table { width: 100%; border-collapse: collapse; }
td, th { padding: 7px 8px; border-bottom: 1px solid var(--line); text-align: left; vertical-align: middle; }
th { color: var(--dim); font-weight: 500; font-size: 13px; }
td.num { text-align: right; white-space: nowrap; }
tr.click { cursor: pointer; } tr.click:hover td { background: var(--line); }
.tabs { display: flex; gap: 4px; border-bottom: 1px solid var(--line); margin-bottom: 14px; flex-wrap: wrap; }
.tabs button { background: transparent; border: none; border-bottom: 2px solid transparent; border-radius: 0; color: var(--dim); padding: 8px 12px; }
.tabs button.on { color: var(--text); border-bottom-color: var(--accent); }
.setting { display: grid; grid-template-columns: minmax(160px, 260px) 1fr; gap: 6px 14px; padding: 10px 0; border-bottom: 1px solid var(--line); }
.setting .help { grid-column: 2; color: var(--dim); font-size: 13px; }
.setting.changed .key::after { content: " •"; color: var(--warn); }
.key code { color: var(--dim); font-size: 12px; margin-left: 6px; }
pre.log { background: #0d0f13; color: #d6dae0; padding: 12px; border-radius: 8px; max-height: 65vh; overflow: auto; font-size: 12.5px; white-space: pre-wrap; word-break: break-all; }
.drop { border: 2px dashed var(--line); border-radius: var(--radius); padding: 38px 18px; text-align: center; color: var(--dim); }
.drop.over { border-color: var(--accent); color: var(--text); }
.queue .item { padding: 10px 0; border-bottom: 1px solid var(--line); }
.login { max-width: 360px; margin: 12vh auto; }
.login input { width: 100%; margin: 10px 0; }
.pill { display: inline-block; font-size: 12px; padding: 1px 8px; border-radius: 99px; background: var(--line); color: var(--dim); margin-left: 6px; }
#toast { position: fixed; bottom: 18px; left: 50%; transform: translateX(-50%); background: var(--panel); border: 1px solid var(--line); padding: 10px 16px; border-radius: 8px; box-shadow: 0 6px 24px #0006; z-index: 9; max-width: 90vw; }
#toast.error { border-color: var(--bad); }
.crumbs a { text-decoration: none; color: var(--dim); } .crumbs a:hover { color: var(--text); }
@media (max-width: 640px) { .setting { grid-template-columns: 1fr; } .setting .help { grid-column: 1; } main { padding: 12px; } }
)NX2WEB",
     6156},
};
} // namespace Web
