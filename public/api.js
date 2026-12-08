/*
 * api.js  --  The only JavaScript that talks to the C program.
 *
 * Every function below calls an exported C function and returns what C
 * decided.  There is no business logic here: no validation, no fine
 * arithmetic, no inventory bookkeeping.  C owns all of that.
 *
 * The .dat files live in /data, mounted on Emscripten's IDBFS backend,
 * i.e. inside IndexedDB, so they survive reloads and browser restarts.
 */

import createLibraryModule from './library.js';

let Module = null;
const wrapped = new Map();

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
  invoke('api_mount_storage', ['/data']);
  await new Promise((resolve, reject) => {
    Module.FS.syncfs(true, (err) => (err ? reject(err) : resolve()));
  });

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
  return info.data;
}

/** Flush the C filesystem to IndexedDB after a change. */
export function persist() {
  return new Promise((resolve, reject) => {
    if (!Module) return resolve();
    Module.FS.syncfs(false, (err) => (err ? reject(err) : resolve()));
  });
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
