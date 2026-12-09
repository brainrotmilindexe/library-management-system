/*
 * app.js  --  Interface layer.
 *
 * Everything here renders what the C core returns.  Validation, fine
 * arithmetic, inventory updates and file writes all happen inside the
 * WebAssembly module; this file never decides a rule on its own.
 */

import { api, init, persist, localDateISO, isSharedStorage } from './api.js';

/* ------------------------------------------------------------------ */
/*  Icons                                                              */
/* ------------------------------------------------------------------ */
const PATHS = {
  grid: '<rect x="3.5" y="3.5" width="7" height="7" rx="2"/><rect x="13.5" y="3.5" width="7" height="7" rx="2"/><rect x="3.5" y="13.5" width="7" height="7" rx="2"/><rect x="13.5" y="13.5" width="7" height="7" rx="2"/>',
  users: '<circle cx="9" cy="8" r="3.2"/><path d="M3.5 19.5c.7-3.2 3-5 5.5-5s4.8 1.8 5.5 5"/><path d="M16 5.5a3 3 0 0 1 0 5.6M17.5 14.8c1.6.7 2.7 2.2 3 4.2"/>',
  cap: '<path d="M2.8 9.2 12 5l9.2 4.2L12 13.4 2.8 9.2Z"/><path d="M6.5 11v4.4c0 1.4 2.5 2.6 5.5 2.6s5.5-1.2 5.5-2.6V11"/><path d="M20.5 9.6v5.2"/>',
  book: '<path d="M4.5 4.5h5a3 3 0 0 1 3 3v12a2.4 2.4 0 0 0-2.4-2.4H4.5V4.5Z"/><path d="M19.5 4.5h-5a3 3 0 0 0-3 3v12a2.4 2.4 0 0 1 2.4-2.4h5.6V4.5Z"/>',
  out: '<path d="M4 6.5A2.5 2.5 0 0 1 6.5 4H12v16H6.5A2.5 2.5 0 0 1 4 17.5v-11Z"/><path d="M15.5 8.5 19 12l-3.5 3.5"/><path d="M9.5 12H19"/>',
  back: '<path d="M20 12a8 8 0 1 1-2.6-5.9"/><path d="M19.5 3.5v4.2h-4.2"/>',
  list: '<path d="M8.5 6.5h12M8.5 12h12M8.5 17.5h12"/><circle cx="4.6" cy="6.5" r="1.2"/><circle cx="4.6" cy="12" r="1.2"/><circle cx="4.6" cy="17.5" r="1.2"/>',
  chart: '<path d="M4 20V10M10 20V4M16 20v-7M22 20H2"/>',
  database: '<ellipse cx="12" cy="6" rx="7.5" ry="3"/><path d="M4.5 6v6c0 1.7 3.4 3 7.5 3s7.5-1.3 7.5-3V6"/><path d="M4.5 12v6c0 1.7 3.4 3 7.5 3s7.5-1.3 7.5-3v-6"/>',
  settings: '<path d="M4 7.5h7M15 7.5h5M4 16.5h4M12 16.5h8"/><circle cx="13" cy="7.5" r="2.2"/><circle cx="10" cy="16.5" r="2.2"/>',
  search: '<circle cx="11" cy="11" r="7"/><path d="m20 20-3.2-3.2"/>',
  bell: '<path d="M18 15.5V11a6 6 0 1 0-12 0v4.5L4.5 18h15L18 15.5Z"/><path d="M10 21h4"/>',
  menu: '<path d="M4 7h16M4 12h16M4 17h16"/>',
  plus: '<path d="M12 5v14M5 12h14"/>',
  check: '<path d="m5 12.5 4.5 4.5L19 7"/>',
  alert: '<path d="M12 4.5 2.8 20h18.4L12 4.5Z"/><path d="M12 10v4.5M12 17.4v.2"/>',
  close: '<path d="M6 6l12 12M18 6 6 18"/>',
  download: '<path d="M12 4v11M7.5 10.5 12 15l4.5-4.5"/><path d="M4.5 17.5v2h15v-2"/>',
  upload: '<path d="M12 15V4M7.5 8.5 12 4l4.5 4.5"/><path d="M4.5 17.5v2h15v-2"/>',
  printer: '<path d="M7 9V4h10v5"/><rect x="4" y="9" width="16" height="7" rx="2"/><path d="M7 14h10v6H7z"/>',
  calendar: '<rect x="3.5" y="5" width="17" height="16" rx="3"/><path d="M8 3v4M16 3v4M3.5 10.5h17"/>',
  clock: '<circle cx="12" cy="12" r="8.5"/><path d="M12 7.5V12l3 2"/>',
  chevronLeft: '<path d="m14.5 6-6 6 6 6"/>',
  chevronRight: '<path d="m9.5 6 6 6-6 6"/>',
  shield: '<path d="M12 3.5 5 6v6c0 4.2 3 7 7 8.5 4-1.5 7-4.3 7-8.5V6l-7-2.5Z"/><path d="m9 12 2 2 4-4"/>',
  refresh: '<path d="M20 12a8 8 0 1 1-2.4-5.7"/><path d="M20 4v4.5h-4.5"/>',
  file: '<path d="M13.5 3.5H7a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V9l-5.5-5.5Z"/><path d="M13.5 3.5V9H19"/>',
  user: '<circle cx="12" cy="8" r="3.4"/><path d="M5.5 20c.6-3.6 3.2-5.6 6.5-5.6s5.9 2 6.5 5.6"/>',
  arrowRight: '<path d="M4 12h15M13.5 6.5 20 12l-6.5 5.5"/>',
  spark: '<path d="M12 3.5 13.8 9l5.7 1.8L13.8 12.6 12 18l-1.8-5.4L4.5 10.8 10.2 9 12 3.5Z"/>',
  trash: '<path d="M4.5 7h15M9.5 7V4.5h5V7M6.5 7l.8 12.5h9.4L17.5 7"/>',
  sun: '<circle cx="12" cy="12" r="4"/><path d="M12 2.6v2.1M12 19.3v2.1M2.6 12h2.1M19.3 12h2.1M5.4 5.4l1.5 1.5M17.1 17.1l1.5 1.5M18.6 5.4l-1.5 1.5M6.9 17.1l-1.5 1.5"/>',
  moon: '<path d="M20 13.4A8.3 8.3 0 0 1 10.6 4a8.4 8.4 0 1 0 9.4 9.4Z"/>'
};

function icon(name, size = 18, stroke = 1.8) {
  return `<svg viewBox="0 0 24 24" width="${size}" height="${size}" fill="none" stroke="currentColor" stroke-width="${stroke}" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${PATHS[name] || ''}</svg>`;
}

/* ------------------------------------------------------------------ */
/*  Constants & state                                                  */
/* ------------------------------------------------------------------ */
const NAV = [
  { key: 'dashboard', label: 'Dashboard', icon: 'grid' },
  { key: 'students', label: 'Students', icon: 'users' },
  { key: 'faculty', label: 'Faculty', icon: 'cap' },
  { key: 'inventory', label: 'Book inventory', icon: 'book' },
  { key: 'issue', label: 'Issue books', icon: 'out' },
  { key: 'returns', label: 'Return books', icon: 'back' },
  { key: 'transactions', label: 'Transactions', icon: 'list' },
  { key: 'reports', label: 'Reports', icon: 'chart' },
  { key: 'backup', label: 'Data backup', icon: 'database' },
  { key: 'settings', label: 'Settings', icon: 'settings' }
];

const DEPARTMENTS = [
  'Computer Science', 'Information Technology', 'Electronics', 'Electrical',
  'Mechanical', 'Civil', 'Mathematics', 'Physics', 'Chemistry', 'Management'
];

const YEARS = ['1st Year', '2nd Year', '3rd Year', '4th Year', 'Postgraduate'];

const CATEGORIES = [
  'Computer Science', 'Mathematics', 'Physics', 'Chemistry', 'Electronics',
  'Mechanical Engineering', 'Civil Engineering', 'Management', 'Literature',
  'Reference'
];

const state = {
  settings: null,
  page: 'dashboard',
  inventory: { query: '', filter: 'all', page: 1, rows: [] },
  issue: { type: 'student', person: null, book: null, loans: [] },
  returns: { type: 'student', result: null },
  tx: { personType: 'all', status: 'all', query: '', from: '', to: '', page: 1 },
  report: { type: null, data: null },
  overdue: []
};

const TODAY = localDateISO();

/* Presentation-only preference, remembered in this browser.  Themes do
 * not touch library records or the C policy settings. */
const THEMES = [
  { id: 'navy', name: 'Classic Navy', hint: 'Blue · deep navy', colors: ['#0a1e39', '#2563eb', '#dbeafe'] },
  { id: 'emerald', name: 'Oxford Emerald', hint: 'Green · forest', colors: ['#06332b', '#059669', '#d1fae5'] },
  { id: 'burgundy', name: 'Library Burgundy', hint: 'Wine · burgundy', colors: ['#360a16', '#be123c', '#ffe4e6'] },
  { id: 'royal', name: 'Royal Violet', hint: 'Purple · indigo', colors: ['#1b1042', '#7c3aed', '#ede9fe'] },
  { id: 'graphite', name: 'Graphite Cyan', hint: 'Cyan · charcoal', colors: ['#1b1f24', '#0891b2', '#cffafe'] }
];
const THEME_KEY = 'lms-theme';

/* Light or dark surfaces; the palette stays whatever theme is chosen. */
const MODES = [
  { id: 'light', name: 'Light' },
  { id: 'dark', name: 'Dark' }
];
const MODE_KEY = 'lms-mode';

function applyTheme(id) {
  const meta = THEMES.find((t) => t.id === id) || THEMES[0];
  const theme = meta.id;
  document.documentElement.dataset.theme = theme;
  try {
    localStorage.setItem(THEME_KEY, theme);
  } catch (err) {
    /* Private browsing can block storage; the theme still applies. */
  }

  /* Keep the top-bar switcher in step (it may not exist yet on first run). */
  const dot = document.getElementById('themeDot');
  if (dot) dot.style.background = meta.colors[1];
  const btn = document.getElementById('themeBtn');
  if (btn) btn.title = `Colour theme — ${meta.name}`;
}

applyTheme(document.documentElement.dataset.theme || 'navy');

function applyMode(id) {
  const mode = MODES.some((m) => m.id === id) ? id : 'light';
  document.documentElement.dataset.mode = mode;
  try {
    localStorage.setItem(MODE_KEY, mode);
  } catch (err) {
    /* Private browsing can block storage; the mode still applies. */
  }
  document.querySelectorAll('[data-mode-id]').forEach((btn) =>
    btn.setAttribute('aria-pressed', String(btn.dataset.modeId === mode))
  );
}

/** The Light / Dark pair, shown in Settings and in the top-bar picker. */
function modeRow() {
  const current = document.documentElement.dataset.mode || 'light';
  return `<div class="mode-row" role="group" aria-label="Light or dark appearance">
    ${MODES.map((m) => `<button type="button" class="mode-btn" data-mode-id="${m.id}" aria-pressed="${m.id === current}">
      ${icon(m.id === 'dark' ? 'moon' : 'sun', 15)} ${m.name}
    </button>`).join('')}
  </div>`;
}

applyMode(document.documentElement.dataset.mode || 'light');

/* ------------------------------------------------------------------ */
/*  Tiny helpers                                                       */
/* ------------------------------------------------------------------ */
const esc = (value) =>
  String(value === null || value === undefined ? '' : value).replace(/[&<>"']/g, (c) => (
    { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]
  ));

const inr = (n) => `₹${Number(n || 0).toLocaleString('en-IN')}`;

const fmtDate = (iso) => {
  if (!iso) return '—';
  const d = new Date(`${iso}T00:00:00`);
  if (Number.isNaN(d.getTime())) return esc(iso);
  return d.toLocaleDateString('en-GB', { day: '2-digit', month: 'short', year: 'numeric' });
};

const fmtDateTime = (iso) => fmtDate(iso);

const initials = (name) =>
  String(name || '?')
    .replace(/^(Dr|Prof|Mr|Ms|Mrs)\.?\s+/i, '')
    .split(/\s+/)
    .filter(Boolean)
    .slice(0, 2)
    .map((w) => w[0].toUpperCase())
    .join('');

const plural = (n, one, many) => `${n} ${n === 1 ? one : many}`;

const debounce = (fn, ms = 240) => {
  let t;
  return (...args) => {
    clearTimeout(t);
    t = setTimeout(() => fn(...args), ms);
  };
};

function downloadFile(name, text, mime = 'text/plain;charset=utf-8') {
  const blob = new Blob([text], { type: mime });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = name;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1500);
}

const fileStamp = () => new Date().toISOString().slice(0, 10);

/* ------------------------------------------------------------------ */
/*  UI atoms                                                           */
/* ------------------------------------------------------------------ */
function toast(kind, title, message = '') {
  const root = document.getElementById('toasts');
  const el = document.createElement('div');
  const icons = { success: 'check', error: 'alert', info: 'spark' };
  el.className = `toast ${kind}`;
  el.innerHTML = `<span class="t-icon">${icon(icons[kind] || 'spark', 17)}</span>
    <div><strong>${esc(title)}</strong>${message ? `<span>${esc(message)}</span>` : ''}</div>`;
  root.appendChild(el);
  setTimeout(() => {
    el.classList.add('out');
    setTimeout(() => el.remove(), 240);
  }, 4800);
}

function closeModal() {
  const root = document.getElementById('modalRoot');
  root.innerHTML = '';
  document.body.style.overflow = '';
}

