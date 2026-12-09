# Library Management System

A complete library administration system for a B.Tech **C Programming** project. Every business rule — registration, validation, allocation, returns, fines, search, reports, backup — is implemented in **C**, compiled to **WebAssembly** with Emscripten, and run inside the browser. The web interface is only a renderer: it sends input to C, displays the JSON that C returns, and never re-implements a rule.

Records live in real `.dat` files opened with `fopen` / `fread` / `fwrite` / `fseek` / `fclose` / `remove`. In the browser those files sit on Emscripten's **IDBFS** filesystem, which is backed by IndexedDB, so they survive page reloads and browser restarts.

**Live demo: <https://library-management-system-nkd9n5.freebuff.site>** — nothing to install.

**Code: <https://github.com/brainrotmilindexe/library-management-system>**

The site seeds its demo records on first visit and every visitor shares the same library.

![Dashboard](files/dashboard-final.png)

---

## 1. Run it

To try it without installing anything, open the live demo above. The published site keeps one shared set of records for all visitors.

To run it yourself locally, you only need Python 3 to serve the prebuilt site.

```bash
make serve            # or: python3 -m http.server 3000 --bind 0.0.0.0
```

Then open <http://localhost:3000>.

> The site must be served over HTTP. Opening `index.html` from the filesystem will not work, because browsers block ES modules and `.wasm` loading on `file://` URLs.

To rebuild the WebAssembly core you also need the Emscripten SDK:

```bash
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk && ./emsdk install latest && ./emsdk activate latest
source ./emsdk_env.sh
cd .. && ./build-wasm.sh        # writes public/library.js + public/library.wasm
```

Native C tests need only `gcc` and `make`:

```bash
make test
```

---

## 2. Architecture

```
┌──────────────────────────────────────────────────────────────┐
│  Browser                                                     │
│                                                              │
│  index.html + public/app.js      UI: pages, forms, tables     │
│         │                                                    │
│         ▼                                                    │
│  public/api.js                   cwrap() bridge, no logic    │
│         │  api_issue_student(...)  →  malloc'd JSON string    │
│         ▼                                                    │
│  public/library.wasm             C core (all business rules) │
│         │                                                    │
│         ▼                                                    │
│  Emscripten filesystem  /data/*.dat                          │
│         │  FS.syncfs()                                       │
│         ▼                                                    │
│  IndexedDB  ── survives reloads and browser restarts ──      │
└──────────────────────────────────────────────────────────────┘
```

Boot sequence (`public/api.js`):

1. `createLibraryModule()` loads `library.wasm`.
2. `api_mount_storage("/data")` mounts IDBFS on `/data` (a small JS library, `web/idbfs_glue.js`, makes the Emscripten `IDBFS` object callable from C).
3. `FS.syncfs(true, …)` pulls previously saved files out of IndexedDB.
4. `api_set_today("YYYY-MM-DD")` gives C the browser's **local** date, so due dates never depend on UTC.
5. `api_init()` creates any missing `.dat` files and returns library information.

Every mutation ends with `persist()` → `FS.syncfs(false, …)`, so success is only reported to the user after the data has actually been flushed to IndexedDB. If writing fails, the C function returns an error and the UI shows it.

### One shared library on the published site

`python3 -m http.server` is a plain static server, so there each browser keeps its own records. The published site adds a small backend (`deploy-worker.js`) that keeps **one** copy of the `.dat` files in a D1 database, so every visitor sees the same library:

1. On boot the page asks `GET /api/state` for the shared `.dat` files and writes them into the C filesystem before `api_init()` runs. If that endpoint is missing (a local static server), the page silently falls back to its own IndexedDB copy.
2. After every mutation `persist()` sends the files to `PUT /api/state`.
3. Each write carries the version it started from. The `UPDATE` only applies when the stored version still matches, so a browser working from stale data cannot overwrite someone else's change; it receives `409` with the current files, shows a notice and reloads the shared copy.

The C core still decides every rule and writes the files; the Worker only stores and hands back what C produced.

### Why the logic is not duplicated in JavaScript

`public/api.js` contains no validation, no date arithmetic, no fine maths and no inventory bookkeeping. It only:

```js
const pointer = cwrap(name, 'number', types)(...args);
const text = Module.UTF8ToString(pointer);   // JSON produced by C
Module._free(pointer);                       // C allocated it with malloc
return JSON.parse(text);
```

All decisions (`ok: true/false`, the error message, the computed due date, the fine, the inventory counts) come from the C return value.

---

## 3. Project layout

```
library-management-system/
├── index.html                 App shell: sidebar, top bar, page container
├── Makefile                   wasm / test / serve / seed targets
├── build-wasm.sh              Emscripten build (IDBFS + exports)
├── README.md
├── include/                   Public C headers
│   ├── library.h              Constants, status codes, Settings, file API
│   ├── student.h  faculty.h  books.h  issue.h
│   ├── date_utils.h  json.h  serialize.h  search.h  report.h  backup.h
├── src/                       C implementation
│   ├── main.c                 Exported api_* functions (C ↔ JS surface)
│   ├── file_operations.c      Header/record I/O, fseek updates, init
│   ├── student.c  faculty.c  books.c
│   ├── issue.c                Allocation rules, transaction IDs
│   ├── returns.c              Return, overdue days, fines
│   ├── date_utils.c           Date parsing, validation, day arithmetic
│   ├── validation.c           ID / email / phone / field validation
│   ├── search.c               Case-insensitive substring search
│   ├── report.c               Dashboard, 8 reports, transactions, CSV
│   ├── backup.c               Export, validate, import, safety copy
│   ├── demo.c                 First-run demo records via the normal C API
│   ├── serialize.c            struct → JSON serialisers
│   └── json.c                 Small JSON writer (StrBuf)
├── public/
│   ├── library.js             Generated by Emscripten
│   ├── library.wasm           Generated by Emscripten
│   ├── api.js                 Thin bridge to the C API
│   ├── app.js                 SPA: routing, 10 pages, dialogs, search
│   └── styles.css             Design system
├── web/idbfs_glue.js          IDBFS mount helper exposed to C
├── data/*.dat                 Empty seed files for native runs
├── tests/
│   ├── test_native.c          78 assertions against the real C API
│   ├── test_cases.md          Test matrix with expected vs actual results
│   ├── results.txt            Saved console transcript
│   └── seed_data.c            Creates empty data files
└── files/                     Screenshots from the acceptance pass
```

---

## 4. The C modules

| Module | Responsibility | Notable C used |
|--------|----------------|----------------|
| `main.c` | Exposes `api_*` functions to JavaScript; converts C results into `malloc`'d JSON | Pointers, `malloc`/`free`, string handling |
| `file_operations.c` | File headers (magic + version), append, read-all, in-place update, record counts, file sizes | `fopen`, `fread`, `fwrite`, `fseek`, `fclose`, `remove` |
| `student.c` / `faculty.c` | Unique-ID registration, lookup, listing | Structures, arrays, `strcmp`, loops |
| `books.c` | Inventory; the only function that changes availability | Bounds checks, inventory guard |
| `issue.c` | Student/faculty allocation, 21/60-day due dates, `TXN-00001` IDs, duplicate-loan and limit checks | Pointer to record buffer, `snprintf`, loops |
| `returns.c` | Return transition, overdue-day count, fine, inventory restore, double-return rejection | Date subtraction, conditionals, rollback on failed write |
| `date_utils.c` | Strict `YYYY-MM-DD` parsing/validation, leap years, day serial arithmetic | Integer maths, `sprintf`, validation loops |
| `validation.c` | ID, email, phone and required-field validation | Character loops, `ctype.h`, pointers |
| `search.c` | Case-insensitive search across IDs, names, titles, authors, ISBN | Pointer walking, `tolower`, `strstr` |
| `report.c` | Dashboard statistics, 8 reports, transaction filters, CSV output | Structs, arrays of structs, record scans, CSV escaping |
| `backup.c` | Plain-text export, full validation, pre-import snapshot, atomic replace | `fprintf`/`fgets`, `rename`, `remove` |
| `json.c` / `serialize.c` | Growable string buffer and JSON escaping; struct → JSON | `realloc`, pointers, `switch` for escapes |

