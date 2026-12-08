/*
 * api.js  --  The only JavaScript that talks to the C program.
 *
 * Every function below calls an exported C function and returns what C
 * decided.  There is no business logic here: no validation, no fine
 * arithmetic, no inventory bookkeeping.  C owns all of that.
 *
 * The .dat files live in /data, mounted on Emscripten's IDBFS backend.
 *
 * When the page is served with the shared backend (/api/state), the files
 * are read from the server at start-up and written back after every
 * change, so all visitors work on one shared library.  On a plain static
 * server that endpoint does not exist and the IndexedDB copy is used on
 * its own, exactly as before.
 */

import createLibraryModule from './library.js';

let Module = null;
const wrapped = new Map();

const DATA_DIR = '/data';
const DATA_FILES = [
  'students.dat',
  'faculty.dat',
  'books.dat',
  'issues.dat',
  'transactions.dat',
  'settings.dat'
];
const STATE_URL = 'api/state';

let sharedMode = false;
let sharedVersion = 0;

/** True when the page is backed by the shared server copy (/api/state). */
export function isSharedStorage() {
  return sharedMode;
}

const bytesToBase64 = (bytes) => {
  let text = '';
  const chunk = 0x8000;
  for (let i = 0; i < bytes.length; i += chunk) {
    text += String.fromCharCode(...bytes.subarray(i, i + chunk));
  }
  return btoa(text);
};

const base64ToBytes = (text) => {
  const raw = atob(text);
  const bytes = new Uint8Array(raw.length);
  for (let i = 0; i < raw.length; i += 1) bytes[i] = raw.charCodeAt(i);
  return bytes;
};

function syncfs(populate) {
  return new Promise((resolve, reject) => {
    if (!Module) return resolve();
    Module.FS.syncfs(populate, (err) => (err ? reject(err) : resolve()));
  });
}

/** Copy the shared .dat files handed back by the server into the C filesystem. */
async function applyServerFiles(files) {
  let wrote = false;
  for (const name of DATA_FILES) {
    const encoded = files && files[name];
    if (typeof encoded !== 'string') continue;
    Module.FS.writeFile(`${DATA_DIR}/${name}`, base64ToBytes(encoded));
    wrote = true;
  }
  if (wrote) await syncfs(false);
}

/**
 * Pull the shared library from the server.  A missing endpoint (plain
 * python3 -m http.server) or an offline browser leaves the page on its
 * local IndexedDB copy.
 */
async function loadSharedState() {
  try {
    const res = await fetch(STATE_URL, { headers: { accept: 'application/json' }, cache: 'no-store' });
    if (!res.ok) return;
    const state = await res.json();
    sharedMode = true;
    sharedVersion = Number(state.version) || 0;
    await applyServerFiles(state.files || {});
  } catch (err) {
    /* No shared backend available: keep working on the local copy. */
  }
}

/** Local calendar date of the browser as YYYY-MM-DD. */
export function localDateISO(date = new Date()) {
  const y = date.getFullYear();
  const m = String(date.getMonth() + 1).padStart(2, '0');
  const d = String(date.getDate()).padStart(2, '0');
  return `${y}-${m}-${d}`;
}

function invoke(name, args) {
  if (!Module) throw new Error('The library core is not loaded yet');
  const types = args.map((a) => (typeof a === 'number' ? 'number' : 'string'));
  const key = `${name}:${types.join(',')}`;
  let fn = wrapped.get(key);
  if (!fn) {
    fn = Module.cwrap(name, 'number', types);
    wrapped.set(key, fn);
  }
  const call = args.map((a) => {
    if (typeof a === 'number') return a;
    return a === null || a === undefined ? '' : String(a);
  });
  const pointer = fn(...call);
  if (!pointer) throw new Error(`C function ${name} returned no result`);
  const text = Module.UTF8ToString(pointer);
  Module._free(pointer);
  return text;
}

/**
 * Load the WebAssembly module, mount the IndexedDB filesystem, pull any
 * saved data in, and tell C what today's local date is.
 */
export async function init() {
  Module = await createLibraryModule();

  /* Mount /data on the IndexedDB filesystem, then pull saved data in. */
  invoke('api_mount_storage', [DATA_DIR]);
  await syncfs(true);

  /* If the site is served with the shared backend, its copy wins. */
  await loadSharedState();

  invoke('api_set_today', [localDateISO()]);
  let info = await call('api_init');
  if (!info.ok) throw new Error(info.message);

  /* First run only: let C create its demo records through the normal
     business functions, then flush them to IndexedDB. */
  const seed = await call('api_seed_demo');
  if (!seed.ok) throw new Error(seed.message);
  if (seed.data && seed.data.seeded) {
    await persist();
    info = await call('api_init');
    if (!info.ok) throw new Error(info.message);
  }

  /* The shared store was empty, so what this browser has (fresh demo data
     or an earlier local copy) becomes the shared library. */
  if (sharedMode && sharedVersion === 0) await persist();
  return info.data;
}