function openModal({ title, subtitle = '', body = '', footer = '', wide = false, onMount }) {
  const root = document.getElementById('modalRoot');
  root.innerHTML = `<div class="modal-backdrop">
      <div class="modal ${wide ? 'wide' : ''}" role="dialog" aria-modal="true" aria-label="${esc(title)}">
        <div class="modal-head">
          <div><h3>${esc(title)}</h3>${subtitle ? `<p>${esc(subtitle)}</p>` : ''}</div>
          <button class="icon-btn modal-close" data-close aria-label="Close dialog">${icon('close', 17)}</button>
        </div>
        <div class="modal-body">${body}</div>
        ${footer ? `<div class="modal-foot">${footer}</div>` : ''}
      </div>
    </div>`;

  const backdrop = root.querySelector('.modal-backdrop');
  const panel = root.querySelector('.modal');
  backdrop.addEventListener('click', (e) => {
    if (e.target === backdrop) closeModal();
  });
  root.querySelector('[data-close]').addEventListener('click', closeModal);
  document.body.style.overflow = 'hidden';
  if (onMount) onMount(panel);
  const focusable = panel.querySelector('input, select, button');
  if (focusable) setTimeout(() => focusable.focus(), 40);
}

function confirmDialog({ title, message, confirmLabel = 'Confirm', danger = false, details = '' }) {
  return new Promise((resolve) => {
    openModal({
      title,
      body: `<p style="font-size:13.5px;line-height:1.65;color:var(--ink-soft)">${esc(message)}</p>${details}`,
      footer: `<button class="btn btn-secondary" data-no>Cancel</button>
               <button class="btn ${danger ? 'btn-danger' : 'btn-primary'}" data-yes>${esc(confirmLabel)}</button>`,
      onMount(panel) {
        panel.querySelector('[data-no]').onclick = () => {
          closeModal();
          resolve(false);
        };
        panel.querySelector('[data-yes]').onclick = () => {
          closeModal();
          resolve(true);
        };
      }
    });
  });
}

function pageHead({ eyebrow, title, subtitle, actions = '' }) {
  return `<div class="page-head">
      <div>
        ${eyebrow ? `<div class="eyebrow">${esc(eyebrow)}</div>` : ''}
        <h1>${esc(title)}</h1>
        ${subtitle ? `<p>${esc(subtitle)}</p>` : ''}
      </div>
      ${actions ? `<div class="page-actions">${actions}</div>` : ''}
    </div>`;
}

function emptyState(iconName, title, text, action = '') {
  return `<div class="empty">
      <div class="empty-icon">${icon(iconName, 21)}</div>
      <strong>${esc(title)}</strong>
      <p>${esc(text)}</p>
      ${action}
    </div>`;
}

function fatalCard(message) {
  return `<div class="card"><div class="card-body">
      <div class="note amber">${icon('alert', 17)}<div><strong>The library core reported a problem.</strong><br>${esc(message)}</div></div>
      <div style="margin-top:14px"><button class="btn btn-secondary" onclick="location.reload()">${icon('refresh', 16)} Reload application</button></div>
    </div></div>`;
}

function tableHtml(columns, rows) {
  if (!rows.length) return '';
  return `<div class="table-wrap"><table class="data">
    <thead><tr>${columns.map((c) => `<th${c.width ? ` style="width:${c.width}"` : ''}>${esc(c.label)}</th>`).join('')}</tr></thead>
    <tbody>${rows.map((row) => `<tr>${columns.map((c) => `<td class="${c.className || ''}">${c.render(row)}</td>`).join('')}</tr>`).join('')}</tbody>
  </table></div>`;
}

function statusChip(loan) {
  if (loan.status === 'returned') return `<span class="chip chip-green chip-dot">Returned</span>`;
  if (loan.overdueDays > 0) return `<span class="chip chip-red chip-dot">Overdue ${loan.overdueDays}d</span>`;
  return `<span class="chip chip-blue chip-dot">On loan</span>`;
}

function skeletonPage() {
  return `<div class="skeleton" style="padding:0">
      <div class="sk-line w40" style="height:22px"></div>
      <div class="sk-line w70" style="height:12px;margin-top:-4px"></div>
      <div class="grid grid-stats" style="margin-top:14px">
        <div class="sk-card"></div><div class="sk-card"></div><div class="sk-card"></div><div class="sk-card"></div>
      </div>
      <div class="sk-card" style="height:190px"></div>
      <div class="sk-card" style="height:150px"></div>
    </div>`;
}

/* ------------------------------------------------------------------ */
/*  Boot & routing                                                     */
/* ------------------------------------------------------------------ */
let routeToken = 0;

async function boot() {
  const bootEl = document.getElementById('boot');
  const message = document.getElementById('bootMessage');
  try {
    const info = await init();
    state.settings = info.settings;
    bootEl.remove();
    document.getElementById('app').hidden = false;
    setupShell(info);
    await route();
    loadOverdueCount();
  } catch (err) {
    console.error(err);
    message.textContent = 'The C library core could not start.';
    message.className = 'boot-error';
    const note = bootEl.querySelector('.boot-note');
    if (note) note.textContent = String(err.message || err);
  }
}

/* The storage wording follows whichever backend is actually in use: the
 * shared server copy on the published site, or this browser's IDBFS copy
 * when the page is served without /api/state. */
function storageInfo() {
  if (isSharedStorage()) {
    return {
      title: 'Shared data store',
      sidebar: 'Records are written by the C program to <code>.dat</code> files on the shared server database, so every visitor sees the same library.',
      footer: 'Business logic in C (WebAssembly) · shared file storage on the server',
      backupSubtitle: 'The C program keeps its records in .dat files on the shared server database. Export them as a single text backup, or restore a validated backup.',
      backupNote: `<strong>One shared library.</strong> Records live in the server database, so every visitor sees the same students, books and loans. Export a backup before making large changes.`,
      chip: 'Shared database',
      persistence: 'Shared server database (D1)',
      notice: 'This installation keeps one shared library: every visitor to this address sees the same records. Use <a href="#/backup">Data backup</a> to keep an external copy.'
    };
  }
  return {
    title: 'Local data store',
    sidebar: 'Records are written by the C program to <code>.dat</code> files held in this browser (IndexedDB).',
    footer: 'Business logic in C (WebAssembly) · file storage via IndexedDB',
    backupSubtitle: 'The C program keeps its records in .dat files inside this browser. Export them as a single text backup, or restore a validated backup.',
    backupNote: `<strong>Local storage only.</strong> This build stores the library in this browser's IndexedDB filesystem (mounted at <code>/data</code>). Records survive refreshes and browser restarts on this computer, but they are not a shared multi-computer database. Export a backup regularly and keep the file safe.`,
    chip: 'IndexedDB',
    persistence: 'Emscripten IDBFS → IndexedDB',
    notice: `This is a single-browser installation. Records are not shared between computers and clearing this site's browser data removes them. Use <a href="#/backup">Data backup</a> to keep an external copy.`
  };
}

function setupShell(info) {
  document.getElementById('brandName').textContent = info.settings.libraryName;
  document.getElementById('storageVersion').textContent = `C core ${info.version}`;
  const storage = storageInfo();
  document.getElementById('storageTitle').textContent = storage.title;
  document.getElementById('storageText').innerHTML = storage.sidebar;
  document.getElementById('footStorage').textContent = storage.footer;
  const date = new Date(`${TODAY}T00:00:00`);
  document.getElementById('dateText').textContent = date.toLocaleDateString('en-GB', {
    weekday: 'short', day: 'numeric', month: 'short', year: 'numeric'
  });

  const nav = document.getElementById('nav');
  nav.innerHTML = `<div class="nav-label">Workspace</div>` +
    NAV.slice(0, 4).map(navItem).join('') +
    `<div class="nav-label">Circulation</div>` +
    NAV.slice(4, 7).map(navItem).join('') +
    `<div class="nav-label">Administration</div>` +
    NAV.slice(7).map(navItem).join('');

  nav.querySelectorAll('a').forEach((link) => {
    link.addEventListener('click', () => closeDrawer());
  });

  document.getElementById('menuBtn').addEventListener('click', openDrawer);
  document.getElementById('sidebarClose').addEventListener('click', closeDrawer);
  document.getElementById('scrim').addEventListener('click', closeDrawer);
  window.addEventListener('hashchange', route);
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      closeDrawer();
      const results = document.getElementById('searchResults');
      if (results) results.hidden = true;
      document.getElementById('notifPanel').hidden = true;
    }
    if (e.key === '/' && !/input|textarea|select/i.test(document.activeElement.tagName)) {
      e.preventDefault();
      document.getElementById('globalSearch').focus();
    }
  });

  setupSearch();
  setupThemePicker();
  setupNotifications();

  /* Someone else changed the shared library while this page was open; the
     server keeps their version, so pull it in and redraw. */
  document.addEventListener('lms:shared-conflict', () => {
    toast('alert', 'Library updated elsewhere', 'Another session changed the shared records. Reloading the latest copy…');
    setTimeout(() => location.reload(), 1400);
  });
}

function navItem(item) {
  return `<a class="nav-item" href="#/${item.key}" data-nav="${item.key}">
      ${icon(item.icon, 18)}<span>${item.label}</span>
      ${item.key === 'transactions' ? '<span class="nav-badge" id="navOverdue" hidden>0</span>' : ''}
    </a>`;
}

function openDrawer() {
  document.getElementById('sidebar').classList.add('open');
  document.getElementById('scrim').hidden = false;
}
function closeDrawer() {
  document.getElementById('sidebar').classList.remove('open');
  document.getElementById('scrim').hidden = true;
}

function setActiveNav(key) {
  document.querySelectorAll('[data-nav]').forEach((el) => {
    el.classList.toggle('active', el.dataset.nav === key);
  });
}