---

## 5. Data files

Each file starts with a header record:

```c
typedef struct {
    char magic[12];   /* "LMS-STU-1", "LMS-BOK-1", ... */
    int  version;
    int  reserved;
} FileHeader;
```

followed by fixed-size records:

```c
typedef struct {
    char id[16];
    char name[64];
    char dept[48];
    char year[16];
    char email[80];
    char phone[20];
    char created[12];      /* YYYY-MM-DD */
} Student;
```

| File | Record | Contents |
|------|--------|----------|
| `students.dat` | `Student` | Registered readers |
| `faculty.dat` | `Faculty` | Teaching staff |
| `books.dat` | `Book` | Titles, total copies, available copies |
| `issues.dat` | `Issue` | Allocations: transaction, person, book, issue/due/return dates, fine, status |
| `transactions.dat` | `TxnLog` | Append-only audit trail of issue/return events |
| `settings.dat` | `Settings` | Loan periods, fines, borrowing limits, library name |

Because records are fixed size, an update is a single seek and write — no rewriting the file:

```c
long offset = (long)sizeof(FileHeader) + (long)index * (long)recSize;
fseek(f, offset, SEEK_SET);
fwrite(rec, recSize, 1, f);
```

A wrong magic string or truncated record means the file is corrupt; the C code reports it instead of guessing. Missing files are created on first run.

**Demo data.** On a completely empty installation the C core creates a small sample library so the dashboard and reports have something to show during a review: 8 students, 4 faculty members, 12 books and 5 loans (3 still active, including one overdue, plus 2 completed returns, one of them late with a fine). This happens inside `api_seed_demo()` (`src/demo.c`) and every record is written by `student_add`, `faculty_add`, `book_add`, `issue_create` and `return_book`, so the usual validation, inventory and fine rules apply. Loan dates are relative to today, which keeps the overdue example meaningful. If any student, faculty, book or allocation record already exists, seeding is skipped, so real data and restored backups are never mixed with demo records.

---

## 6. Business rules (all enforced in C)

**Student loans**

* Borrowing period **21 calendar days** (`Settings.studentLoanDays`).
* Fine **₹3 per overdue calendar day** (`Settings.studentFinePerDay`), `₹0` when returned on or before the due date.
* Maximum **3** simultaneous loans (`Settings.maxStudentBooks`).

**Faculty loans** (separately configurable, since the assignment does not specify them)

* Borrowing period **60 days**, fine **₹0 per day**, maximum **6** loans. All editable in **Settings**.

**Allocation**

* Student/faculty must exist; book must exist and have at least one copy on the shelf.
* The same person cannot hold two active copies of the same title.
* Transaction IDs are generated as `TXN-00001`, `TXN-00002`, … by scanning the highest existing number, so they are unique and stable.
* Availability is changed only through `book_adjust_available()`, which refuses to go below zero.

**Return**

* `fine = max(0, returnDate − dueDate) × finePerDay`.
* One transaction can be returned exactly once; a second attempt is rejected and the copy count is not touched.
* If the return record cannot be saved, the copy is put back on the shelf (rollback), so inventory never drifts from the transaction log.

**Validation** — required fields, ID format and length, unique IDs, email shape, phone digits, real calendar dates (including leap years), positive copy counts, available ≤ total.

---

## 7. C API exposed to JavaScript

| Function | Purpose |
|----------|---------|
| `api_init`, `api_db_info` | Create/verify files, report file sizes and counts |
| `api_mount_storage`, `api_set_today` | Mount IDBFS, set the local date |
| `api_student_add`, `_list`, `_get` | Student registration and lookup |
| `api_faculty_add`, `_list`, `_get` | Faculty registration and lookup |
| `api_book_add`, `_update`, `_list`, `_get` | Inventory management |
| `api_issue_student`, `api_issue_faculty`, `api_issue_active`, `api_issue_find` | Allocation |
| `api_return_book` | Return with overdue days, fine, receipt |
| `api_transactions`, `api_transactions_csv` | Filtered history and CSV |
| `api_dashboard` | All dashboard figures and recent activity |
| `api_report`, `api_report_csv` | Eight reports, printable and CSV |
| `api_settings_get`, `api_settings_save` | Policy management |
| `api_backup_export`, `api_backup_validate`, `api_backup_import` | Backup and restore |

