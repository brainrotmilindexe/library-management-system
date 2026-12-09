/*
 * main.c  --  The API surface exposed to JavaScript.
 *
 * Each api_* function performs one complete operation in C (validation,
 * file I/O, business rules) and returns a malloc'd JSON string which the
 * browser reads and frees.  JavaScript only renders these results: there
 * is no second implementation of a business rule anywhere in the UI.
 */

#include "library.h"
#include "json.h"
#include "serialize.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "issue.h"
#include "report.h"
#include "backup.h"
#include "demo.h"
#include "date_utils.h"
#include "search.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define LIB_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define LIB_EXPORT
#endif

static const char *safe(const char *s)
{
    return s ? s : "";
}

static char *fail(void)
{
    return json_fail(lib_last_error());
}

/* Records how long a string field may be; prevents silent truncation. */
#define COPY_FIELD(dst, src)                                                  \
    do {                                                                      \
        if (copy_field((dst), sizeof(dst), safe(src)) != LIB_OK) {            \
            return json_fail("A text field is longer than the database allows"); \
        }                                                                     \
    } while (0)

static char *students_array(const char *message, const Student *list, int n)
{
    StrBuf data;
    int i;
    char *out;

    sb_init(&data);
    sb_put(&data, "[");
    for (i = 0; i < n; ++i) {
        if (i > 0) {
            sb_put(&data, ",");
        }
        json_student(&data, &list[i]);
    }
    sb_put(&data, "]");
    out = json_ok(message, data.data);
    sb_free(&data);
    return out;
}

static char *faculty_array(const char *message, const Faculty *list, int n)
{
    StrBuf data;
    int i;
    char *out;

    sb_init(&data);
    sb_put(&data, "[");
    for (i = 0; i < n; ++i) {
        if (i > 0) {
            sb_put(&data, ",");
        }
        json_faculty(&data, &list[i]);
    }
    sb_put(&data, "]");
    out = json_ok(message, data.data);
    sb_free(&data);
    return out;
}

static char *books_array(const char *message, const Book *list, int n)
{
    StrBuf data;
    int i;
    char *out;

    sb_init(&data);
    sb_put(&data, "[");
    for (i = 0; i < n; ++i) {
        if (i > 0) {
            sb_put(&data, ",");
        }
        json_book(&data, &list[i]);
    }
    sb_put(&data, "]");
    out = json_ok(message, data.data);
    sb_free(&data);
    return out;
}

static char *views_array(const char *message, const IssueView *list, int n)
{
    StrBuf data;
    int i;
    char *out;

    sb_init(&data);
    sb_put(&data, "[");
    for (i = 0; i < n; ++i) {
        if (i > 0) {
            sb_put(&data, ",");
        }
        json_issue_view(&data, &list[i]);
    }
    sb_put(&data, "]");
    out = json_ok(message, data.data);
    sb_free(&data);
    return out;
}

/* ------------------------------------------------------------------ */
/*  Startup / metadata                                                 */
/* ------------------------------------------------------------------ */
static void files_json(StrBuf *b, const Settings *settings)
{
    sb_printf(b, ",\"files\":[");
    sb_printf(b, "{\"name\":\"students.dat\",\"records\":%d,\"bytes\":%ld},",
              student_count(), file_size_bytes(PATH_STUDENTS));
    sb_printf(b, "{\"name\":\"faculty.dat\",\"records\":%d,\"bytes\":%ld},",
              faculty_count(), file_size_bytes(PATH_FACULTY));
    sb_printf(b, "{\"name\":\"books.dat\",\"records\":%d,\"bytes\":%ld},",
              book_count(), file_size_bytes(PATH_BOOKS));
    sb_printf(b, "{\"name\":\"issues.dat\",\"records\":%d,\"bytes\":%ld},",
              file_record_count(PATH_ISSUES, MAGIC_ISSUE, sizeof(Issue)),
              file_size_bytes(PATH_ISSUES));
    sb_printf(b, "{\"name\":\"transactions.dat\",\"records\":%d,\"bytes\":%ld}",
              file_record_count(PATH_TRANSACTIONS, MAGIC_TXN, sizeof(TxnLog)),
              file_size_bytes(PATH_TRANSACTIONS));
    sb_put(b, "]");
    (void)settings;
}