async function route() {
  const key = (location.hash.replace(/^#\/?/, '') || 'dashboard').split('?')[0];
  const item = NAV.find((n) => n.key === key) || NAV[0];
  state.page = item.key;
  setActiveNav(item.key);
  closeDrawer();

  const view = document.getElementById('view');
  const token = ++routeToken;
  view.innerHTML = skeletonPage();
  window.scrollTo({ top: 0, behavior: 'instant' });

  try {
    await PAGES[item.key](view);
    if (token !== routeToken) return;
    view.style.animation = 'none';
    void view.offsetHeight;
    view.style.animation = '';
  } catch (err) {
    console.error(err);
    if (token === routeToken) view.innerHTML = fatalCard(err.message || String(err));
  }
}

/* ------------------------------------------------------------------ */
/*  Dashboard                                                          */
/* ------------------------------------------------------------------ */
const PAGES = {};

PAGES.dashboard = async function (view) {
  const res = await api.dashboard();
  if (!res.ok) { view.innerHTML = fatalCard(res.message); return; }
  const d = res.data;
  const s = d.stats;

  const stats = [
    { label: 'Students', value: s.students, icon: 'users', tone: 'navy', note: 'registered readers' },
    { label: 'Faculty', value: s.faculty, icon: 'cap', tone: 'navy', note: 'teaching staff' },
    { label: 'Book titles', value: s.titles, icon: 'book', tone: 'navy', note: 'catalogued' },
    { label: 'Physical copies', value: s.copies, icon: 'database', tone: 'navy', note: 'owned by the library' },
    { label: 'Available copies', value: s.available, icon: 'check', tone: 'green', note: 'on the shelf now' },
    { label: 'Currently issued', value: s.issued, icon: 'out', tone: 'blue', note: 'active allocations' },
    { label: 'Overdue student books', value: s.overdue, icon: 'clock', tone: s.overdue ? 'red' : 'green', note: s.overdue ? 'past their due date' : 'nothing overdue' },
    { label: 'Outstanding fines', value: inr(s.fines), icon: 'alert', tone: s.fines ? 'amber' : 'green', note: 'recorded on returns' }
  ];

  const statHtml = stats.map((st) => `<div class="stat">
      <div class="stat-top">
        <div class="stat-label">${esc(st.label)}</div>
        <div class="stat-icon ${st.tone}">${icon(st.icon, 17)}</div>
      </div>
      <div class="stat-value">${st.value}</div>
      <div class="stat-note ${st.tone === 'red' ? 'warn' : ''}">${esc(st.note)}</div>
    </div>`).join('');

  const maxMonth = Math.max(1, ...d.monthly.map((m) => Math.max(m.issued, m.returned)));
  const chart = d.monthly.map((m) => `<div class="chart-col">
      <div class="chart-bars">
        <div class="chart-bar" style="height:${Math.max(3, (m.issued / maxMonth) * 145)}px" title="${esc(m.label)}: ${m.issued} issued"></div>
        <div class="chart-bar alt" style="height:${Math.max(3, (m.returned / maxMonth) * 145)}px" title="${esc(m.label)}: ${m.returned} returned"></div>
      </div>
      <span class="chart-label">${esc(m.label).split(' ')[0]}</span>
    </div>`).join('');

  const activity = d.recentActivity.length
    ? `<div class="activity">${d.recentActivity.map((a) => {
        const returned = a.status === 'returned';
        return `<div class="activity-row">
          <div class="activity-icon ${returned ? 'returned' : ''}">${icon(returned ? 'back' : 'out', 15)}</div>
          <div class="activity-main">
            <strong>${esc(a.bookTitle)}</strong>
            <span>${esc(a.personName)} · ${esc(a.personType)} ${returned ? 'returned' : 'borrowed'}</span>
          </div>
          <div class="activity-meta">
            ${esc((returned ? a.returnDate : a.issueDate) || '')}<br>
            <span class="mono" style="font-size:10.5px">${esc(a.txn)}</span>
          </div>
        </div>`;
      }).join('')}</div>`
    : emptyState('list', 'No circulation yet', 'Issue a book to a student or faculty member and it will appear here.');

  const distribution = d.categories.length
    ? `<div class="dist">${d.categories.slice(0, 6).map((c) => {
        const pct = c.copies ? Math.round((c.available / c.copies) * 100) : 0;
        return `<div class="dist-row">
          <div class="dist-top"><strong>${esc(c.category)}</strong><span>${c.available} / ${c.copies} on shelf</span></div>
          <div class="dist-track"><div class="dist-fill ${pct < 40 ? 'warn' : ''}" style="width:${Math.max(4, pct)}%"></div></div>
        </div>`;
      }).join('')}</div>`
    : emptyState('book', 'No books catalogued', 'Add titles in Book inventory to see how copies are distributed.');

  const recentStudents = d.recentStudents.length
    ? `<div class="mini-list">${d.recentStudents.map((st) => `<div class="mini-row">
        <div class="avatar-sm">${esc(initials(st.name))}</div>
        <div class="mini-main"><strong>${esc(st.name)}</strong><span>${esc(st.id)} · ${esc(st.dept)}</span></div>
        <div class="mini-side">${esc(fmtDate(st.created))}</div>
      </div>`).join('')}</div>`
    : emptyState('users', 'No students yet', 'Registered students will be listed here newest first.');

  const recentBooks = d.recentBooks.length
    ? `<div class="mini-list">${d.recentBooks.map((b) => `<div class="mini-row">
        <div class="activity-icon">${icon('book', 15)}</div>
        <div class="mini-main"><strong>${esc(b.title)}</strong><span>${esc(b.author)} · ${esc(b.id)}</span></div>
        <div class="mini-side"><span class="chip ${b.available ? 'chip-green' : 'chip-amber'}">${b.available}/${b.total}</span></div>
      </div>`).join('')}</div>`
    : emptyState('book', 'No books yet', 'Add the first title to start the catalogue.');

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Library overview',
      title: 'Circulation at a glance',
      subtitle: `${d.libraryName} · figures read live from the C record files · ${fmtDate(d.today)}`,
      actions: `<button class="btn btn-secondary" data-refresh>${icon('refresh', 16)} Refresh</button>
                <a class="btn btn-primary" href="#/issue">${icon('out', 16)} Issue a book</a>`
    })}

    <div class="grid grid-stats">${statHtml}</div>

    ${s.consistent ? '' : `<div class="note amber" style="margin-top:16px">${icon('alert', 17)}<div><strong>Inventory check:</strong> the number of copies on loan does not match the active allocations. Open Data backup and restore a known good backup, or tell the administrator.</div></div>`}

    <div class="grid grid-main" style="margin-top:16px">
      <div class="stack">
        <div class="card">
          <div class="card-head">
            <div><h2>Recent issues and returns</h2><p>Newest circulation activity across the library</p></div>
            <a class="link-btn" href="#/transactions">View all</a>
          </div>
          <div class="card-body flush">${activity}</div>
        </div>

        <div class="card">
          <div class="card-head">
            <div><h2>Monthly transactions</h2><p>Issues and returns over the last six months</p></div>
            <div class="chart-legend">
              <span class="legend-item"><span class="legend-swatch"></span>Issued</span>
              <span class="legend-item"><span class="legend-swatch alt"></span>Returned</span>
            </div>
          </div>
          <div class="card-body"><div class="chart">${chart}</div></div>
        </div>
      </div>

      <div class="stack">
        <div class="card">
          <div class="card-head"><div><h2>Quick actions</h2><p>Common desk tasks</p></div></div>
          <div class="card-body">
            <div class="quick-actions">
              <button class="quick accent" data-goto="issue"><span class="q-icon">${icon('out', 15)}</span>Issue a book</button>
              <button class="quick" data-goto="returns"><span class="q-icon">${icon('back', 15)}</span>Record a return</button>
              <button class="quick" data-goto="students"><span class="q-icon">${icon('users', 15)}</span>Register student</button>
              <button class="quick" data-goto="inventory"><span class="q-icon">${icon('book', 15)}</span>Add a book</button>
              <button class="quick" data-goto="backup"><span class="q-icon">${icon('database', 15)}</span>Back up data</button>
            </div>
          </div>
        </div>

        <div class="card">
          <div class="card-head"><div><h2>Inventory distribution</h2><p>Copies available by category</p></div></div>
          <div class="card-body">${distribution}</div>
        </div>

        <div class="card">
          <div class="card-head"><div><h2>Borrowing policy</h2><p>Applied by the C core</p></div><a class="link-btn" href="#/settings">Edit</a></div>
          <div class="card-body">
            <div class="kv">
              <div class="kv-row"><span>Student loan period</span><strong>${d.policy.studentLoanDays} days</strong></div>
              <div class="kv-row"><span>Student fine</span><strong>${inr(d.policy.studentFinePerDay)} / overdue day</strong></div>
              <div class="kv-row"><span>Faculty loan period</span><strong>${d.policy.facultyLoanDays} days</strong></div>
              <div class="kv-row"><span>Faculty fine</span><strong>${d.policy.facultyFinePerDay ? `${inr(d.policy.facultyFinePerDay)} / day` : 'None'}</strong></div>
            </div>
          </div>
        </div>
      </div>
    </div>

    <div class="grid grid-2" style="margin-top:16px">
      <div class="card">
        <div class="card-head"><div><h2>Recently registered students</h2><p>Newest reader records</p></div><a class="link-btn" href="#/students">Directory</a></div>
        <div class="card-body flush">${recentStudents}</div>
      </div>
      <div class="card">
        <div class="card-head"><div><h2>Recently added books</h2><p>Latest catalogue entries</p></div><a class="link-btn" href="#/inventory">Inventory</a></div>
        <div class="card-body flush">${recentBooks}</div>
      </div>
    </div>`;

  view.querySelector('[data-refresh]').addEventListener('click', () => route());
  view.querySelectorAll('[data-goto]').forEach((btn) => {
    btn.addEventListener('click', () => { location.hash = `#/${btn.dataset.goto}`; });
  });
};

/* ------------------------------------------------------------------ */
/*  Student registration                                               */
/* ------------------------------------------------------------------ */
PAGES.students = async function (view) {
  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Readers',
      title: 'Student registration',
      subtitle: 'Register readers and search the student directory. Records are appended to students.dat by the C core.'
    })}
    <div class="split">
      <div class="card">
        <div class="card-head"><div><h2>New student</h2><p>All fields are validated in C</p></div></div>
        <div class="card-body">
          <form id="studentForm" novalidate>
            <div class="form-grid">
              <div class="field">
                <label for="sId">Student ID <span class="req">*</span></label>
                <input class="input" id="sId" name="id" placeholder="S2024007" autocomplete="off" required />
                <span class="hint">Unique, 3–15 characters</span>
              </div>
              <div class="field">
                <label for="sName">Full name <span class="req">*</span></label>
                <input class="input" id="sName" name="name" placeholder="Aarav Sharma" autocomplete="off" required />
              </div>
              <div class="field">
                <label for="sDept">Department <span class="req">*</span></label>
                <input class="input" id="sDept" name="dept" list="deptList" placeholder="Computer Science" autocomplete="off" required />
                <datalist id="deptList">${DEPARTMENTS.map((x) => `<option value="${esc(x)}"></option>`).join('')}</datalist>
              </div>
              <div class="field">
                <label for="sYear">Academic year <span class="req">*</span></label>
                <select class="select" id="sYear" name="year">${YEARS.map((y) => `<option>${esc(y)}</option>`).join('')}</select>
              </div>
              <div class="field span-2">
                <label for="sEmail">Email address <span class="req">*</span></label>
                <input class="input" id="sEmail" name="email" type="email" placeholder="name@university.edu" autocomplete="off" required />
              </div>
              <div class="field span-2">
                <label for="sPhone">Phone number <span class="req">*</span></label>
                <input class="input" id="sPhone" name="phone" inputmode="tel" placeholder="98765 43210" autocomplete="off" required />
              </div>
            </div>
            <div class="form-error" id="studentError">${icon('alert', 16)}<span></span></div>
            <div class="form-actions">
              <button class="btn btn-primary btn-block" type="submit" id="studentSubmit">${icon('plus', 16)} Register student</button>
            </div>
          </form>
        </div>
      </div>

      <div class="card">
        <div class="card-head">
          <div><h2>Student directory</h2><p id="studentCount">Loading…</p></div>
          <div class="search-inline" style="width:250px">
            ${icon('search', 16)}
            <input class="input" id="studentSearch" placeholder="Search ID, name, department…" autocomplete="off" />
          </div>
        </div>
        <div class="card-body flush" id="studentTable">${skeletonRows()}</div>
      </div>
    </div>`;

  const table = view.querySelector('#studentTable');
  const countEl = view.querySelector('#studentCount');
  const search = view.querySelector('#studentSearch');
  const errorBox = view.querySelector('#studentError');
  const form = view.querySelector('#studentForm');

  const load = async (query = '') => {
    const res = await api.students(query);
    if (!res.ok) {
      table.innerHTML = `<div class="card-body">${emptyState('alert', 'Could not read students', res.message)}</div>`;
      return;
    }
    const rows = res.data || [];
    countEl.textContent = query
      ? `${plural(rows.length, 'match', 'matches')} for “${query}”`
      : `${plural(rows.length, 'student', 'students')} registered`;

    if (!rows.length) {
      table.innerHTML = query
        ? emptyState('search', 'No matching students', `Nothing matched “${query}”. Try another ID or name.`)
        : emptyState('users', 'No students registered', 'Use the form to register the first reader.', '');
      return;
    }

    table.innerHTML = tableHtml(
      [
        { label: 'Student', render: (s) => `<div class="cell-person"><div class="avatar-sm">${esc(initials(s.name))}</div><div class="cell-main"><strong>${esc(s.name)}</strong><span class="mono">${esc(s.id)}</span></div></div>` },
        { label: 'Department', render: (s) => `<div class="cell-main"><strong style="font-weight:550">${esc(s.dept)}</strong><span>${esc(s.year)}</span></div>` },
        { label: 'Contact', render: (s) => `<div class="cell-main"><strong style="font-weight:550">${esc(s.email)}</strong><span>${esc(s.phone)}</span></div>` },
        { label: 'Registered', render: (s) => `<span class="chip">${esc(fmtDate(s.created))}</span>` },
        { label: '', className: 'actions', render: (s) => `<button class="btn btn-secondary btn-sm" data-view="${esc(s.id)}">View</button>` }
      ],
      rows
    );

    table.querySelectorAll('[data-view]').forEach((btn) => {
      btn.addEventListener('click', () => showStudent(btn.dataset.view));
    });
  };

  search.addEventListener('input', debounce(() => load(search.value.trim())));
  load('');

  form.addEventListener('submit', async (e) => {
    e.preventDefault();
    errorBox.classList.remove('show');
    const submit = view.querySelector('#studentSubmit');
    const data = Object.fromEntries(new FormData(form).entries());
    submit.disabled = true;
    submit.innerHTML = '<span class="spin"></span> Saving to students.dat…';

    const res = await api.addStudent({ ...data, created: TODAY });
    submit.disabled = false;
    submit.innerHTML = `${icon('plus', 16)} Register student`;

    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      toast('error', 'Student not registered', res.message);
      return;
    }
    await persist();
    toast('success', 'Student registered', `${data.name} (${data.id}) was appended to students.dat.`);
    form.reset();
    view.querySelector('#sId').focus();
    load(search.value.trim());
    loadOverdueCount();
  });
};

function skeletonRows() {
  return `<div class="skeleton">${'<div class="sk-line"></div>'.repeat(6)}</div>`;
}

async function showStudent(id) {
  const [studentRes, loansRes] = await Promise.all([api.student(id), api.activeLoans('student', id)]);
  if (!studentRes.ok) { toast('error', 'Student not found', studentRes.message); return; }
  const s = studentRes.data;
  const loans = loansRes.ok ? loansRes.data : [];
  openModal({
    title: s.name,
    subtitle: `Student record · ${s.id}`,
    body: `
      <div class="person-card" style="margin-bottom:14px">
        <div class="pc-avatar">${esc(initials(s.name))}</div>
        <div><strong>${esc(s.name)}</strong><span>${esc(s.dept)} · ${esc(s.year)}</span></div>
        <div class="pc-side"><span class="chip ${loans.length ? 'chip-blue' : 'chip-green'}">${plural(loans.length, 'active loan', 'active loans')}</span></div>
      </div>
      <div class="kv">
        <div class="kv-row"><span>Student ID</span><strong class="mono">${esc(s.id)}</strong></div>
        <div class="kv-row"><span>Email</span><strong>${esc(s.email)}</strong></div>
        <div class="kv-row"><span>Phone</span><strong>${esc(s.phone)}</strong></div>
        <div class="kv-row"><span>Registered</span><strong>${esc(fmtDate(s.created))}</strong></div>
      </div>
      <div style="margin-top:16px">
        <h4 style="font-size:12.5px;font-weight:650;margin-bottom:9px">Active loans</h4>
        ${loans.length ? loans.map((l) => `<div class="kv" style="margin-bottom:8px">
          <div class="kv-row"><span>${esc(l.bookTitle)}</span><strong class="mono">${esc(l.txn)}</strong></div>
          <div class="kv-row"><span>Issued ${esc(fmtDate(l.issueDate))}</span><strong>Due ${esc(fmtDate(l.dueDate))}</strong></div>
        </div>`).join('') : `<p style="font-size:12.5px;color:var(--muted)">No books currently on loan.</p>`}
      </div>`,
    footer: `<button class="btn btn-secondary" data-close-x>Close</button>`,
    onMount(panel) {
      panel.querySelector('[data-close-x]').onclick = closeModal;
    }
  });
}

/* ------------------------------------------------------------------ */
/*  Faculty registration                                               */
/* ------------------------------------------------------------------ */
PAGES.faculty = async function (view) {
  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Readers',
      title: 'Faculty registration',
      subtitle: 'Faculty borrowers have their own loan period and fine policy, kept separately in settings.'
    })}
    <div class="split">
      <div class="card">
        <div class="card-head"><div><h2>New faculty member</h2><p>Stored in faculty.dat</p></div></div>
        <div class="card-body">
          <form id="facultyForm" novalidate>
            <div class="form-grid">
              <div class="field">
                <label for="fId">Faculty ID <span class="req">*</span></label>
                <input class="input" id="fId" name="id" placeholder="F1004" autocomplete="off" required />
                <span class="hint">Unique, 3–15 characters</span>
              </div>
              <div class="field">
                <label for="fName">Full name <span class="req">*</span></label>
                <input class="input" id="fName" name="name" placeholder="Dr. Meera Iyer" autocomplete="off" required />
              </div>
              <div class="field span-2">
                <label for="fDept">Department <span class="req">*</span></label>
                <input class="input" id="fDept" name="dept" list="deptListFaculty" placeholder="Physics" autocomplete="off" required />
                <datalist id="deptListFaculty">${DEPARTMENTS.map((x) => `<option value="${esc(x)}"></option>`).join('')}</datalist>
              </div>
              <div class="field span-2">
                <label for="fEmail">Email address <span class="req">*</span></label>
                <input class="input" id="fEmail" name="email" type="email" placeholder="name@university.edu" autocomplete="off" required />
              </div>
              <div class="field span-2">
                <label for="fPhone">Phone number <span class="req">*</span></label>
                <input class="input" id="fPhone" name="phone" inputmode="tel" placeholder="98765 43210" autocomplete="off" required />
              </div>
            </div>
            <div class="form-error" id="facultyError">${icon('alert', 16)}<span></span></div>
            <div class="form-actions">
              <button class="btn btn-primary btn-block" type="submit" id="facultySubmit">${icon('plus', 16)} Register faculty member</button>
            </div>
          </form>
        </div>
      </div>

      <div class="card">
        <div class="card-head">
          <div><h2>Faculty directory</h2><p id="facultyCount">Loading…</p></div>
          <div class="search-inline" style="width:250px">
            ${icon('search', 16)}
            <input class="input" id="facultySearch" placeholder="Search ID, name, department…" autocomplete="off" />
          </div>
        </div>
        <div class="card-body flush" id="facultyTable">${skeletonRows()}</div>
      </div>
    </div>`;

  const table = view.querySelector('#facultyTable');
  const countEl = view.querySelector('#facultyCount');
  const search = view.querySelector('#facultySearch');
  const errorBox = view.querySelector('#facultyError');

  const load = async (query = '') => {
    const res = await api.facultyList(query);
    if (!res.ok) {
      table.innerHTML = `<div class="card-body">${emptyState('alert', 'Could not read faculty', res.message)}</div>`;
      return;
    }
    const rows = res.data || [];
    countEl.textContent = query
      ? `${plural(rows.length, 'match', 'matches')} for “${query}”`
      : `${plural(rows.length, 'faculty member', 'faculty members')} registered`;

    if (!rows.length) {
      table.innerHTML = query
        ? emptyState('search', 'No matching faculty', `Nothing matched “${query}”.`)
        : emptyState('cap', 'No faculty registered', 'Register teaching staff so they can borrow books.');
      return;
    }

    table.innerHTML = tableHtml(
      [
        { label: 'Faculty', render: (f) => `<div class="cell-person"><div class="avatar-sm">${esc(initials(f.name))}</div><div class="cell-main"><strong>${esc(f.name)}</strong><span class="mono">${esc(f.id)}</span></div></div>` },
        { label: 'Department', render: (f) => `<strong style="font-weight:550">${esc(f.dept)}</strong>` },
        { label: 'Contact', render: (f) => `<div class="cell-main"><strong style="font-weight:550">${esc(f.email)}</strong><span>${esc(f.phone)}</span></div>` },
        { label: 'Registered', render: (f) => `<span class="chip">${esc(fmtDate(f.created))}</span>` }
      ],
      rows
    );
  };

  search.addEventListener('input', debounce(() => load(search.value.trim())));
  load('');

  view.querySelector('#facultyForm').addEventListener('submit', async (e) => {
    e.preventDefault();
    errorBox.classList.remove('show');
    const submit = view.querySelector('#facultySubmit');
    const data = Object.fromEntries(new FormData(e.target).entries());
    submit.disabled = true;
    submit.innerHTML = '<span class="spin"></span> Saving to faculty.dat…';

    const res = await api.addFaculty({ ...data, created: TODAY });
    submit.disabled = false;
    submit.innerHTML = `${icon('plus', 16)} Register faculty member`;

    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      toast('error', 'Faculty not registered', res.message);
      return;
    }
    await persist();
    toast('success', 'Faculty registered', `${data.name} (${data.id}) was appended to faculty.dat.`);
    e.target.reset();
    load(search.value.trim());
  });
};