Every function returns a `char *` allocated by C:

```json
{ "ok": true, "message": "Book issued", "data": { "txn": "TXN-00001", "dueDate": "2026-11-22", "copiesAvailable": 2 } }
```

The caller (`public/api.js`) copies the text out and frees it, so ownership stays in C.

---

## 8. Backup and restore

A backup is a single human-readable file:

```
LMS-BACKUP|1
SETTINGS|Library Management System|21|3|60|0|3|6|2026-12-07
STUDENTS|1
STU|S2024001|Aarav Sharma|Computer Science|2nd Year|aarav@university.edu|9876543210|2026-12-07
FACULTY|1
...
BOOKS|1
BOK|B001|978-0-13-110362-7|The C Programming Language|Brian W. Kernighan|Computer Science|3|3|2026-12-07
ISSUES|1
...
END
```

Restore is deliberately careful:

1. The whole file is parsed into memory and validated: header, section counts, every field, unique IDs, valid dates, and cross-references (an issue must point at a real person and a real book).
2. Inventory is cross-checked: available copies must equal owned copies minus active loans. A mismatch rejects the file.
3. A snapshot of the current data is written to `/data/pre-import-backup.lms`.
4. Records are written to temporary files and only then renamed over the originals.
5. Nothing is replaced until the user confirms in the UI, and a rejected file leaves existing data untouched.

The UI says where the records live: **one shared library** on the published site (stored in a D1 database behind `/api/state`), or this browser's IndexedDB when you serve the files with a plain static server.

---

## 9. The interface

Ten pages, all connected to the C core:

1. **Dashboard** — live statistics, recent students, recent books, circulation activity, monthly chart, inventory distribution, quick actions.
2. **Students** — registration form, directory, search, detail dialog.
3. **Faculty** — registration, directory, search.
4. **Book inventory** — add/edit, search by title/author/ISBN/ID, available/unavailable filters, pagination.
5. **Issue books** — student and faculty tabs, registered-person check, book picker, C-calculated due date, confirmation.
6. **Return books** — lookup by transaction or person, active loan details, return date, fine receipt.
7. **Transactions** — person/status/date filters, search, CSV export.
8. **Reports** — eight reports with print and CSV.
9. **Data backup** — export, validated restore, live file listing.
10. **Settings** — library name, loan periods, fines, borrowing limits (saved to `settings.dat`), plus an Appearance picker with five colour themes.

**Colour themes.** Settings → Appearance offers Classic Navy (default), Oxford Emerald, Library Burgundy, Royal Violet and Graphite Cyan. A theme recolours the sidebar chrome, buttons, links, charts and accent surfaces through CSS custom properties; neutral page surfaces and the green/amber/red status colours stay readable in every palette. The choice is a presentation preference stored in this browser's `localStorage` (not in the C records), applied before first paint and remembered across reloads.

**Light and dark.** The same Appearance card, and the colour picker in the top bar, switch between light and dark surfaces. Every palette has a dark counterpart: page and card surfaces darken, text and lines flip, and the accent family brightens so buttons, links and status chips stay readable. The first visit follows the operating system's dark-mode preference; the choice is then stored in this browser. Both modes were checked for text contrast on all ten pages in all five palettes.

![Dark mode](files/dark-mode.png)

Top bar: global search (students and books), notification panel for overdue loans, current date, and the appearance picker (light/dark plus the five palettes). The layout is responsive: permanent sidebar on desktop, off-canvas drawer on tablet/mobile, cards reflow from four to two to one column.

![Student registration](files/students-final.png)

*Students — the form is validated in C before anything is written to `students.dat`; the directory searches ID, name and department.*

![Transaction history](files/transactions-final.png)

*Transactions — every allocation and return, with due dates, statuses and fines computed by the C core.*

---

## 10. Where each C concept is used