/**
 * Save a change: flush the C filesystem to IndexedDB, then publish the
 * .dat files to the shared backend when one is in use.
 */
export async function persist() {
  await syncfs(false);
  if (!sharedMode || !Module) return;

  const files = {};
  for (const name of DATA_FILES) {
    try {
      files[name] = bytesToBase64(Module.FS.readFile(`${DATA_DIR}/${name}`));
    } catch (err) {
      /* The C program has not created this file yet. */
    }
  }

  let res;
  try {
    res = await fetch(STATE_URL, {
      method: 'PUT',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ version: sharedVersion, files })
    });
  } catch (err) {
    /* Offline: the local copy is already saved, the next change retries. */
    return;
  }

  if (res.status === 409) {
    const latest = await res.json().catch(() => null);
    if (latest && latest.files) {
      sharedVersion = Number(latest.version) || sharedVersion;
      await applyServerFiles(latest.files).catch(() => {});
    }
    document.dispatchEvent(new CustomEvent('lms:shared-conflict'));
    return;
  }

  if (res.ok) {
    const saved = await res.json().catch(() => null);
    if (saved && Number(saved.version)) sharedVersion = Number(saved.version);
  }
}

/** Call a C function whose result is a JSON envelope. */
export async function call(name, args = []) {
  const text = invoke(name, args);
  let parsed;
  try {
    parsed = JSON.parse(text);
  } catch (err) {
    return { ok: true, message: '', data: null, raw: text };
  }
  if (parsed && typeof parsed === 'object' && Object.prototype.hasOwnProperty.call(parsed, 'ok')) {
    return parsed;
  }
  return { ok: true, message: '', data: parsed, raw: text };
}

/** Call a C function whose result is plain text (CSV, backup). */
export function callText(name, args = []) {
  return invoke(name, args);
}

/* ------------------------------------------------------------------ */
/*  Typed convenience wrappers                                        */
/* ------------------------------------------------------------------ */
export const api = {
  dashboard: () => call('api_dashboard'),
  dbInfo: () => call('api_db_info'),

  students: (query = '') => call('api_student_list', [query]),
  student: (id) => call('api_student_get', [id]),
  addStudent: (s) =>
    call('api_student_add', [s.id, s.name, s.dept, s.year, s.email, s.phone, s.created]),

  facultyList: (query = '') => call('api_faculty_list', [query]),
  faculty: (id) => call('api_faculty_get', [id]),
  addFaculty: (f) =>
    call('api_faculty_add', [f.id, f.name, f.dept, f.email, f.phone, f.created]),

  books: (query = '', filter = 'all') => call('api_book_list', [query, filter]),
  book: (id) => call('api_book_get', [id]),
  addBook: (b) =>
    call('api_book_add', [b.id, b.isbn, b.title, b.author, b.category, b.total, b.added]),
  updateBook: (b) =>
    call('api_book_update', [b.id, b.isbn, b.title, b.author, b.category, b.total]),

  issueStudent: (studentId, bookId, date) =>
    call('api_issue_student', [studentId, bookId, date]),
  issueFaculty: (facultyId, bookId, date) =>
    call('api_issue_faculty', [facultyId, bookId, date]),
  activeLoans: (personType, personId) => call('api_issue_active', [personType, personId]),
  findIssue: (txn) => call('api_issue_find', [txn]),
  returnBook: (txn, date) => call('api_return_book', [txn, date]),

  transactions: (f = {}) =>
    call('api_transactions', [
      f.personType || 'all',
      f.status || 'all',
      f.query || '',
      f.from || '',
      f.to || ''
    ]),
  transactionsCsv: (f = {}) =>
    callText('api_transactions_csv', [
      f.personType || 'all',
      f.status || 'all',
      f.query || '',
      f.from || '',
      f.to || ''
    ]),

  report: (type) => call('api_report', [type]),
  reportCsv: (type) => callText('api_report_csv', [type]),

  backupExport: () => callText('api_backup_export'),
  backupValidate: (text) => call('api_backup_validate', [text]),
  backupImport: (text) => call('api_backup_import', [text, 'replace']),

  saveSettings: (s, date) =>
    call('api_settings_save', [
      s.libraryName,
      Number(s.studentLoanDays),
      Number(s.studentFinePerDay),
      Number(s.facultyLoanDays),
      Number(s.facultyFinePerDay),
      Number(s.maxStudentBooks),
      Number(s.maxFacultyBooks),
      date
    ])
};