/* ------------------------------------------------------------------ */
/*  Book inventory                                                     */
/* ------------------------------------------------------------------ */
const PAGE_SIZE = 8;

PAGES.inventory = async function (view) {
  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Catalogue',
      title: 'Book inventory',
      subtitle: 'Titles, copies and availability. Availability is guarded in C and can never fall below zero.',
      actions: `<a class="btn btn-secondary" href="#/issue">${icon('out', 16)} Issue a copy</a>`
    })}
    <div class="split">
      <div class="card">
        <div class="card-head"><div><h2>Add a book</h2><p>Appended to books.dat</p></div></div>
        <div class="card-body">
          <form id="bookForm" novalidate>
            <div class="form-grid">
              <div class="field">
                <label for="bId">Book ID <span class="req">*</span></label>
                <input class="input" id="bId" name="id" placeholder="B007" autocomplete="off" required />
              </div>
              <div class="field">
                <label for="bIsbn">ISBN <span class="req">*</span></label>
                <input class="input" id="bIsbn" name="isbn" placeholder="9780131103627" autocomplete="off" required />
              </div>
              <div class="field span-2">
                <label for="bTitle">Title <span class="req">*</span></label>
                <input class="input" id="bTitle" name="title" placeholder="The C Programming Language" autocomplete="off" required />
              </div>
              <div class="field span-2">
                <label for="bAuthor">Author <span class="req">*</span></label>
                <input class="input" id="bAuthor" name="author" placeholder="Brian Kernighan & Dennis Ritchie" autocomplete="off" required />
              </div>
              <div class="field">
                <label for="bCategory">Category <span class="req">*</span></label>
                <input class="input" id="bCategory" name="category" list="catList" placeholder="Computer Science" autocomplete="off" required />
                <datalist id="catList">${CATEGORIES.map((x) => `<option value="${esc(x)}"></option>`).join('')}</datalist>
              </div>
              <div class="field">
                <label for="bTotal">Total copies <span class="req">*</span></label>
                <input class="input" id="bTotal" name="total" type="number" min="1" max="9999" step="1" value="1" required />
              </div>
            </div>
            <div class="form-error" id="bookError">${icon('alert', 16)}<span></span></div>
            <div class="form-actions">
              <button class="btn btn-primary btn-block" type="submit" id="bookSubmit">${icon('plus', 16)} Add to catalogue</button>
            </div>
          </form>
        </div>
      </div>

      <div class="card">
        <div class="card-head">
          <div><h2>Catalogue</h2><p id="bookCount">Loading…</p></div>
        </div>
        <div class="card-body" style="padding-bottom:0">
          <div class="toolbar">
            <div class="search-inline">
              ${icon('search', 16)}
              <input class="input" id="bookSearch" placeholder="Search title, author, ISBN or ID…" autocomplete="off" />
            </div>
            <select class="select" id="bookFilter">
              <option value="all">All books</option>
              <option value="available">Available only</option>
              <option value="unavailable">Unavailable only</option>
            </select>
          </div>
        </div>
        <div class="card-body flush" id="bookTable" style="margin-top:12px">${skeletonRows()}</div>
        <div class="card-foot" id="bookFoot" hidden>
          <span id="bookRange"></span>
          <div class="pager" id="bookPager"></div>
        </div>
      </div>
    </div>`;

  const table = view.querySelector('#bookTable');
  const countEl = view.querySelector('#bookCount');
  const foot = view.querySelector('#bookFoot');
  const pager = view.querySelector('#bookPager');
  const range = view.querySelector('#bookRange');
  const search = view.querySelector('#bookSearch');
  const filter = view.querySelector('#bookFilter');
  const errorBox = view.querySelector('#bookError');

  const load = async () => {
    const res = await api.books(state.inventory.query, state.inventory.filter);
    if (!res.ok) {
      table.innerHTML = `<div class="card-body">${emptyState('alert', 'Could not read the catalogue', res.message)}</div>`;
      return;
    }
    state.inventory.rows = res.data || [];
    const total = state.inventory.rows.length;
    const pages = Math.max(1, Math.ceil(total / PAGE_SIZE));
    if (state.inventory.page > pages) state.inventory.page = pages;

    countEl.textContent = `${plural(total, 'title', 'titles')} · ${state.inventory.rows.reduce((sum, b) => sum + b.available, 0)} copies on shelf`;

    if (!total) {
      foot.hidden = true;
      const filtered = state.inventory.query || state.inventory.filter !== 'all';
      table.innerHTML = filtered
        ? emptyState('search', 'No books match', 'Try a different search term or filter.')
        : emptyState('book', 'The catalogue is empty', 'Add the first title using the form on the left.');
      return;
    }

    const start = (state.inventory.page - 1) * PAGE_SIZE;
    const slice = state.inventory.rows.slice(start, start + PAGE_SIZE);

    table.innerHTML = tableHtml(
      [
        {
          label: 'Title',
          render: (b) => `<div class="cell-main"><strong>${esc(b.title)}</strong><span>${esc(b.author)}</span></div>`
        },
        { label: 'Book ID', render: (b) => `<span class="mono">${esc(b.id)}</span>` },
        { label: 'Category', render: (b) => `<span class="chip">${esc(b.category)}</span>` },
        {
          label: 'Copies',
          className: 'num',
          render: (b) => `<span class="chip ${b.available > 0 ? 'chip-green' : 'chip-red'}">${b.available} available</span>
                          <div style="font-size:11px;color:var(--muted);margin-top:3px">${b.total} total · ${b.total - b.available} out</div>`
        },
        {
          label: '',
          className: 'actions',
          render: (b) => `<button class="btn btn-secondary btn-sm" data-edit="${esc(b.id)}">Edit</button>`
        }
      ],
      slice
    );

    foot.hidden = false;
    range.textContent = `Showing ${start + 1}–${start + slice.length} of ${total}`;
    pager.innerHTML = `
      <button data-page="${state.inventory.page - 1}" ${state.inventory.page === 1 ? 'disabled' : ''} aria-label="Previous page">${icon('chevronLeft', 14)}</button>
      ${Array.from({ length: pages }, (_, i) => `<button data-page="${i + 1}" class="${state.inventory.page === i + 1 ? 'active' : ''}">${i + 1}</button>`).join('')}
      <button data-page="${state.inventory.page + 1}" ${state.inventory.page === pages ? 'disabled' : ''} aria-label="Next page">${icon('chevronRight', 14)}</button>`;

    pager.querySelectorAll('[data-page]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const page = Number(btn.dataset.page);
        if (page < 1 || page > pages || page === state.inventory.page) return;
        state.inventory.page = page;
        load();
      });
    });

    table.querySelectorAll('[data-edit]').forEach((btn) => {
      btn.addEventListener('click', () => editBook(btn.dataset.edit, load));
    });
  };

  search.addEventListener('input', debounce(() => {
    state.inventory.query = search.value.trim();
    state.inventory.page = 1;
    load();
  }));
  filter.addEventListener('change', () => {
    state.inventory.filter = filter.value;
    state.inventory.page = 1;
    load();
  });

  load();

  view.querySelector('#bookForm').addEventListener('submit', async (e) => {
    e.preventDefault();
    errorBox.classList.remove('show');
    const submit = view.querySelector('#bookSubmit');
    const data = Object.fromEntries(new FormData(e.target).entries());
    submit.disabled = true;
    submit.innerHTML = '<span class="spin"></span> Writing books.dat…';

    const res = await api.addBook({ ...data, total: Number(data.total), added: TODAY });
    submit.disabled = false;
    submit.innerHTML = `${icon('plus', 16)} Add to catalogue`;

    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      toast('error', 'Book not added', res.message);
      return;
    }
    await persist();
    toast('success', 'Book added', `“${data.title}” was appended with ${data.total} ${Number(data.total) === 1 ? 'copy' : 'copies'}.`);
    e.target.reset();
    view.querySelector('#bTotal').value = '1';
    load();
  });
};

async function editBook(id, refresh) {
  const res = await api.book(id);
  if (!res.ok) { toast('error', 'Book not found', res.message); return; }
  const b = res.data;

  openModal({
    title: 'Edit book',
    subtitle: `${b.id} · ${b.total - b.available} copies currently on loan`,
    body: `<form id="editBookForm">
        <div class="form-grid">
          <div class="field span-2"><label for="eTitle">Title</label><input class="input" id="eTitle" name="title" value="${esc(b.title)}" required /></div>
          <div class="field span-2"><label for="eAuthor">Author</label><input class="input" id="eAuthor" name="author" value="${esc(b.author)}" required /></div>
          <div class="field"><label for="eIsbn">ISBN</label><input class="input" id="eIsbn" name="isbn" value="${esc(b.isbn)}" required /></div>
          <div class="field"><label for="eCategory">Category</label><input class="input" id="eCategory" name="category" value="${esc(b.category)}" required /></div>
          <div class="field"><label for="eTotal">Total copies</label><input class="input" id="eTotal" name="total" type="number" min="1" max="9999" value="${b.total}" required />
            <span class="hint">Available copies are recalculated so issued copies stay out.</span>
          </div>
          <div class="field"><label>On shelf now</label><input class="input" value="${b.available} of ${b.total}" disabled /></div>
        </div>
        <div class="form-error" id="editBookError">${icon('alert', 16)}<span></span></div>
      </form>`,
    footer: `<button class="btn btn-secondary" data-cancel>Cancel</button>
             <button class="btn btn-primary" data-save>${icon('check', 16)} Save changes</button>`,
    onMount(panel) {
      const form = panel.querySelector('#editBookForm');
      const err = panel.querySelector('#editBookError');
      panel.querySelector('[data-cancel]').onclick = closeModal;
      panel.querySelector('[data-save]').onclick = async () => {
        const data = Object.fromEntries(new FormData(form).entries());
        const btn = panel.querySelector('[data-save]');
        btn.disabled = true;
        btn.innerHTML = '<span class="spin"></span> Saving…';
        const saved = await api.updateBook({ ...b, ...data, total: Number(data.total) });
        btn.disabled = false;
        btn.innerHTML = `${icon('check', 16)} Save changes`;
        if (!saved.ok) {
          err.querySelector('span').textContent = saved.message;
          err.classList.add('show');
          return;
        }
        await persist();
        closeModal();
        toast('success', 'Book updated', 'The catalogue record was rewritten in books.dat.');
        refresh();
      };
    }
  });
}

/* ------------------------------------------------------------------ */
/*  Issue books                                                        */
/* ------------------------------------------------------------------ */
PAGES.issue = async function (view) {
  state.issue = { type: 'student', person: null, book: null, loans: [] };

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Circulation',
      title: 'Issue books',
      subtitle: 'Verify the borrower, pick an available copy and the C core records the loan, due date and inventory change.'
    })}
    <div class="split-wide">
      <div class="card">
        <div class="card-head">
          <div><h2>New allocation</h2><p>Students and faculty use separate policies</p></div>
          <div class="tabs" id="issueTabs">
            <button class="tab active" data-type="student">Student</button>
            <button class="tab" data-type="faculty">Faculty</button>
          </div>
        </div>
        <div class="card-body">
          <div class="stack">
            <div class="field">
              <label for="borrowerId" id="borrowerLabel">Student ID <span class="req">*</span></label>
              <div style="display:flex;gap:8px">
                <input class="input" id="borrowerId" placeholder="S2024001" autocomplete="off" />
                <button class="btn btn-secondary" id="verifyBtn">${icon('search', 16)} Verify</button>
              </div>
              <span class="hint" id="borrowerHint">The borrower must already be registered.</span>
            </div>
            <div id="personSlot"></div>

            <div class="field">
              <label for="bookSearch">Find a book <span class="req">*</span></label>
              <div class="search-inline">
                ${icon('search', 16)}
                <input class="input" id="bookSearch" placeholder="Search by title, author or ISBN…" autocomplete="off" />
              </div>
            </div>
            <div id="bookSlot"><p style="font-size:12.5px;color:var(--muted)">Search the catalogue to see copies available now.</p></div>

            <div class="form-grid">
              <div class="field">
                <label for="issueDate">Issue date</label>
                <input class="input" id="issueDate" type="date" value="${TODAY}" />
              </div>
              <div class="field">
                <label>Due date</label>
                <input class="input" id="duePreview" value="Calculated by the C core" disabled />
              </div>
            </div>
            <div class="note" id="policyNote">${icon('clock', 17)}<div></div></div>
            <div class="form-error" id="issueError">${icon('alert', 16)}<span></span></div>
            <div class="form-actions" style="margin-top:0">
              <button class="btn btn-primary btn-block" id="issueBtn">${icon('out', 16)} Issue book</button>
            </div>
          </div>
        </div>
      </div>

      <div class="card">
        <div class="card-head"><div><h2>Active loans</h2><p id="loansCaption">Verify a borrower to see their current loans</p></div></div>
        <div class="card-body flush" id="loansSlot">
          ${emptyState('user', 'No borrower selected', 'Enter an ID and choose Verify to load their active loans.')}
        </div>
      </div>
    </div>`;

  const tabs = view.querySelector('#issueTabs');
  const personSlot = view.querySelector('#personSlot');
  const bookSlot = view.querySelector('#bookSlot');
  const loansSlot = view.querySelector('#loansSlot');
  const loansCaption = view.querySelector('#loansCaption');
  const errorBox = view.querySelector('#issueError');
  const policyNote = view.querySelector('#policyNote');
  const borrowerInput = view.querySelector('#borrowerId');
  const bookSearch = view.querySelector('#bookSearch');

  const updatePolicy = () => {
    const s = state.settings;
    const student = state.issue.type === 'student';
    policyNote.querySelector('div').innerHTML = student
      ? `<strong>Student policy.</strong> The loan period is ${s.studentLoanDays} days; after the due date the fine is ${inr(s.studentFinePerDay)} per calendar day. A borrower may hold up to ${s.maxStudentBooks} books.`
      : `<strong>Faculty policy.</strong> The loan period is ${s.facultyLoanDays} days and the fine is ${s.facultyFinePerDay ? `${inr(s.facultyFinePerDay)} per day` : 'not applied'}. A faculty member may hold up to ${s.maxFacultyBooks} books.`;
  };
  updatePolicy();

  const renderPerson = () => {
    const p = state.issue.person;
    if (!p) { personSlot.innerHTML = ''; return; }
    const type = state.issue.type;
    personSlot.innerHTML = `<div class="person-card">
        <div class="pc-avatar">${esc(initials(p.name))}</div>
        <div><strong>${esc(p.name)}</strong><span>${esc(p.id)} · ${esc(p.dept)}${type === 'student' ? ` · ${esc(p.year)}` : ''}</span></div>
        <div class="pc-side"><span class="chip chip-green chip-dot">Verified</span></div>
      </div>`;
  };

  const renderLoans = () => {
    const loans = state.issue.loans;
    if (!state.issue.person) {
      loansCaption.textContent = 'Verify a borrower to see their current loans';
      loansSlot.innerHTML = emptyState('user', 'No borrower selected', 'Enter an ID and choose Verify to load their active loans.');
      return;
    }
    loansCaption.textContent = `${state.issue.person.name} · ${plural(loans.length, 'active loan', 'active loans')}`;
    if (!loans.length) {
      loansSlot.innerHTML = emptyState('check', 'No books on loan', 'This borrower has nothing outstanding.');
      return;
    }
    loansSlot.innerHTML = tableHtml(
      [
        { label: 'Book', render: (l) => `<div class="cell-main"><strong>${esc(l.bookTitle)}</strong><span class="mono">${esc(l.txn)}</span></div>` },
        { label: 'Due', render: (l) => `<div class="cell-main"><strong style="font-weight:550">${esc(fmtDate(l.dueDate))}</strong><span>Issued ${esc(fmtDate(l.issueDate))}</span></div>` },
        { label: 'Status', render: (l) => statusChip(l) }
      ],
      loans
    );
  };

  const verify = async () => {
    const id = borrowerInput.value.trim();
    if (!id) { toast('info', 'Borrower ID needed', 'Enter the ID printed on the borrower record.'); return; }
    const fn = state.issue.type === 'student' ? api.student : api.faculty;
    const res = await fn(id);
    if (!res.ok) {
      state.issue.person = null;
      state.issue.loans = [];
      renderPerson();
      renderLoans();
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      return;
    }
    errorBox.classList.remove('show');
    state.issue.person = res.data;
    renderPerson();
    const loans = await api.activeLoans(state.issue.type, id);
    state.issue.loans = loans.ok ? loans.data : [];
    renderLoans();
  };

  view.querySelector('#verifyBtn').addEventListener('click', verify);
  borrowerInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') { e.preventDefault(); verify(); }
  });

  tabs.querySelectorAll('.tab').forEach((tab) => {
    tab.addEventListener('click', () => {
      if (tab.dataset.type === state.issue.type) return;
      state.issue.type = tab.dataset.type;
      tabs.querySelectorAll('.tab').forEach((t) => t.classList.toggle('active', t === tab));
      view.querySelector('#borrowerLabel').innerHTML = `${state.issue.type === 'student' ? 'Student ID' : 'Faculty ID'} <span class="req">*</span>`;
      borrowerInput.placeholder = state.issue.type === 'student' ? 'S2024001' : 'F1001';
      state.issue.person = null;
      state.issue.book = null;
      state.issue.loans = [];
      borrowerInput.value = '';
      bookSearch.value = '';
      bookSlot.innerHTML = `<p style="font-size:12.5px;color:var(--muted)">Search the catalogue to see copies available now.</p>`;
      renderPerson();
      renderLoans();
      updatePolicy();
      errorBox.classList.remove('show');
    });
  });

  const searchBooks = debounce(async () => {
    const q = bookSearch.value.trim();
    if (!q) {
      bookSlot.innerHTML = `<p style="font-size:12.5px;color:var(--muted)">Search the catalogue to see copies available now.</p>`;
      return;
    }
    const res = await api.books(q, 'available');
    if (!res.ok) { bookSlot.innerHTML = `<p style="font-size:12.5px;color:var(--red-600)">${esc(res.message)}</p>`; return; }
    const books = (res.data || []).slice(0, 6);
    if (!books.length) {
      bookSlot.innerHTML = `<div class="book-picker"><div style="padding:14px;font-size:12.5px;color:var(--muted)">No available copy matches “${esc(q)}”.</div></div>`;
      return;
    }
    bookSlot.innerHTML = `<div class="book-picker">${books.map((b) => `<button class="book-option" data-book="${esc(b.id)}">
        <div class="bo-main"><strong>${esc(b.title)}</strong><span>${esc(b.author)} · ${esc(b.category)}</span></div>
        <div class="bo-side"><span class="chip chip-green">${b.available} free</span><br><span class="mono" style="font-size:10.5px">${esc(b.id)}</span></div>
      </button>`).join('')}</div>`;
    bookSlot.querySelectorAll('[data-book]').forEach((btn) => {
      btn.addEventListener('click', () => {
        state.issue.book = books.find((b) => b.id === btn.dataset.book);
        renderSelectedBook();
      });
    });
  }, 260);

  function renderSelectedBook() {
    const b = state.issue.book;
    if (!b) return;
    bookSlot.innerHTML = `<div class="selected-book">
        <div class="activity-icon">${icon('book', 15)}</div>
        <div><strong>${esc(b.title)}</strong><span>${esc(b.author)} · ${esc(b.id)} · ${b.available} of ${b.total} available</span></div>
        <div class="sb-side"><button class="link-btn" id="clearBook">Change</button></div>
      </div>
      <p class="hint" style="margin-top:6px">Due date will be ${state.issue.type === 'student' ? state.settings.studentLoanDays : state.settings.facultyLoanDays} calendar days after the issue date, calculated in C.</p>`;
    bookSlot.querySelector('#clearBook').addEventListener('click', () => {
      state.issue.book = null;
      bookSlot.innerHTML = `<div class="book-picker">${''}</div>`;
      bookSearch.value = '';
      bookSearch.focus();
      bookSlot.innerHTML = `<p style="font-size:12.5px;color:var(--muted)">Search the catalogue to see copies available now.</p>`;
    });
  }

  bookSearch.addEventListener('input', searchBooks);

  view.querySelector('#issueBtn').addEventListener('click', async () => {
    errorBox.classList.remove('show');
    if (!state.issue.person) {
      errorBox.querySelector('span').textContent = 'Verify the borrower before issuing a book.';
      errorBox.classList.add('show');
      return;
    }
    if (!state.issue.book) {
      errorBox.querySelector('span').textContent = 'Choose an available book from the search results.';
      errorBox.classList.add('show');
      return;
    }
    const date = view.querySelector('#issueDate').value || TODAY;
    const btn = view.querySelector('#issueBtn');
    btn.disabled = true;
    btn.innerHTML = '<span class="spin"></span> Recording allocation…';

    const res = state.issue.type === 'student'
      ? await api.issueStudent(state.issue.person.id, state.issue.book.id, date)
      : await api.issueFaculty(state.issue.person.id, state.issue.book.id, date);

    btn.disabled = false;
    btn.innerHTML = `${icon('out', 16)} Issue book`;

    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      toast('error', 'Book not issued', res.message);
      return;
    }
    await persist();

    const loan = res.data;
    state.issue.book = null;
    bookSearch.value = '';
    bookSlot.innerHTML = `<p style="font-size:12.5px;color:var(--muted)">Search the catalogue to see copies available now.</p>`;
    await verify();
    loadOverdueCount();

    openModal({
      title: 'Book issued',
      subtitle: `${loan.txn} · recorded in issues.dat`,
      body: `<div class="receipt-hero">
          <div class="receipt-mark">${icon('check', 22)}</div>
          <div class="receipt-sub">Due back on</div>
          <div class="receipt-amount" style="font-size:22px">${esc(fmtDate(loan.dueDate))}</div>
        </div>
        <div class="kv">
          <div class="kv-row"><span>Borrower</span><strong>${esc(loan.personName)} (${esc(loan.personId)})</strong></div>
          <div class="kv-row"><span>Book</span><strong>${esc(loan.bookTitle)}</strong></div>
          <div class="kv-row"><span>Issued</span><strong>${esc(fmtDate(loan.issueDate))}</strong></div>
          <div class="kv-row"><span>Loan period</span><strong>${loan.loanDays} days</strong></div>
          <div class="kv-row"><span>Copies left on shelf</span><strong>${loan.copiesAvailable}</strong></div>
          <div class="kv-row"><span>Transaction</span><strong class="mono">${esc(loan.txn)}</strong></div>
        </div>`,
      footer: `<a class="btn btn-secondary" href="#/returns" data-close-nav>Record a return</a>
               <button class="btn btn-primary" data-close-x>Done</button>`,
      onMount(panel) {
        panel.querySelector('[data-close-x]').onclick = closeModal;
        panel.querySelector('[data-close-nav]').addEventListener('click', closeModal);
      }
    });
  });
};