LIB_EXPORT const char *api_init(void)
{
    Settings settings;
    StrBuf b;
    int rc;

    lib_clear_error();
    rc = lib_init_files();
    if (rc != LIB_OK) {
        return fail();
    }
    rc = settings_load(&settings);
    if (rc != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    sb_put(&b, "{\"version\":");
    sb_json_string(&b, LIB_VERSION);
    sb_put(&b, ",\"settings\":");
    json_settings(&b, &settings);
    sb_put(&b, ",\"persistence\":\"indexeddb-idbfs\"");
    sb_put(&b, ",\"dataDirectory\":");
    sb_json_string(&b, LIB_DATA_DIR);
    files_json(&b, &settings);
    sb_put(&b, "}");
    return sb_release(&b);
}

/* Create the first-run demo records from C.  Does nothing when the
 * database already holds any records, so it is safe to call on every
 * start.  All records pass through the normal business functions. */
LIB_EXPORT const char *api_seed_demo(void)
{
    StrBuf data;
    char *out;
    int seeded = 0;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    rc = demo_seed_if_empty(&seeded);
    if (rc != LIB_OK) {
        return fail();
    }

    sb_init(&data);
    sb_put(&data, "{\"seeded\":");
    sb_put(&data, seeded ? "true" : "false");
    sb_printf(&data, ",\"students\":%d,\"faculty\":%d,\"books\":%d,"
                     "\"activeLoans\":%d}",
              student_count(), faculty_count(), book_count(),
              issue_count_active());
    out = json_ok(seeded ? "Demo data created"
                         : "Existing records kept; demo data not added",
                  data.data);
    sb_free(&data);
    return out;
}

LIB_EXPORT const char *api_db_info(void)
{
    Settings settings;
    StrBuf b;

    lib_clear_error();
    if (lib_init_files() != LIB_OK || settings_load(&settings) != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    sb_put(&b, "{\"libraryName\":");
    sb_json_string(&b, settings.libraryName);
    sb_put(&b, ",\"version\":");
    sb_json_string(&b, LIB_VERSION);
    sb_put(&b, ",\"persistence\":\"indexeddb-idbfs\"");
    sb_put(&b, ",\"activeIssues\":");
    sb_printf(&b, "%d", issue_count_active());
    files_json(&b, &settings);
    sb_put(&b, "}");
    return sb_release(&b);
}

LIB_EXPORT const char *api_set_today(const char *isoDate)
{
    date_set_today(safe(isoDate));
    return json_ok("Today updated", NULL);
}

#ifdef __EMSCRIPTEN__
/* Implemented by web/idbfs_glue.js: mounts the IndexedDB-backed
 * filesystem at the given directory before any file is opened. */
extern void lib_mount_idbfs(const char *path);

LIB_EXPORT const char *api_mount_storage(const char *path)
{
    lib_mount_idbfs(safe(path));
    return json_ok("Persistent storage mounted", NULL);
}
#else
LIB_EXPORT const char *api_mount_storage(const char *path)
{
    (void)path;
    return json_fail("IndexedDB storage is only used by the WebAssembly build");
}
#endif

/* ------------------------------------------------------------------ */
/*  Settings                                                           */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_settings_get(void)
{
    Settings settings;
    StrBuf b;

    lib_clear_error();
    if (lib_init_files() != LIB_OK || settings_load(&settings) != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    json_settings(&b, &settings);
    return sb_release(&b);
}

LIB_EXPORT const char *api_settings_save(const char *name, int studentLoanDays,
                                         int studentFinePerDay,
                                         int facultyLoanDays,
                                         int facultyFinePerDay,
                                         int maxStudentBooks,
                                         int maxFacultyBooks,
                                         const char *updated)
{
    Settings settings;
    Date d;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (!valid_text_field(name, 2, 63)) {
        return json_fail("Library name must be 2-63 characters");
    }
    if (contains_pipe(name)) {
        return json_fail("Library name cannot contain '|'");
    }
    if (!valid_int_range(studentLoanDays, 1, 365)) {
        return json_fail("Student loan period must be 1-365 days");
    }
    if (!valid_int_range(studentFinePerDay, 0, 500)) {
        return json_fail("Student fine must be between 0 and 500 per day");
    }
    if (!valid_int_range(facultyLoanDays, 1, 365)) {
        return json_fail("Faculty loan period must be 1-365 days");
    }
    if (!valid_int_range(facultyFinePerDay, 0, 500)) {
        return json_fail("Faculty fine must be between 0 and 500 per day");
    }
    if (!valid_int_range(maxStudentBooks, 1, 20)) {
        return json_fail("Student borrowing limit must be 1-20 books");
    }
    if (!valid_int_range(maxFacultyBooks, 1, 20)) {
        return json_fail("Faculty borrowing limit must be 1-20 books");
    }
    if (date_parse(updated, &d) != LIB_OK) {
        return json_fail("The policy date is invalid");
    }
    memset(&settings, 0, sizeof(settings));
    COPY_FIELD(settings.libraryName, name);
    settings.studentLoanDays = studentLoanDays;
    settings.studentFinePerDay = studentFinePerDay;
    settings.facultyLoanDays = facultyLoanDays;
    settings.facultyFinePerDay = facultyFinePerDay;
    settings.maxStudentBooks = maxStudentBooks;
    settings.maxFacultyBooks = maxFacultyBooks;
    COPY_FIELD(settings.updated, updated);

    if (settings_save(&settings) != LIB_OK) {
        return fail();
    }
    return json_ok("Library policy saved", NULL);
}

/* ------------------------------------------------------------------ */
/*  Students                                                           */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_student_add(const char *id, const char *name,
                                       const char *dept, const char *year,
                                       const char *email, const char *phone,
                                       const char *created)
{
    Student s;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    memset(&s, 0, sizeof(s));
    if (copy_field(s.id, sizeof(s.id), safe(id)) != LIB_OK ||
        copy_field(s.name, sizeof(s.name), safe(name)) != LIB_OK ||
        copy_field(s.dept, sizeof(s.dept), safe(dept)) != LIB_OK ||
        copy_field(s.year, sizeof(s.year), safe(year)) != LIB_OK ||
        copy_field(s.email, sizeof(s.email), safe(email)) != LIB_OK ||
        copy_field(s.phone, sizeof(s.phone), safe(phone)) != LIB_OK ||
        copy_field(s.created, sizeof(s.created), safe(created)) != LIB_OK) {
        return json_fail("One of the fields is too long");
    }
    rc = student_add(&s);
    if (rc != LIB_OK) {
        return fail();
    }
    return json_ok("Student registered", NULL);
}

LIB_EXPORT const char *api_student_list(const char *query)
{
    Student *list;
    char *out;
    int n;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    list = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    if (!list) {
        return json_fail("Out of memory");
    }
    n = student_search(safe(query), list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return fail();
    }
    out = students_array("Students loaded", list, n);
    free(list);
    return out;
}

LIB_EXPORT const char *api_student_get(const char *id)
{
    Student s;
    StrBuf b;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (student_find(safe(id), &s) != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    json_student(&b, &s);
    return sb_release(&b);
}

/* ------------------------------------------------------------------ */
/*  Faculty                                                            */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_faculty_add(const char *id, const char *name,
                                       const char *dept, const char *email,
                                       const char *phone, const char *created)
{
    Faculty f;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    memset(&f, 0, sizeof(f));
    if (copy_field(f.id, sizeof(f.id), safe(id)) != LIB_OK ||
        copy_field(f.name, sizeof(f.name), safe(name)) != LIB_OK ||
        copy_field(f.dept, sizeof(f.dept), safe(dept)) != LIB_OK ||
        copy_field(f.email, sizeof(f.email), safe(email)) != LIB_OK ||
        copy_field(f.phone, sizeof(f.phone), safe(phone)) != LIB_OK ||
        copy_field(f.created, sizeof(f.created), safe(created)) != LIB_OK) {
        return json_fail("One of the fields is too long");
    }
    rc = faculty_add(&f);
    if (rc != LIB_OK) {
        return fail();
    }
    return json_ok("Faculty member registered", NULL);
}

LIB_EXPORT const char *api_faculty_list(const char *query)
{
    Faculty *list;
    char *out;
    int n;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    list = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    if (!list) {
        return json_fail("Out of memory");
    }
    n = faculty_search(safe(query), list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return fail();
    }
    out = faculty_array("Faculty loaded", list, n);
    free(list);
    return out;
}

LIB_EXPORT const char *api_faculty_get(const char *id)
{
    Faculty f;
    StrBuf b;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (faculty_find(safe(id), &f) != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    json_faculty(&b, &f);
    return sb_release(&b);
}

/* ------------------------------------------------------------------ */
/*  Books                                                              */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_book_add(const char *id, const char *isbn,
                                    const char *title, const char *author,
                                    const char *category, int totalCopies,
                                    const char *added)
{
    Book b;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    memset(&b, 0, sizeof(b));
    if (copy_field(b.id, sizeof(b.id), safe(id)) != LIB_OK ||
        copy_field(b.isbn, sizeof(b.isbn), safe(isbn)) != LIB_OK ||
        copy_field(b.title, sizeof(b.title), safe(title)) != LIB_OK ||
        copy_field(b.author, sizeof(b.author), safe(author)) != LIB_OK ||
        copy_field(b.category, sizeof(b.category), safe(category)) != LIB_OK ||
        copy_field(b.added, sizeof(b.added), safe(added)) != LIB_OK) {
        return json_fail("One of the fields is too long");
    }
    b.total = totalCopies;
    b.available = totalCopies;
    rc = book_add(&b);
    if (rc != LIB_OK) {
        return fail();
    }
    return json_ok("Book added to inventory", NULL);
}

LIB_EXPORT const char *api_book_update(const char *id, const char *isbn,
                                       const char *title, const char *author,
                                       const char *category, int totalCopies)
{
    Book b;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    memset(&b, 0, sizeof(b));
    if (copy_field(b.id, sizeof(b.id), safe(id)) != LIB_OK ||
        copy_field(b.isbn, sizeof(b.isbn), safe(isbn)) != LIB_OK ||
        copy_field(b.title, sizeof(b.title), safe(title)) != LIB_OK ||
        copy_field(b.author, sizeof(b.author), safe(author)) != LIB_OK ||
        copy_field(b.category, sizeof(b.category), safe(category)) != LIB_OK) {
        return json_fail("One of the fields is too long");
    }
    b.total = totalCopies;
    b.available = 0;   /* recalculated from the issued copies in book_update */
    rc = book_update(&b);
    if (rc != LIB_OK) {
        return fail();
    }
    return json_ok("Book details updated", NULL);
}

LIB_EXPORT const char *api_book_list(const char *query, const char *filter)
{
    Book *list;
    char *out;
    int n;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    list = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    if (!list) {
        return json_fail("Out of memory");
    }
    n = book_search(safe(query), safe(filter), list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return fail();
    }
    out = books_array("Books loaded", list, n);
    free(list);
    return out;
}

LIB_EXPORT const char *api_book_get(const char *id)
{
    Book b;
    StrBuf out;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (book_find(safe(id), &b) != LIB_OK) {
        return fail();
    }
    sb_init(&out);
    json_book(&out, &b);
    return sb_release(&out);
}

/* ------------------------------------------------------------------ */
/*  Issues                                                             */
/* ------------------------------------------------------------------ */
static char *issue_response(const char *personType, const char *personId,
                            const char *bookId, const char *date,
                            const char *okMessage)
{
    char txn[ISSUE_TXN_LEN];
    Issue rec;
    IssueView view;
    Book book;
    Settings settings;
    StrBuf data;
    int rc;

    rc = issue_create(personType, personId, bookId, date, txn);
    if (rc != LIB_OK) {
        return fail();
    }
    if (issue_find(txn, &rec) != LIB_OK) {
        return fail();
    }
    issue_build_view(&rec, &view);
    if (book_find(bookId, &book) != LIB_OK) {
        return fail();
    }
    if (settings_load(&settings) != LIB_OK) {
        return fail();
    }
    lib_clear_error();

    sb_init(&data);
    json_issue_view(&data, &view);
    /* json_issue_view emitted a complete object: reopen it to append the
     * confirmation fields the UI needs (remaining copies, loan period). */
    if (data.len > 0 && data.data[data.len - 1] == '}') {
        data.len -= 1;
        data.data[data.len] = '\0';
    }
    sb_printf(&data, ",\"copiesAvailable\":%d", book.available);
    sb_printf(&data, ",\"loanDays\":%d",
              strcmp(personType, "faculty") == 0 ? settings.facultyLoanDays
                                                 : settings.studentLoanDays);
    sb_put(&data, "}");
    {
        char *out = json_ok(okMessage, data.data);
        sb_free(&data);
        return out;
    }
}

LIB_EXPORT const char *api_issue_student(const char *studentId,
                                         const char *bookId, const char *date)
{
    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    return issue_response("student", safe(studentId), safe(bookId), safe(date),
                          "Book issued to student");
}

LIB_EXPORT const char *api_issue_faculty(const char *facultyId,
                                         const char *bookId, const char *date)
{
    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    return issue_response("faculty", safe(facultyId), safe(bookId), safe(date),
                          "Book issued to faculty member");
}

LIB_EXPORT const char *api_issue_active(const char *personType,
                                        const char *personId)
{
    IssueView *views;
    int n;
    char *out;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (strcmp(safe(personType), "student") == 0) {
        Student s;
        if (student_find(safe(personId), &s) != LIB_OK) {
            return fail();
        }
    } else if (strcmp(safe(personType), "faculty") == 0) {
        Faculty f;
        if (faculty_find(safe(personId), &f) != LIB_OK) {
            return fail();
        }
    } else {
        return json_fail("Unknown borrower type");
    }
    views = (IssueView *)malloc(sizeof(IssueView) * MAX_RECORDS);
    if (!views) {
        return json_fail("Out of memory");
    }
    n = issue_active_view(personType, personId, views, MAX_RECORDS);
    if (n < 0) {
        free(views);
        return fail();
    }
    out = views_array("Active loans loaded", views, n);
    free(views);
    return out;
}

LIB_EXPORT const char *api_issue_find(const char *txn)
{
    Issue rec;
    IssueView view;
    StrBuf b;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (issue_find(safe(txn), &rec) != LIB_OK) {
        return fail();
    }
    issue_build_view(&rec, &view);
    sb_init(&b);
    json_issue_view(&b, &view);
    return sb_release(&b);
}

/* ------------------------------------------------------------------ */
/*  Returns                                                            */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_return_book(const char *txn, const char *returnDate)
{
    IssueView view;
    Settings settings;
    Book book;
    int overdueDays = 0;
    int fine = 0;
    StrBuf data;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    rc = return_book(safe(txn), safe(returnDate), &view, &overdueDays, &fine);
    if (rc != LIB_OK) {
        return fail();
    }
    if (settings_load(&settings) != LIB_OK) {
        return fail();
    }
    if (book_find(view.bookId, &book) != LIB_OK) {
        return fail();
    }

    /* For a returned loan the view's own overdue counter is 0 (it is only
     * meaningful while active), so use the value calculated at return. */
    view.overdueDays = overdueDays;
    view.fine = fine;

    sb_init(&data);
    json_issue_view(&data, &view);
    /* Reopen the serialised object to append the receipt fields. */
    if (data.len > 0 && data.data[data.len - 1] == '}') {
        data.len -= 1;
        data.data[data.len] = '\0';
    }
    sb_printf(&data, ",\"finePerDay\":%d",
              strcmp(view.personType, "faculty") == 0
                  ? settings.facultyFinePerDay
                  : settings.studentFinePerDay);
    sb_printf(&data, ",\"copiesAvailable\":%d", book.available);
    sb_put(&data, "}");

    {
        char *out = json_ok("Book returned", data.data);
        sb_free(&data);
        return out;
    }
}

/* ------------------------------------------------------------------ */
/*  Transactions, dashboard, reports                                   */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_transactions(const char *personType,
                                        const char *status, const char *query,
                                        const char *fromDate,
                                        const char *toDate)
{
    TxnFilter filter;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    filter.personType = safe(personType);
    filter.status = safe(status);
    filter.query = safe(query);
    filter.fromDate = safe(fromDate);
    filter.toDate = safe(toDate);
    return transactions_json(&filter);
}

LIB_EXPORT const char *api_transactions_csv(const char *personType,
                                            const char *status,
                                            const char *query,
                                            const char *fromDate,
                                            const char *toDate)
{
    TxnFilter filter;
    char *csv;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    filter.personType = safe(personType);
    filter.status = safe(status);
    filter.query = safe(query);
    filter.fromDate = safe(fromDate);
    filter.toDate = safe(toDate);
    csv = transactions_csv(&filter);
    if (!csv) {
        return fail();
    }
    return csv;
}

LIB_EXPORT const char *api_dashboard(void)
{
    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    return dashboard_json();
}

LIB_EXPORT const char *api_report(const char *type)
{
    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    return report_json(safe(type));
}

LIB_EXPORT const char *api_report_csv(const char *type)
{
    char *csv;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    csv = report_csv(safe(type));
    if (!csv) {
        return fail();
    }
    return csv;
}

/* ------------------------------------------------------------------ */
/*  Backup                                                             */
/* ------------------------------------------------------------------ */
LIB_EXPORT const char *api_backup_export(void)
{
    char *text;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    text = backup_export_text();
    if (!text) {
        return fail();
    }
    return text;
}

LIB_EXPORT const char *api_backup_validate(const char *text)
{
    BackupCounts counts;
    StrBuf b;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    rc = backup_validate_text(safe(text), &counts);
    if (rc != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    sb_printf(&b, "{\"students\":%d,\"faculty\":%d,\"books\":%d,"
                  "\"issues\":%d,\"transactions\":%d}",
              counts.students, counts.faculty, counts.books, counts.issues,
              counts.transactions);
    {
        char *out = json_ok("Backup validated", b.data);
        sb_free(&b);
        return out;
    }
}

LIB_EXPORT const char *api_backup_import(const char *text, const char *mode)
{
    BackupCounts counts;
    StrBuf b;
    int rc;

    lib_clear_error();
    if (lib_init_files() != LIB_OK) {
        return fail();
    }
    if (!text_equals_ci(safe(mode), "replace")) {
        return json_fail("Restoring a backup requires explicit confirmation");
    }
    rc = backup_import_text(safe(text), &counts);
    if (rc != LIB_OK) {
        return fail();
    }
    sb_init(&b);
    sb_printf(&b, "{\"students\":%d,\"faculty\":%d,\"books\":%d,"
                  "\"issues\":%d,\"transactions\":%d}",
              counts.students, counts.faculty, counts.books, counts.issues,
              counts.transactions);
    {
        char *out = json_ok("Backup restored successfully", b.data);
        sb_free(&b);
        return out;
    }
}
