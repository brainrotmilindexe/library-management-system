# Test cases and results

**Project:** Library Management System (C core compiled to WebAssembly)
**Test date:** 7 December 2026
**C core version:** 1.0.0

Two layers are tested:

1. **Automated C suite** — `tests/test_native.c`, compiled natively with `gcc -std=c11 -Wall -Wextra` and pointed at a throw-away `test-data/` directory. It calls the same exported `api_*` functions that the browser calls, so the business rules under test are exactly the ones shipped in `library.wasm`.
2. **Browser acceptance pass** — the real site, served over HTTP, driven in Chromium (Playwright) against the WebAssembly build with IndexedDB persistence enabled.

## How to reproduce

```bash
make test          # builds and runs the C suite (78 checks)
make test-audit    # audit regression cases (25 checks)
./build-wasm.sh    # rebuilds public/library.js + public/library.wasm (needs emcc)
make serve         # http://localhost:3000
```

The full console transcript of the last run is saved in [`results.txt`](results.txt).

```
78 checks, 0 failures
ALL TESTS PASSED
```

---

## 1. The fifteen required test cases

| # | Test case | Input used | Expected result | Actual result | Verdict |
|---|-----------|-----------|-----------------|---------------|---------|
| 1 | Register a student | `S2024001`, Aarav Sharma, Computer Science, 2nd Year, valid email/phone | Record accepted, written to `students.dat` | `ok:true`, record reloads from disk | Pass |
| 1b | Duplicate student ID | `S2024001` again | Rejected, no second record | `Student ID 'S2024001' already exists` | Pass |
| 1c | Invalid email | `not-an-email` | Rejected before writing | Validation error returned | Pass |
| 1d | Invalid phone | `12ab` | Rejected before writing | Validation error returned | Pass |
| 2 | Register a faculty member | `F1001`, Dr. Meera Iyer | Record accepted, stored in `faculty.dat` | `ok:true`, reloads from disk | Pass |
| 2b | Duplicate faculty ID | `F1001` again | Rejected | Duplicate error returned | Pass |
| 3 | Add a new book | `B001`, *The C Programming Language*, 3 copies | Title stored, total = available = 3 | `ok:true`, 3/3 on shelf | Pass |
| 3b | Duplicate book ID | `B001` again | Rejected | Duplicate error returned | Pass |
| 4 | Issue an available book to a student | `S2024001` + `B001`, issue date **2026-01-10** | Transaction created, due date **2026-01-31** (21 days), available 3 → 2 | Due date `2026-01-31`, `copiesAvailable:2` | Pass |
| 4b | Duplicate active allocation | Same student + same book while still out | Rejected | `already has an active loan` | Pass |
| 5 | Issue an unavailable book | Single-copy `B002` already on loan to faculty | Rejected, inventory unchanged | `no available copies` | Pass |
| 6 | Issue to an unregistered student | `S9999` | Rejected | `Student not registered` (also verified in the browser form) | Pass |
| 6b | Issue a nonexistent book | `B999` | Rejected | Error returned, nothing written | Pass |
| 7 | Issue a book to faculty | `F1001` + `B002`, issue **2026-01-05** | Due date **2026-03-06** (60-day faculty policy) | Due date `2026-03-06` | Pass |
| 8 | Return a student book on time | TXN-00001 returned **2026-01-31** (due date) | Overdue 0, fine ₹0, copy restored | `overdueDays:0`, `fine:0`, available back to 3 | Pass |
| 9 | Return one day late | Issued **2026-02-01**, due **2026-02-22**, returned **2026-02-23** | Overdue 1, fine **₹3** | `overdueDays:1`, `fine:3` | Pass |
| 10 | Return five days late | Issued **2026-03-01**, due **2026-03-22**, returned **2026-03-27** | Overdue 5, fine **₹15** | `overdueDays:5`, `fine:15` | Pass |
| 11 | Return a faculty book | Faculty loan due **2026-03-06**, returned **2026-04-01** | Marked returned, copy restored, fine ₹0 under default faculty policy | `overdueDays:26`, `fine:0` | Pass |
| 12 | Return the same transaction twice | TXN-00001 returned a second time | Rejected, inventory not inflated | `already returned`, copies stayed 3 | Pass |
| 13 | Inventory after returns | All loans returned | Available copies equal owned copies; report lists every title | `available:2` for `B003`, inventory report `rowCount:6` | Pass |
| 14 | Reload and verify persistence | Re-initialise the store from disk (native) / real `page.reload()` (browser) | All records still present | Native: all records reload. Browser: dashboard still `1 / 1 / 1 / 3 / 3 / 0 / 0 / ₹15` and the student list still shows Aarav Sharma | Pass |
| 15 | Export and restore a backup | Export, validate, restore; plus invalid and corrupted files | Valid backup restores; invalid files rejected; existing data untouched on refusal | Restore reported 1 student, 1 faculty, 1 book, 2 allocations, 4 audit entries. Bad header rejected with *"existing records were not touched"*. Unknown student in backup and corrupted header both refused | Pass |

---