/* ------------------------------------------------------------------ */
/*  Return books                                                       */
/* ------------------------------------------------------------------ */
PAGES.returns = async function (view) {
  state.returns = { type: 'student', result: null };

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Circulation',
      title: 'Return books',
      subtitle: 'Find an active loan by transaction ID or borrower ID. Overdue days and the fine are calculated by the C core.'
    })}
    <div class="stack">
      <div class="card">
        <div class="card-head">
          <div><h2>Find a loan</h2><p>Transaction IDs look like TXN-00001</p></div>
          <div class="tabs" id="returnTabs">
            <button class="tab active" data-type="student">Student</button>
            <button class="tab" data-type="faculty">Faculty</button>
          </div>
        </div>
        <div class="card-body">
          <div class="toolbar">
            <div class="search-inline" style="flex:1">
              ${icon('search', 16)}
              <input class="input" id="returnLookup" placeholder="TXN-00001 or borrower ID" autocomplete="off" />
            </div>
            <button class="btn btn-primary" id="returnFind">${icon('search', 16)} Find loan</button>
          </div>
          <p class="hint" style="margin-top:8px" id="returnHint">
            Enter a transaction ID to open one loan, or a student ID to list everything they have out.
          </p>
          <div class="form-error" id="returnError">${icon('alert', 16)}<span></span></div>
        </div>
      </div>

      <div id="returnResult">
        ${emptyState('back', 'No loan selected', 'Search for a transaction or borrower to begin a return.')}
      </div>
    </div>`;

  const tabs = view.querySelector('#returnTabs');
  const lookup = view.querySelector('#returnLookup');
  const errorBox = view.querySelector('#returnError');
  const resultSlot = view.querySelector('#returnResult');
  const hint = view.querySelector('#returnHint');

  const find = async () => {
    errorBox.classList.remove('show');
    const value = lookup.value.trim();
    if (!value) { toast('info', 'Nothing to search', 'Enter a transaction or borrower ID.'); return; }

    const isTxn = /^TXN-/i.test(value);
    if (isTxn) {
      const res = await api.findIssue(value.toUpperCase());
      if (!res.ok) {
        errorBox.querySelector('span').textContent = res.message;
        errorBox.classList.add('show');
        return;
      }
      const loan = res.data;
      if (loan.status === 'returned') {
        resultSlot.innerHTML = `<div class="card"><div class="card-body">
            <div class="note amber">${icon('alert', 17)}<div><strong>Already returned.</strong> Transaction ${esc(loan.txn)} was closed on ${esc(fmtDate(loan.returnDate))} with a fine of ${inr(loan.fine)}. A transaction can only be returned once.</div></div>
          </div></div>`;
        return;
      }
      renderLoan(loan);
      return;
    }

    const res = await api.activeLoans(state.returns.type, value);
    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      return;
    }
    const loans = res.data || [];
    if (!loans.length) {
      resultSlot.innerHTML = `<div class="card">${emptyState('check', 'Nothing to return', `No active ${state.returns.type} loans found for “${value}”.`)}</div>`;
      return;
    }
    renderLoanList(loans);
  };

  const renderLoan = (loan) => {
    state.returns.result = loan;
    resultSlot.innerHTML = `<div class="card">
        <div class="card-head"><div><h2>${esc(loan.bookTitle)}</h2><p>Borrowed by ${esc(loan.personName)} · ${esc(loan.personId)}</p></div>${statusChip(loan)}</div>
        <div class="card-body">
          <div class="kv" style="margin-bottom:16px">
            <div class="kv-row"><span>Transaction</span><strong class="mono">${esc(loan.txn)}</strong></div>
            <div class="kv-row"><span>Issue date</span><strong>${esc(fmtDate(loan.issueDate))}</strong></div>
            <div class="kv-row"><span>Due date</span><strong>${esc(fmtDate(loan.dueDate))}</strong></div>
            <div class="kv-row"><span>Days overdue today</span><strong>${loan.overdueDays > 0 ? `${loan.overdueDays} days` : 'Not overdue'}</strong></div>
          </div>
          <div class="field" style="max-width:240px">
            <label for="returnDate">Return date</label>
            <input class="input" id="returnDate" type="date" value="${TODAY}" />
          </div>
          <p class="hint" style="margin-top:8px">${state.returns.type === 'student'
            ? `Fine policy: ${inr(state.settings.studentFinePerDay)} × overdue calendar days. Returning on or before the due date costs nothing.`
            : `Faculty policy: ${state.settings.facultyFinePerDay ? `${inr(state.settings.facultyFinePerDay)} per overdue day` : 'no fine applies'}.`}</p>
          <div class="form-actions">
            <button class="btn btn-primary" id="confirmReturn">${icon('check', 16)} Record return</button>
            <span class="hint">The fine is computed in C when you confirm.</span>
          </div>
          <div class="form-error" id="returnRowError">${icon('alert', 16)}<span></span></div>
        </div>
      </div>`;

    resultSlot.querySelector('#confirmReturn').addEventListener('click', async () => {
      const date = resultSlot.querySelector('#returnDate').value || TODAY;
      const btn = resultSlot.querySelector('#confirmReturn');
      btn.disabled = true;
      btn.innerHTML = '<span class="spin"></span> Closing allocation…';
      const res = await api.returnBook(loan.txn, date);
      btn.disabled = false;
      btn.innerHTML = `${icon('check', 16)} Record return`;

      if (!res.ok) {
        const box = resultSlot.querySelector('#returnRowError');
        box.querySelector('span').textContent = res.message;
        box.classList.add('show');
        toast('error', 'Return not recorded', res.message);
        return;
      }
      await persist();
      toast('success', 'Return recorded', res.data.fine > 0
        ? `Fine of ${inr(res.data.fine)} recorded for ${res.data.overdueDays} overdue days.`
        : 'Returned on time — no fine.');
      showReceipt(res.data);
      loadOverdueCount();
      resultSlot.innerHTML = emptyState('check', 'Return complete', 'Search for another loan to keep going.');
      lookup.value = '';
    });
  };

  const renderLoanList = (loans) => {
    resultSlot.innerHTML = `<div class="card">
        <div class="card-head"><div><h2>Active loans</h2><p>${plural(loans.length, 'loan', 'loans')} found</p></div></div>
        <div class="card-body flush">${tableHtml([
          { label: 'Book', render: (l) => `<div class="cell-main"><strong>${esc(l.bookTitle)}</strong><span class="mono">${esc(l.txn)}</span></div>` },
          { label: 'Borrower', render: (l) => `<div class="cell-main"><strong style="font-weight:550">${esc(l.personName)}</strong><span>${esc(l.personId)}</span></div>` },
          { label: 'Due', render: (l) => `<div class="cell-main"><strong style="font-weight:550">${esc(fmtDate(l.dueDate))}</strong><span>Issued ${esc(fmtDate(l.issueDate))}</span></div>` },
          { label: 'Status', render: (l) => statusChip(l) },
          { label: '', className: 'actions', render: (l) => `<button class="btn btn-secondary btn-sm" data-return="${esc(l.txn)}">Return</button>` }
        ], loans)}</div>
      </div>`;

    resultSlot.querySelectorAll('[data-return]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const loan = loans.find((l) => l.txn === btn.dataset.return);
        renderLoan(loan);
      });
    });
  };

  const showReceipt = (loan) => {
    const overdue = loan.overdueDays || 0;
    openModal({
      title: 'Return receipt',
      subtitle: `${loan.txn} · closed in issues.dat`,
      body: `<div class="receipt-hero">
          <div class="receipt-mark ${loan.fine > 0 ? 'fine' : ''}">${icon(loan.fine > 0 ? 'alert' : 'check', 22)}</div>
          <div class="receipt-sub">Fine payable</div>
          <div class="receipt-amount">${inr(loan.fine)}</div>
          <div class="receipt-sub">${overdue > 0 ? `${plural(overdue, 'day', 'days')} overdue` : 'Returned within the loan period'}</div>
        </div>
        <div class="kv">
          <div class="kv-row"><span>Book</span><strong>${esc(loan.bookTitle)}</strong></div>
          <div class="kv-row"><span>Borrower</span><strong>${esc(loan.personName)} (${esc(loan.personId)})</strong></div>
          <div class="kv-row"><span>Issued</span><strong>${esc(fmtDate(loan.issueDate))}</strong></div>
          <div class="kv-row"><span>Due</span><strong>${esc(fmtDate(loan.dueDate))}</strong></div>
          <div class="kv-row"><span>Returned</span><strong>${esc(fmtDate(loan.returnDate))}</strong></div>
          <div class="kv-row"><span>Copies back on shelf</span><strong>${loan.copiesAvailable}</strong></div>
        </div>`,
      footer: `<a class="btn btn-secondary" href="#/transactions" data-close-nav>View transactions</a>
               <button class="btn btn-primary" data-close-x>Done</button>`,
      onMount(panel) {
        panel.querySelector('[data-close-x]').onclick = closeModal;
        panel.querySelector('[data-close-nav]').addEventListener('click', closeModal);
      }
    });
  };

  view.querySelector('#returnFind').addEventListener('click', find);
  lookup.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') { e.preventDefault(); find(); }
  });

  tabs.querySelectorAll('.tab').forEach((tab) => {
    tab.addEventListener('click', () => {
      state.returns.type = tab.dataset.type;
      tabs.querySelectorAll('.tab').forEach((t) => t.classList.toggle('active', t === tab));
      hint.textContent = state.returns.type === 'student'
        ? 'Enter a transaction ID to open one loan, or a student ID to list everything they have out.'
        : 'Enter a transaction ID, or a faculty ID to list their active allocations.';
      lookup.value = '';
      errorBox.classList.remove('show');
      resultSlot.innerHTML = emptyState('back', 'No loan selected', 'Search for a transaction or borrower to begin a return.');
    });
  });
};

/* ------------------------------------------------------------------ */
/*  Transactions                                                       */
/* ------------------------------------------------------------------ */
PAGES.transactions = async function (view) {
  const prefilter = state.tx.page === 1 && state.tx.status === 'overdue';

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Ledger',
      title: 'Transaction history',
      subtitle: 'Every allocation ever recorded, including closed loans. Filters run inside the C core.',
      actions: `<button class="btn btn-secondary" id="txCsv">${icon('download', 16)} Export CSV</button>`
    })}
    <div class="card">
      <div class="card-body">
        <div class="toolbar">
          <div class="search-inline" style="flex:1">
            ${icon('search', 16)}
            <input class="input" id="txQuery" placeholder="Transaction, borrower, book…" value="${esc(state.tx.query)}" />
          </div>
          <select class="select" id="txType">
            <option value="all">All borrowers</option>
            <option value="student">Students</option>
            <option value="faculty">Faculty</option>
          </select>
          <select class="select" id="txStatus">
            <option value="all">All statuses</option>
            <option value="active">Active issues</option>
            <option value="returned">Returned</option>
            <option value="overdue">Overdue student books</option>
          </select>
          <input class="input" id="txFrom" type="date" title="Issued from" value="${esc(state.tx.from)}" />
          <input class="input" id="txTo" type="date" title="Issued to" value="${esc(state.tx.to)}" />
          <button class="btn btn-secondary" id="txReset">Reset</button>
        </div>
      </div>
      <div class="card-body flush" id="txTable">${skeletonRows()}</div>
      <div class="card-foot" id="txFoot" hidden>
        <span id="txRange"></span>
        <div class="pager" id="txPager"></div>
      </div>
    </div>`;

  const typeEl = view.querySelector('#txType');
  const statusEl = view.querySelector('#txStatus');
  const queryEl = view.querySelector('#txQuery');
  const fromEl = view.querySelector('#txFrom');
  const toEl = view.querySelector('#txTo');
  const table = view.querySelector('#txTable');
  const foot = view.querySelector('#txFoot');
  const pager = view.querySelector('#txPager');
  const range = view.querySelector('#txRange');

  typeEl.value = state.tx.personType;
  statusEl.value = state.tx.status;

  let rows = [];

  const load = async () => {
    const res = await api.transactions(state.tx);
    if (!res.ok) {
      table.innerHTML = `<div class="card-body">${emptyState('alert', 'Could not load transactions', res.message)}</div>`;
      return;
    }
    rows = res.data || [];
    const pages = Math.max(1, Math.ceil(rows.length / 12));
    if (state.tx.page > pages) state.tx.page = pages;
    const start = (state.tx.page - 1) * 12;
    const slice = rows.slice(start, start + 12);

    if (!rows.length) {
      foot.hidden = true;
      table.innerHTML = emptyState('list', 'No transactions match', 'Adjust the filters, or issue a book to create the first transaction.');
      return;
    }

    table.innerHTML = tableHtml(
      [
        {
          label: 'Transaction',
          render: (t) => `<div class="cell-main"><strong class="mono">${esc(t.txn)}</strong><span>${t.personType === 'student' ? 'Student' : 'Faculty'} loan</span></div>`
        },
        {
          label: 'Borrower',
          render: (t) => `<div class="cell-main"><strong style="font-weight:550">${esc(t.personName)}</strong><span class="mono">${esc(t.personId)}</span></div>`
        },
        {
          label: 'Book',
          render: (t) => `<div class="cell-main"><strong style="font-weight:550">${esc(t.bookTitle)}</strong><span class="mono">${esc(t.bookId)}</span></div>`
        },
        { label: 'Issued', render: (t) => esc(fmtDate(t.issueDate)) },
        { label: 'Due', render: (t) => esc(t.dueDate ? fmtDate(t.dueDate) : '—') },
        { label: 'Returned', render: (t) => esc(t.returnDate ? fmtDate(t.returnDate) : '—') },
        { label: 'Status', render: (t) => statusChip(t) },
        { label: 'Fine', className: 'num', render: (t) => (t.fine > 0 ? `<strong>${inr(t.fine)}</strong>` : '—') }
      ],
      slice
    );

    foot.hidden = false;
    range.textContent = `${plural(rows.length, 'transaction', 'transactions')} · showing ${start + 1}–${start + slice.length}`;
    pager.innerHTML = `
      <button data-page="${state.tx.page - 1}" ${state.tx.page === 1 ? 'disabled' : ''}>${icon('chevronLeft', 14)}</button>
      ${Array.from({ length: pages }, (_, i) => `<button data-page="${i + 1}" class="${state.tx.page === i + 1 ? 'active' : ''}">${i + 1}</button>`).join('')}
      <button data-page="${state.tx.page + 1}" ${state.tx.page === pages ? 'disabled' : ''}>${icon('chevronRight', 14)}</button>`;
    pager.querySelectorAll('[data-page]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const page = Number(btn.dataset.page);
        if (page < 1 || page > pages || page === state.tx.page) return;
        state.tx.page = page;
        load();
      });
    });
  };

  const apply = () => {
    state.tx.personType = typeEl.value;
    state.tx.status = statusEl.value;
    state.tx.query = queryEl.value.trim();
    state.tx.from = fromEl.value;
    state.tx.to = toEl.value;
    state.tx.page = 1;
    load();
  };

  typeEl.addEventListener('change', apply);
  statusEl.addEventListener('change', apply);
  queryEl.addEventListener('input', debounce(apply, 300));
  fromEl.addEventListener('change', apply);
  toEl.addEventListener('change', apply);

  view.querySelector('#txReset').addEventListener('click', () => {
    state.tx = { personType: 'all', status: 'all', query: '', from: '', to: '', page: 1 };
    typeEl.value = 'all';
    statusEl.value = 'all';
    queryEl.value = '';
    fromEl.value = '';
    toEl.value = '';
    state.tx.page = 1;
    load();
  });

  view.querySelector('#txCsv').addEventListener('click', () => {
    const csv = api.transactionsCsv(state.tx);
    downloadFile(`library-transactions-${fileStamp()}.csv`, csv, 'text/csv;charset=utf-8');
    toast('success', 'CSV exported', 'The filtered transaction list was downloaded.');
  });

  if (prefilter) statusEl.value = 'overdue';
  load();
};