| Concept | Where | Example |
|---------|-------|---------|
| **Structures** | Every record | `typedef struct { char id[16]; ... } Student;` |
| **Functions** | One job per function, declared in headers | `int book_adjust_available(const char *id, int delta);` |
| **Pointers** | Passing records in/out, JSON buffers, string walking | `json_student(StrBuf *b, const Student *s)` |
| **Arrays and strings** | Record arrays, fixed char fields, `strncpy`, `snprintf` | `Student *list = malloc(sizeof(Student) * MAX_RECORDS);` |
| **Conditionals** | All guards and rules | `if (book.available <= 0) return LIB_ERR_UNAVAILABLE;` |
| **Loops** | Scanning records for IDs, totals, reports | `for (i = 0; i < n; ++i) if (strcmp(list[i].id, id) == 0) …` |
| **Switch-case** | Error-code to message mapping; JSON string escaping | `switch (code) { case LIB_ERR_DUPLICATE: … }` in `file_operations.c`, `switch (*p)` in `json.c` |
| **File handling** | All persistence | `fopen`, `fread`, `fwrite`, `fseek`, `fclose`, `remove`, `rename` |
| **Searching** | Case-insensitive search across fields | `strstr(lower(haystack), lower(needle))` helpers in `search.c` |
| **Date calculations** | Due dates, overdue days, leap years | day-serial arithmetic in `date_utils.c`, `returns.c` |

Fine calculation, quoted from `returns.c`:

```c
/* fine = max(0, returnDate - dueDate) * finePerDay */
late = date_diff_days(returned, due);
if (late < 0) {
    late = 0;
}
finePerDay = strcmp(rec.personType, "faculty") == 0
           ? settings.facultyFinePerDay
           : settings.studentFinePerDay;
fineValue = late * finePerDay;   /* students: 3; faculty default: 0 */
```

---

## 11. Testing

```bash
make test
```

`tests/test_native.c` links the real C modules against a throw-away `test-data/` directory and calls the same `api_*` functions the browser uses. `make test-audit` runs a second suite (`tests/test_audit.c`) for the boundary cases added during the audit: duplicate ISBN on edit, future and pre-issue return dates, reducing copies below the number on loan, unknown report names and a corrupted data file. The last runs:

```
78 checks, 0 failures
ALL TESTS PASSED

25 checks, 0 failures
ALL AUDIT TESTS PASSED
```

It covers all fifteen required cases plus date edge cases (month boundaries and the 2024 leap year), duplicate IDs, invalid input, unavailable books, unregistered borrowers, borrowing limits, double returns, inventory consistency, persistence after re-initialisation and backup validation/restore.

The browser build was then exercised end to end in Chromium: records entered through the forms, a backdated loan issued (`2026-11-01 → due 2026-11-22`), returned late (`2026-11-27`, **₹15** for 5 days), data still present after a full reload, faculty loan and return, transaction filters, CSV export, reports, settings round-trip, backup export/restore, rejection of an invalid backup, global search, and a 390 px mobile layout with no horizontal overflow.

Full matrix and observed values: [`tests/test_cases.md`](tests/test_cases.md). Raw output: [`tests/results.txt`](tests/results.txt).

![Mobile](files/mobile-dashboard.png)

---

## 12. Limitations (stated honestly)

* **Sharing depends on how it is served.** The published site shares one library through `POST`/`GET /api/state`; a plain static server (`make serve`) keeps records in that browser profile only, and clearing site data deletes them. The backup file remains the way to move or preserve data.
* **Writes to the shared library are not authenticated.** `/api/state` accepts a write only from this site's own pages (same-origin check, JSON body, 5 MB limit), but anyone who can reach the site can change the library. It is an administration console for one trusted operator.
* **The shared library is readable by anyone with the address.** It contains the demo students and staff, not real people.
* **Simultaneous edits are last-writer-safe, not merged.** If two operators change the library at the same moment, the later browser is asked to reload the shared copy, so its unsaved change is dropped rather than corrupting the records.
* **No authentication.** It is an administration console for one trusted operator, as the assignment describes.
* **Printing** uses the browser's print dialog on a print-optimised report view.
* **Faculty policy** is a design decision (60 days, no fine by default) because the assignment leaves it open; it is fully configurable in Settings.