## 2. Date-calculation edge cases

| Test | Scenario | Expected | Actual | Verdict |
|------|----------|----------|--------|---------|
| T04b | Issue 2026-01-10 + 21 days | 2026-01-31 | 2026-01-31 | Pass |
| T09 | Issue 2026-02-01 + 21 days crosses a month boundary | 2026-02-22 | 2026-02-22 | Pass |
| T10 | Issue 2026-03-01 + 21 days | 2026-03-22 | 2026-03-22 | Pass |
| T16b | Leap year: 2024-02-20 + 21 days (29 February in range) | 2024-03-12 | 2024-03-12 | Pass |
| T16c | Return before a leap-year due date | Fine ₹0 | Fine 0 | Pass |
| T16d | Month boundary: 2023-01-25 + 21 days | 2023-02-15 | 2023-02-15 | Pass |
| T16e | One day late across 2023-02 → 2023-03 | Fine ₹3 | Fine 3 | Pass |
| T11b | Faculty overdue count from 2026-03-06 to 2026-04-01 | 26 days | 26 | Pass |

Dates are handled as strict `YYYY-MM-DD` strings converted to a day serial (Gregorian, with leap-year rule), so month lengths, year changes and leap days need no special-casing at call sites.

---

## 3. Validation, limits and error handling

| Area | Check | Result |
|------|-------|--------|
| Files | Data directory and all six `.dat` files created with magic/version headers | Pass |
| Files | Missing/corrupt header detected and reported (never silently overwritten) | Pass |
| Borrowing limit | Fourth simultaneous student loan refused (limit 3) | Pass |
| Settings | Valid policy saved to `settings.dat`; invalid values rejected | Pass |
| Dashboard | Figures derived from records (students, titles, inventory and loans agree) | Pass |
| Search | Books by author, available-only filter, faculty by name | Pass |
| Reports | CSV export contains a header row; eight report types run against live data | Pass |
| Backup | Restore without confirmation refused; rejected restore leaves data intact | Pass |

---

## 4. Browser acceptance pass (WebAssembly + IndexedDB)

The site was served with `python3 -m http.server 3000` and driven in Chromium. Data was entered through the real forms; every figure below was read back from the rendered page after a genuine `page.reload()`.

| Step | What was done | Observed |
|------|---------------|----------|
| Register student | Form → C validation → `students.dat` | Student card and directory row appear; duplicate ID shows *"Student ID 'S2024001' already exists"* |
| Register faculty | Form | Faculty record created and listed |
| Add book | 3 copies of *The C Programming Language* | Inventory shows 3 total / 3 available |
| Issue (backdated) | `S2024001`, issue date 2026-11-01 | Confirmation shows due date **2026-11-22** (21 days, computed by C) |
| Return (late) | Return date 2026-11-27 | Receipt: **Fine payable ₹15 · 5 days overdue**; shelf count back to 3 |
| Reload | Full document reload | Dashboard stats still `1, 1, 1, 3, 3, 0, 0, ₹15`; recent student still listed — IDBFS persisted the `.dat` files |
| Faculty loan | `F1001`, issue 2026-09-01 | Due **2026-10-31** (60 days); returned 2026-11-10 → fine shown as `—` (₹0, no faculty fine by default) |
| Transactions | Filter "returned", filter "faculty" | 2 transactions, both returned; faculty row shows ₹0 and the 60-day due date |
| CSV export | Transactions and reports | CSV text begins `Transaction ID,Person Type,Person ID,…` with data rows, generated by the C CSV function |
| Reports | Overdue student books | Report renders with summary chips (0 overdue loans at that moment) |
| Settings | Student fine 3 → 5, save, reload, restore to 3 | Saved value persisted across the reload; dashboard policy shows `₹3 / overdue day` after restoring |
| Backup | Export `.lms` (716 bytes), validate, restore | Validation modal listed exact counts; restore reported *"Backup restored"* with 1 student, 1 faculty, 1 book, 2 allocations, 4 audit entries |
| Invalid backup | Text file renamed `.lms` | *"Backup rejected — This is not a library backup file (bad header) — Your existing records were not touched."* |
| Global search | Typed `Aarav` | One student hit with ID and department |
| Notifications | Opened the bell panel | *"Overdue student books — 0 loans — No overdue student loans."* |
| Responsive | 1440×950 and 390×844 | Sidebar fixed on desktop, off-canvas drawer on mobile; no horizontal overflow at 390 px; stats reflow 4 → 2 columns |

Console: no errors during the pass. Network: `library.wasm` and `library.js` load 200 from the same origin.

---

## 5. Scope and known limits of this testing

* The native suite covers the C logic exhaustively (78 assertions). The browser pass covers one representative end-to-end path per module, not every permutation.
* Browser checks were run in headless Chromium only; Safari and Firefox were not exercised.
* Printable reports use the browser's own print dialog, which a headless run cannot finish; the printable view itself was rendered and inspected, but no PDF was produced.
* The browser's test records live in that browser profile's IndexedDB and are not part of this repository; `data/*.dat` here is only the empty seed used by native runs.