/* ------------------------------------------------------------------ */
/*  Reports                                                            */
/* ------------------------------------------------------------------ */
const REPORTS = [
  { type: 'inventory', title: 'Complete inventory', text: 'Every title with copies owned and on shelf.', icon: 'book' },
  { type: 'available', title: 'Available books', text: 'Titles with at least one copy ready to issue.', icon: 'check' },
  { type: 'issued', title: 'Issued books', text: 'All active allocations with due dates.', icon: 'out' },
  { type: 'students', title: 'Registered students', text: 'Reader records with active loans and fines.', icon: 'users' },
  { type: 'faculty', title: 'Registered faculty', text: 'Faculty records and their loans.', icon: 'cap' },
  { type: 'overdue', title: 'Overdue student books', text: 'Past due loans with accrued fines.', icon: 'clock' },
  { type: 'fines', title: 'Fine collection', text: 'Fines recorded on completed returns.', icon: 'alert' },
  { type: 'monthly', title: 'Monthly transactions', text: 'Issues, returns and fines for 12 months.', icon: 'chart' }
];

PAGES.reports = async function (view) {
  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Analysis',
      title: 'Library reports',
      subtitle: 'Generated from the record files on demand. Every report can be printed or downloaded as CSV.'
    })}
    <div class="report-grid no-print" id="reportGrid">
      ${REPORTS.map((r) => `<button class="report-card ${state.report.type === r.type ? 'active' : ''}" data-report="${r.type}">
        <div class="rc-icon">${icon(r.icon, 17)}</div>
        <strong>${esc(r.title)}</strong>
        <span>${esc(r.text)}</span>
      </button>`).join('')}
    </div>
    <div style="margin-top:18px" id="reportArea"></div>`;

  const area = view.querySelector('#reportArea');

  const showReport = async (type) => {
    state.report.type = type;
    view.querySelectorAll('[data-report]').forEach((b) => b.classList.toggle('active', b.dataset.report === type));
    area.innerHTML = `<div class="card"><div class="skeleton">${'<div class="sk-line"></div>'.repeat(5)}</div></div>`;
    const res = await api.report(type);
    if (!res.ok) {
      area.innerHTML = `<div class="card"><div class="card-body">${emptyState('alert', 'Report unavailable', res.message)}</div></div>`;
      return;
    }
    const r = res.data;
    state.report.data = r;

    area.innerHTML = `<div class="card" id="printableReport">
        <div class="card-head">
          <div><h2>${esc(r.title)}</h2><p>${plural(r.rowCount, 'record', 'records')} · generated ${esc(fmtDate(TODAY))}</p></div>
          <div class="page-actions no-print">
            <button class="btn btn-secondary btn-sm" id="printReport">${icon('printer', 15)} Print</button>
            <button class="btn btn-secondary btn-sm" id="csvReport">${icon('download', 15)} CSV</button>
          </div>
        </div>
        ${r.summary && r.summary.length ? `<div class="card-body" style="padding-bottom:0"><div class="summary-chips">
          ${r.summary.map((s) => `<span class="summary-chip">${esc(s.label)} <b>${esc(s.value)}</b></span>`).join('')}
        </div></div>` : ''}
        <div class="card-body flush" style="margin-top:12px">
          ${r.rows.length ? tableHtml(r.columns.map((c, i) => ({
            label: c,
            className: i === r.columns.length - 1 || /fine|days|total|available|issued|returned/i.test(c) ? 'num' : '',
            render: (row) => esc(row[i])
          })), r.rows) : emptyState('file', 'Nothing to report yet', 'This report will fill up as records are added.')}
        </div>
        <div class="card-foot no-print"><span>Source: C functions reading the .dat files</span><span>${esc(r.title)}</span></div>
      </div>`;

    const csvBtn = area.querySelector('#csvReport');
    if (csvBtn) csvBtn.addEventListener('click', () => {
      const csv = api.reportCsv(type);
      downloadFile(`library-${type}-${fileStamp()}.csv`, csv, 'text/csv;charset=utf-8');
      toast('success', 'CSV exported', `${r.title} downloaded.`);
    });
    const printBtn = area.querySelector('#printReport');
    if (printBtn) printBtn.addEventListener('click', () => window.print());
  };

  view.querySelectorAll('[data-report]').forEach((btn) => {
    btn.addEventListener('click', () => showReport(btn.dataset.report));
  });

  if (state.report.type) showReport(state.report.type);
  else area.innerHTML = `<div class="card">${emptyState('chart', 'Choose a report', 'Select a report above to generate it from the current records.')}</div>`;
};

/* ------------------------------------------------------------------ */
/*  Data backup                                                        */
/* ------------------------------------------------------------------ */
PAGES.backup = async function (view) {
  const info = await api.dbInfo();

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Administration',
      title: 'Data backup & restore',
      subtitle: storageInfo().backupSubtitle
    })}
    <div class="note">${icon('shield', 18)}<div>${storageInfo().backupNote}</div></div>

    <div class="grid grid-2" style="margin-top:16px">
      <div class="card">
        <div class="card-head"><div><h2>Export a backup</h2><p>One text file with every record</p></div></div>
        <div class="card-body">
          <p style="font-size:12.5px;color:var(--muted);line-height:1.6">The backup contains settings, students, faculty, books, allocations and the audit log, in a plain text format written by the C export function.</p>
          <div style="margin-top:14px;display:flex;gap:9px;flex-wrap:wrap">
            <button class="btn btn-primary" id="exportBtn">${icon('download', 16)} Download backup</button>
          </div>
          <p class="hint" style="margin-top:10px">Suggested name: <code>library-backup-${fileStamp()}.lms</code></p>
        </div>
      </div>

      <div class="card">
        <div class="card-head"><div><h2>Restore from a backup</h2><p>Validated before anything is replaced</p></div></div>
        <div class="card-body">
          <div class="dropzone" id="dropzone">
            ${icon('upload', 22)}
            <strong style="margin-top:8px">Drop a .lms backup file here</strong>
            <p>or choose a file from this computer</p>
            <input type="file" id="backupFile" accept=".lms,.txt,text/plain" hidden />
            <button class="btn btn-secondary btn-sm" id="chooseFile">Choose file</button>
          </div>
          <p class="hint" style="margin-top:10px">Every record and cross-reference is checked first. Nothing is overwritten until you confirm.</p>
        </div>
      </div>
    </div>

    <div class="card" style="margin-top:16px">
      <div class="card-head"><div><h2>Files in the C data directory</h2><p id="fileCaption">${info.ok ? esc(info.data.libraryName) : ''}</p></div><span class="chip chip-blue chip-dot">${esc(storageInfo().chip)}</span></div>
      <div class="card-body flush" id="fileList">${skeletonRows()}</div>
    </div>`;

  const list = view.querySelector('#fileList');
  const renderInfo = async () => {
    const res = await api.dbInfo();
    if (!res.ok) {
      list.innerHTML = `<div class="card-body">${emptyState('alert', 'Could not read file information', res.message)}</div>`;
      return;
    }
    const d = res.data;
    list.innerHTML = `<div class="file-list">${d.files.map((f) => `<div class="file-row">
        <div class="f-icon">${icon('file', 15)}</div>
        <div class="f-main"><strong>${esc(f.name)}</strong><span>${plural(f.records, 'record', 'records')}</span></div>
        <div class="f-side">${(f.bytes / 1024).toFixed(1)} KB</div>
      </div>`).join('')}</div>`;
    view.querySelector('#fileCaption').textContent = `${d.libraryName} · C core ${d.version} · ${plural(d.activeIssues, 'active loan', 'active loans')}`;
  };
  renderInfo();

  view.querySelector('#exportBtn').addEventListener('click', () => {
    const text = api.backupExport();
    if (!text || text.startsWith('{"ok":false')) {
      toast('error', 'Export failed', 'The C core could not read the data files.');
      return;
    }
    downloadFile(`library-backup-${fileStamp()}.lms`, text);
    toast('success', 'Backup exported', 'The file contains every record currently stored.');
  });

  const input = view.querySelector('#backupFile');
  const dropzone = view.querySelector('#dropzone');
  view.querySelector('#chooseFile').addEventListener('click', () => input.click());

  const handleFile = async (file) => {
    if (!file) return;
    const text = await file.text();
    const res = await api.backupValidate(text);
    if (!res.ok) {
      openModal({
        title: 'Backup rejected',
        subtitle: file.name,
        body: `<div class="note amber">${icon('alert', 17)}<div><strong>This file was not restored.</strong><br>${esc(res.message)}</div></div>
               <p style="font-size:12.5px;color:var(--muted);margin-top:12px">Your existing records were not touched.</p>`,
        footer: `<button class="btn btn-primary" data-ok>OK</button>`,
        onMount(panel) { panel.querySelector('[data-ok]').onclick = closeModal; }
      });
      return;
    }

    const c = res.data;
    const confirmed = await confirmDialog({
      title: 'Replace all current records?',
      message: `“${file.name}” passed validation and contains ${c.students} students, ${c.faculty} faculty, ${c.books} books, ${c.issues} allocations and ${c.transactions} audit entries. Restoring it replaces every record ${isSharedStorage() ? 'currently in the shared library' : 'currently in this browser'}. A safety copy of the current data is written first.`,
      confirmLabel: 'Replace records',
      danger: true
    });
    if (!confirmed) return;

    const restored = await api.backupImport(text);
    if (!restored.ok) {
      toast('error', 'Restore failed', restored.message);
      return;
    }
    await persist();
    await renderInfo();
    loadOverdueCount();
    openModal({
      title: 'Backup restored',
      subtitle: file.name,
      body: `<div class="receipt-hero"><div class="receipt-mark">${icon('check', 22)}</div>
             <div class="receipt-sub">Records now in the library</div></div>
        <div class="kv">
          <div class="kv-row"><span>Students</span><strong>${restored.data.students}</strong></div>
          <div class="kv-row"><span>Faculty</span><strong>${restored.data.faculty}</strong></div>
          <div class="kv-row"><span>Books</span><strong>${restored.data.books}</strong></div>
          <div class="kv-row"><span>Allocations</span><strong>${restored.data.issues}</strong></div>
          <div class="kv-row"><span>Audit entries</span><strong>${restored.data.transactions}</strong></div>
        </div>`,
      footer: `<button class="btn btn-primary" data-ok>Done</button>`,
      onMount(panel) { panel.querySelector('[data-ok]').onclick = closeModal; }
    });
    toast('success', 'Backup restored', 'The .dat files were replaced and the dashboard is up to date.');
  };

  input.addEventListener('change', (e) => {
    handleFile(e.target.files[0]);
    input.value = '';
  });

  ['dragenter', 'dragover'].forEach((evt) =>
    dropzone.addEventListener(evt, (e) => { e.preventDefault(); dropzone.classList.add('dragging'); })
  );
  ['dragleave', 'drop'].forEach((evt) =>
    dropzone.addEventListener(evt, (e) => { e.preventDefault(); dropzone.classList.remove('dragging'); })
  );
  dropzone.addEventListener('drop', (e) => {
    const file = e.dataTransfer.files[0];
    if (file) handleFile(file);
  });
};

/* ------------------------------------------------------------------ */
/*  Settings                                                           */
/* ------------------------------------------------------------------ */
PAGES.settings = async function (view) {
  const s = state.settings;

  view.innerHTML = `
    ${pageHead({
      eyebrow: 'Administration',
      title: 'Library settings',
      subtitle: 'Borrowing and fine policy. Student defaults follow the assignment: 21 days and ₹3 per overdue day.'
    })}
    <div class="split">
      <div class="card">
        <div class="card-head"><div><h2>Policy</h2><p>Persisted in settings.dat</p></div></div>
        <div class="card-body">
          <form id="settingsForm" novalidate>
            <div class="field" style="margin-bottom:14px">
              <label for="libraryName">Library name</label>
              <input class="input" id="libraryName" name="libraryName" value="${esc(s.libraryName)}" required />
            </div>

            <div class="policy-grid">
              <div class="policy-card">
                <h3>${icon('users', 15)} Students</h3>
                <p>Assignment policy defaults</p>
                <div class="stack-sm" style="margin-top:12px">
                  <div class="field">
                    <label for="studentLoanDays">Loan period (days)</label>
                    <input class="input" id="studentLoanDays" name="studentLoanDays" type="number" min="1" max="365" value="${s.studentLoanDays}" />
                  </div>
                  <div class="field">
                    <label for="studentFinePerDay">Fine per overdue day (₹)</label>
                    <input class="input" id="studentFinePerDay" name="studentFinePerDay" type="number" min="0" max="500" value="${s.studentFinePerDay}" />
                  </div>
                  <div class="field">
                    <label for="maxStudentBooks">Borrowing limit</label>
                    <input class="input" id="maxStudentBooks" name="maxStudentBooks" type="number" min="1" max="20" value="${s.maxStudentBooks}" />
                  </div>
                </div>
              </div>

              <div class="policy-card">
                <h3>${icon('cap', 15)} Faculty</h3>
                <p>Configured separately — the assignment does not specify faculty borrowing</p>
                <div class="stack-sm" style="margin-top:12px">
                  <div class="field">
                    <label for="facultyLoanDays">Loan period (days)</label>
                    <input class="input" id="facultyLoanDays" name="facultyLoanDays" type="number" min="1" max="365" value="${s.facultyLoanDays}" />
                  </div>
                  <div class="field">
                    <label for="facultyFinePerDay">Fine per overdue day (₹)</label>
                    <input class="input" id="facultyFinePerDay" name="facultyFinePerDay" type="number" min="0" max="500" value="${s.facultyFinePerDay}" />
                    <span class="hint">0 means no faculty fine</span>
                  </div>
                  <div class="field">
                    <label for="maxFacultyBooks">Borrowing limit</label>
                    <input class="input" id="maxFacultyBooks" name="maxFacultyBooks" type="number" min="1" max="20" value="${s.maxFacultyBooks}" />
                  </div>
                </div>
              </div>
            </div>

            <div class="form-error" id="settingsError">${icon('alert', 16)}<span></span></div>
            <div class="form-actions">
              <button class="btn btn-primary" type="submit" id="settingsSubmit">${icon('check', 16)} Save policy</button>
              <span class="hint">Policy changes apply to new issues and returns only.</span>
            </div>
          </form>
        </div>
      </div>

      <div class="stack">
        <div class="card">
          <div class="card-head"><div><h2>Appearance</h2><p>Light or dark, and the colour theme for this browser</p></div></div>
          <div class="card-body">
            ${modeRow()}
            <div class="theme-grid" role="group" aria-label="Colour theme">
              ${THEMES.map((t) => `
                <button type="button" class="theme-option" data-theme-id="${t.id}" aria-pressed="${(document.documentElement.dataset.theme || 'navy') === t.id}">
                  <span class="theme-swatch" style="background:${t.colors[0]}"><i style="background:${t.colors[1]}"></i><i style="background:${t.colors[2]}"></i></span>
                  <span class="theme-name">${t.name}</span>
                  <span class="theme-hint">${t.hint}</span>
                </button>`).join('')}
            </div>
            <p class="hint" style="margin-top:10px">Saved in this browser only; records and policy are unaffected.</p>
          </div>
        </div>

        <div class="card">
          <div class="card-head"><div><h2>Under the hood</h2><p>Where the logic lives</p></div></div>
          <div class="card-body">
            <div class="kv">
              <div class="kv-row"><span>Business logic</span><strong>C compiled to WebAssembly</strong></div>
              <div class="kv-row"><span>Record storage</span><strong>.dat files via fopen/fread/fwrite/fseek</strong></div>
              <div class="kv-row"><span>Persistence</span><strong>${esc(storageInfo().persistence)}</strong></div>
              <div class="kv-row"><span>Interface</span><strong>HTML, CSS and rendering only</strong></div>
              <div class="kv-row"><span>C core version</span><strong>${esc(s.updated ? s.updated : '1.0.0')}</strong></div>
            </div>
          </div>
        </div>

        <div class="card">
          <div class="card-head"><div><h2>Storage notice</h2><p>Read before using real records</p></div></div>
          <div class="card-body">
            <div class="note">${icon('shield', 18)}<div>${storageInfo().notice}</div></div>
          </div>
        </div>
      </div>
    </div>`;

  const errorBox = view.querySelector('#settingsError');

  view.querySelectorAll('[data-theme-id]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const theme = THEMES.find((t) => t.id === btn.dataset.themeId);
      if (!theme) return;
      applyTheme(theme.id);
      view.querySelectorAll('[data-theme-id]').forEach((other) =>
        other.setAttribute('aria-pressed', String(other === btn))
      );
    });
  });

  view.querySelector('#settingsForm').addEventListener('submit', async (e) => {
    e.preventDefault();
    errorBox.classList.remove('show');
    const data = Object.fromEntries(new FormData(e.target).entries());
    const btn = view.querySelector('#settingsSubmit');
    btn.disabled = true;
    btn.innerHTML = '<span class="spin"></span> Saving…';

    const res = await api.saveSettings(data, TODAY);
    btn.disabled = false;
    btn.innerHTML = `${icon('check', 16)} Save policy`;

    if (!res.ok) {
      errorBox.querySelector('span').textContent = res.message;
      errorBox.classList.add('show');
      toast('error', 'Policy not saved', res.message);
      return;
    }
    await persist();
    const fresh = await api.dashboard();
    if (fresh.ok) {
      state.settings = fresh.data.policy;
      document.getElementById('brandName').textContent = fresh.data.policy.libraryName;
    }
    toast('success', 'Policy saved', 'settings.dat was rewritten by the C core.');
    document.getElementById('brandName').textContent = data.libraryName;
  });
};

/* ------------------------------------------------------------------ */
/*  Global search + notifications                                      */
/* ------------------------------------------------------------------ */
function setupSearch() {
  const input = document.getElementById('globalSearch');
  const results = document.getElementById('searchResults');

  const hide = () => { results.hidden = true; };

  const run = debounce(async () => {
    const q = input.value.trim();
    if (q.length < 2) { hide(); return; }
    const [students, books] = await Promise.all([api.students(q), api.books(q, 'all')]);
    const sRows = students.ok ? (students.data || []).slice(0, 4) : [];
    const bRows = books.ok ? (books.data || []).slice(0, 4) : [];

    if (!sRows.length && !bRows.length) {
      results.innerHTML = `<div class="search-empty">Nothing matched “${esc(q)}”.</div>`;
      results.hidden = false;
      return;
    }

    results.innerHTML = `
      ${sRows.length ? `<div class="search-group-label">Students</div>${sRows.map((s) => `
        <button class="search-hit" data-student="${esc(s.id)}">
          <span class="hit-icon">${icon('user', 15)}</span>
          <span class="hit-main"><strong>${esc(s.name)}</strong><span>${esc(s.id)} · ${esc(s.dept)}</span></span>
        </button>`).join('')}` : ''}
      ${bRows.length ? `<div class="search-group-label">Books</div>${bRows.map((b) => `
        <button class="search-hit" data-book="${esc(b.id)}">
          <span class="hit-icon">${icon('book', 15)}</span>
          <span class="hit-main"><strong>${esc(b.title)}</strong><span>${esc(b.author)} · ${b.available}/${b.total} available</span></span>
        </button>`).join('')}` : ''}`;
    results.hidden = false;

    results.querySelectorAll('[data-student]').forEach((btn) => {
      btn.addEventListener('click', () => { hide(); showStudent(btn.dataset.student); });
    });
    results.querySelectorAll('[data-book]').forEach((btn) => {
      btn.addEventListener('click', () => { hide(); showBook(btn.dataset.book); });
    });
  }, 260);

  input.addEventListener('input', run);
  input.addEventListener('focus', () => { if (input.value.trim().length >= 2) run(); });
  document.addEventListener('click', (e) => {
    if (!document.getElementById('globalSearchWrap').contains(e.target)) hide();
  });
}

async function showBook(id) {
  const res = await api.book(id);
  if (!res.ok) { toast('error', 'Book not found', res.message); return; }
  const b = res.data;
  openModal({
    title: b.title,
    subtitle: `${b.id} · ${b.category}`,
    body: `<div class="kv">
        <div class="kv-row"><span>Author</span><strong>${esc(b.author)}</strong></div>
        <div class="kv-row"><span>ISBN</span><strong class="mono">${esc(b.isbn)}</strong></div>
        <div class="kv-row"><span>Copies owned</span><strong>${b.total}</strong></div>
        <div class="kv-row"><span>On shelf</span><strong>${b.available}</strong></div>
        <div class="kv-row"><span>On loan</span><strong>${b.total - b.available}</strong></div>
        <div class="kv-row"><span>Added</span><strong>${esc(fmtDate(b.added))}</strong></div>
      </div>`,
    footer: `<a class="btn btn-secondary" href="#/inventory" data-close-nav>Open inventory</a>
             <button class="btn btn-primary" data-ok>Close</button>`,
    onMount(panel) {
      panel.querySelector('[data-ok]').onclick = closeModal;
      panel.querySelector('[data-close-nav]').addEventListener('click', closeModal);
    }
  });
}

function setupThemePicker() {
  const btn = document.getElementById('themeBtn');
  const panel = document.getElementById('themePanel');
  if (!btn || !panel) return;

  const close = () => {
    panel.hidden = true;
    btn.setAttribute('aria-expanded', 'false');
  };

  const render = () => {
    const current = document.documentElement.dataset.theme || 'navy';
    panel.innerHTML = `<div class="theme-panel-head"><strong>Colour theme</strong><span>Every page</span></div>
      ${modeRow()}
      ${THEMES.map((t) => `<button type="button" class="theme-choice" data-theme-id="${t.id}" aria-pressed="${t.id === current}">
          <span class="theme-swatch" style="background:${t.colors[0]}"><i style="background:${t.colors[1]}"></i><i style="background:${t.colors[2]}"></i></span>
          <span class="theme-choice-text"><strong>${t.name}</strong><small>${t.hint}</small></span>
          <span class="theme-check">${icon('check', 15)}</span>
        </button>`).join('')}`;

    panel.querySelectorAll('[data-theme-id]').forEach((choice) => {
      choice.addEventListener('click', () => {
        applyTheme(choice.dataset.themeId);
        panel.querySelectorAll('[data-theme-id]').forEach((other) =>
          other.setAttribute('aria-pressed', String(other === choice))
        );
        close();
        btn.focus();
      });
    });
  };

  btn.addEventListener('click', (e) => {
    e.stopPropagation();
    const open = panel.hidden;
    if (open) render();
    panel.hidden = !open;
    btn.setAttribute('aria-expanded', String(open));
    /* Move focus into the list for keyboard users only; a pointer click
     * would otherwise paint a focus ring on the selected row. */
    if (open && e.detail === 0) {
      const selected = panel.querySelector('[aria-pressed="true"]');
      if (selected) selected.focus();
    }
  });

  /* One handler covers the Light / Dark switch wherever it is rendered. */
  document.addEventListener('click', (e) => {
    const modeBtn = e.target.closest('[data-mode-id]');
    if (!modeBtn) return;
    applyMode(modeBtn.dataset.modeId);
    if (!panel.hidden) close();
  });

  document.addEventListener('click', (e) => {
    if (!panel.hidden && !panel.contains(e.target) && !btn.contains(e.target)) close();
  });
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && !panel.hidden) {
      close();
      btn.focus();
    }
  });
}

function setupNotifications() {
  const btn = document.getElementById('notifBtn');
  const panel = document.getElementById('notifPanel');

  btn.addEventListener('click', async (e) => {
    e.stopPropagation();
    const open = panel.hidden;
    panel.hidden = !open;
    btn.setAttribute('aria-expanded', String(open));
    if (!open) return;

    const res = await api.transactions({ personType: 'student', status: 'overdue' });
    const rows = res.ok ? res.data : [];
    panel.innerHTML = `<div class="notif-head"><strong>Overdue student books</strong><span>${plural(rows.length, 'loan', 'loans')}</span></div>
      ${rows.length ? rows.slice(0, 6).map((l) => `<div class="notif-item">
          <span class="dot"></span>
          <div><strong>${esc(l.bookTitle)}</strong><span>${esc(l.personName)} · ${plural(l.overdueDays, 'day', 'days')} late · ${esc(l.dueDate)}</span></div>
        </div>`).join('') : `<div class="notif-empty">No overdue student loans.</div>`}
      ${rows.length ? `<div style="padding:8px 10px"><a class="link-btn" href="#/transactions" id="notifAll">View all overdue books</a></div>` : ''}`;

    const all = panel.querySelector('#notifAll');
    if (all) all.addEventListener('click', () => {
      state.tx = { personType: 'student', status: 'overdue', query: '', from: '', to: '', page: 1 };
      panel.hidden = true;
    });
  });

  document.addEventListener('click', (e) => {
    if (!panel.contains(e.target) && e.target !== btn && !btn.contains(e.target)) {
      panel.hidden = true;
      btn.setAttribute('aria-expanded', 'false');
    }
  });
}

async function loadOverdueCount() {
  const res = await api.transactions({ personType: 'student', status: 'overdue' });
  const count = res.ok ? (res.data || []).length : 0;
  state.overdue = res.ok ? res.data : [];
  const badge = document.getElementById('notifBadge');
  badge.hidden = count === 0;
  badge.textContent = count > 9 ? '9+' : String(count);
  const navBadge = document.getElementById('navOverdue');
  if (navBadge) {
    navBadge.hidden = count === 0;
    navBadge.textContent = String(count);
  }
}

document.addEventListener('DOMContentLoaded', boot);
