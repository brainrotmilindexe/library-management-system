/*
 * report.c  --  Statistics, reports and transaction queries.
 *
 * Everything the dashboard shows is derived here from the records on
 * disk: no number is hardcoded in the browser layer.  Each report is
 * built once and rendered either as JSON (for the on-screen table) or
 * as CSV (for download / printing).
 */

#include "report.h"
#include "serialize.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "issue.h"
#include "date_utils.h"
#include "search.h"

#define REPORT_MAX_COLS 10
#define REPORT_CELL 160
#define MAX_CATEGORIES 80

/* ------------------------------------------------------------------ */
/*  In-memory lookup used when serialising many allocations at once.   */
/*  (Avoids re-reading students.dat for every transaction row.)        */
/* ------------------------------------------------------------------ */
static void build_view_fast(const Issue *rec, const Student *students, int ns,
                            const Faculty *faculty, int nf, const Book *books,
                            int nb, IssueView *out)
{
    int i;
    Date today;
    Date due;

    memset(out, 0, sizeof(*out));
    strncpy(out->txn, rec->txn, sizeof(out->txn) - 1);
    strncpy(out->personType, rec->personType, sizeof(out->personType) - 1);
    strncpy(out->personId, rec->personId, sizeof(out->personId) - 1);
    strncpy(out->bookId, rec->bookId, sizeof(out->bookId) - 1);
    strncpy(out->issueDate, rec->issueDate, sizeof(out->issueDate) - 1);
    strncpy(out->dueDate, rec->dueDate, sizeof(out->dueDate) - 1);
    strncpy(out->returnDate, rec->returnDate, sizeof(out->returnDate) - 1);
    out->fine = rec->fine;
    out->status = rec->status;

    if (strcmp(rec->personType, "faculty") == 0) {
        strncpy(out->personName, "Unknown faculty", sizeof(out->personName) - 1);
        for (i = 0; i < nf; ++i) {
            if (strcmp(faculty[i].id, rec->personId) == 0) {
                strncpy(out->personName, faculty[i].name,
                        sizeof(out->personName) - 1);
                break;
            }
        }
    } else {
        strncpy(out->personName, "Unknown student", sizeof(out->personName) - 1);
        for (i = 0; i < ns; ++i) {
            if (strcmp(students[i].id, rec->personId) == 0) {
                strncpy(out->personName, students[i].name,
                        sizeof(out->personName) - 1);
                break;
            }
        }
    }
    strncpy(out->bookTitle, "Unknown title", sizeof(out->bookTitle) - 1);
    for (i = 0; i < nb; ++i) {
        if (strcmp(books[i].id, rec->bookId) == 0) {
            strncpy(out->bookTitle, books[i].title, sizeof(out->bookTitle) - 1);
            break;
        }
    }

    if (rec->status == ISSUE_ACTIVE && date_today(&today) == LIB_OK &&
        date_parse(rec->dueDate, &due) == LIB_OK) {
        int late = date_diff_days(today, due);
        out->overdueDays = (late > 0) ? late : 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Report table builder                                               */
/* ------------------------------------------------------------------ */
typedef struct {
    const char *title;
    int         colCount;
    const char *headers[REPORT_MAX_COLS];
    char        cells[REPORT_MAX_COLS][REPORT_CELL];
    int         cellCount;
    StrBuf      jsonRows;
    StrBuf      csv;
    StrBuf      summary;
    int         firstRow;
    int         firstSummary;
    int         rowCount;
} ReportTable;

static void csv_escape(StrBuf *b, const char *s)
{
    const char *p;
    int needsQuote = 0;

    for (p = s; *p; ++p) {
        if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r') {
            needsQuote = 1;
            break;
        }
    }
    if (!needsQuote) {
        sb_put(b, s);
        return;
    }
    sb_put(b, "\"");
    for (p = s; *p; ++p) {
        if (*p == '"') {
            sb_put(b, "\"\"");
        } else {
            sb_putn(b, p, 1);
        }
    }
    sb_put(b, "\"");
}

static void rt_init(ReportTable *t, const char *title, int colCount,
                    const char *const *headers)
{
    int i;

    memset(t, 0, sizeof(*t));
    t->title = title;
    t->colCount = colCount > REPORT_MAX_COLS ? REPORT_MAX_COLS : colCount;
    for (i = 0; i < t->colCount; ++i) {
        t->headers[i] = headers[i];
    }
    sb_init(&t->jsonRows);
    sb_init(&t->csv);
    sb_init(&t->summary);
    t->firstRow = 1;
    t->firstSummary = 1;

    for (i = 0; i < t->colCount; ++i) {
        if (i > 0) {
            sb_put(&t->csv, ",");
        }
        csv_escape(&t->csv, t->headers[i]);
    }
    sb_put(&t->csv, "\r\n");
}

static void rt_free(ReportTable *t)
{
    sb_free(&t->jsonRows);
    sb_free(&t->csv);
    sb_free(&t->summary);
}

static void rt_cell(ReportTable *t, const char *value)
{
    if (t->cellCount >= t->colCount) {
        return;
    }
    snprintf(t->cells[t->cellCount], REPORT_CELL, "%s", value ? value : "");
    ++t->cellCount;
}

static void rt_cell_int(ReportTable *t, int value)
{
    char buf[24];

    snprintf(buf, sizeof(buf), "%d", value);
    rt_cell(t, buf);
}

static void rt_row_end(ReportTable *t)
{
    int i;

    if (!t->firstRow) {
        sb_put(&t->jsonRows, ",");
    }
    t->firstRow = 0;
    sb_put(&t->jsonRows, "[");
    for (i = 0; i < t->cellCount; ++i) {
        if (i > 0) {
            sb_put(&t->jsonRows, ",");
        }
        sb_json_string(&t->jsonRows, t->cells[i]);
    }
    sb_put(&t->jsonRows, "]");

    for (i = 0; i < t->cellCount; ++i) {
        if (i > 0) {
            sb_put(&t->csv, ",");
        }
        csv_escape(&t->csv, t->cells[i]);
    }
    sb_put(&t->csv, "\r\n");

    t->cellCount = 0;
    ++t->rowCount;
}

static void rt_summary(ReportTable *t, const char *label, const char *value)
{
    if (!t->firstSummary) {
        sb_put(&t->summary, ",");
    }
    t->firstSummary = 0;
    sb_put(&t->summary, "{\"label\":");
    sb_json_string(&t->summary, label);
    sb_put(&t->summary, ",\"value\":");
    sb_json_string(&t->summary, value);
    sb_put(&t->summary, "}");
}

/* ------------------------------------------------------------------ */
/*  Month helpers for the charts and the monthly report                */
/* ------------------------------------------------------------------ */
typedef struct {
    char key[8];       /* YYYY-MM */
    char label[10];    /* Mon YYYY */
    int  issued;
    int  returned;
    int  fines;
} MonthAgg;

static void month_back(Date today, int back, char *key, size_t keySize,
                       char *label, size_t labelSize)
{
    int total = today.y * 12 + (today.m - 1) - back;
    Date d;

    d.y = total / 12;
    d.m = total % 12 + 1;
    d.d = 1;
    date_month_key(d, key, keySize);
    date_month_label(d, label, labelSize);
}

static void months_init(MonthAgg *months, int count, Date today)
{
    int i;

    for (i = 0; i < count; ++i) {
        month_back(today, count - 1 - i, months[i].key,
                   sizeof(months[i].key), months[i].label,
                   sizeof(months[i].label));
        months[i].issued = 0;
        months[i].returned = 0;
        months[i].fines = 0;
    }
}

static void months_fill(MonthAgg *months, int count, const TxnLog *logs, int n)
{
    int i;
    int j;
    Date d;
    char key[8];

    for (i = 0; i < n; ++i) {
        if (date_parse(logs[i].date, &d) != LIB_OK) {
            continue;
        }
        date_month_key(d, key, sizeof(key));
        for (j = 0; j < count; ++j) {
            if (strcmp(months[j].key, key) == 0) {
                if (logs[i].event == TXN_EVENT_ISSUE) {
                    ++months[j].issued;
                } else if (logs[i].event == TXN_EVENT_RETURN) {
                    ++months[j].returned;
                    months[j].fines += logs[i].fine;
                }
                break;
            }
        }
    }
}

/* Newest activity first. */
static int cmp_activity_desc(const void *a, const void *b)
{
    const IssueView *x = (const IssueView *)a;
    const IssueView *y = (const IssueView *)b;
    const char *dx = x->returnDate[0] ? x->returnDate : x->issueDate;
    const char *dy = y->returnDate[0] ? y->returnDate : y->issueDate;
    int c = strcmp(dy, dx);

    return c != 0 ? c : strcmp(y->txn, x->txn);
}

static int cmp_issue_date_desc(const void *a, const void *b)
{
    const IssueView *x = (const IssueView *)a;
    const IssueView *y = (const IssueView *)b;
    int c = strcmp(y->issueDate, x->issueDate);

    return c != 0 ? c : strcmp(y->txn, x->txn);
}

/* ------------------------------------------------------------------ */
/*  Transaction query (Transactions page)                              */
/* ------------------------------------------------------------------ */
int transactions_query(const TxnFilter *filter, IssueView *out, int max)
{
    Issue *issues;
    Student *students;
    Faculty *faculty;
    Book *books;
    IssueView *views;
    int ni = 0, ns = 0, nf = 0, nb = 0;
    int written = 0;
    int i;
    int rc;
    Date from, to;
    int haveFrom = 0;
    int haveTo = 0;
    const char *personType = filter ? filter->personType : NULL;
    const char *status = filter ? filter->status : NULL;
    const char *query = filter ? filter->query : "";
    TxnFilter empty = {"all", "all", "", "", ""};

    if (!filter) {
        filter = &empty;
    }
    if (!out || max <= 0) {
        lib_set_error("Invalid query request");
        return LIB_ERR_INVALID;
    }
    if (filter->fromDate && filter->fromDate[0]) {
        if (date_parse(filter->fromDate, &from) != LIB_OK) {
            lib_set_error("From date must be a valid date (YYYY-MM-DD)");
            return LIB_ERR_INVALID;
        }
        haveFrom = 1;
    }
    if (filter->toDate && filter->toDate[0]) {
        if (date_parse(filter->toDate, &to) != LIB_OK) {
            lib_set_error("To date must be a valid date (YYYY-MM-DD)");
            return LIB_ERR_INVALID;
        }
        haveTo = 1;
    }

    issues = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    students = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    faculty = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    books = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    views = (IssueView *)malloc(sizeof(IssueView) * MAX_RECORDS);
    if (!issues || !students || !faculty || !books || !views) {
        free(issues); free(students); free(faculty); free(books); free(views);
        lib_set_error("Out of memory while querying transactions");
        return LIB_ERR_MEMORY;
    }

    rc = issue_load_all(issues, MAX_RECORDS);
    if (rc < 0) { goto done; }
    ni = rc;
    rc = student_load_all(students, MAX_RECORDS);
    if (rc < 0) { goto done; }
    ns = rc;
    rc = faculty_load_all(faculty, MAX_RECORDS);
    if (rc < 0) { goto done; }
    nf = rc;
    rc = book_load_all(books, MAX_RECORDS);
    if (rc < 0) { goto done; }
    nb = rc;

    for (i = 0; i < ni; ++i) {
        IssueView view;
        int include = 1;

        build_view_fast(&issues[i], students, ns, faculty, nf, books, nb, &view);

        if (personType && personType[0] &&
            !text_equals_ci(personType, "all") &&
            !text_equals_ci(view.personType, personType)) {
            include = 0;
        }
        if (include && status && status[0] &&
            !text_equals_ci(status, "all")) {
            if (text_equals_ci(status, "active")) {
                include = (view.status == ISSUE_ACTIVE);
            } else if (text_equals_ci(status, "returned")) {
                include = (view.status == ISSUE_RETURNED);
            } else if (text_equals_ci(status, "overdue")) {
                include = (view.status == ISSUE_ACTIVE &&
                           view.overdueDays > 0 &&
                           strcmp(view.personType, "student") == 0);
            } else {
                include = 0;
            }
        }
        if (include && query && query[0]) {
            include = text_contains_ci(view.txn, query) ||
                      text_contains_ci(view.personId, query) ||
                      text_contains_ci(view.personName, query) ||
                      text_contains_ci(view.bookId, query) ||
                      text_contains_ci(view.bookTitle, query) ||
                      text_contains_ci(view.personType, query);
        }
        if (include && haveFrom) {
            Date d;
            if (date_parse(view.issueDate, &d) == LIB_OK &&
                date_compare(d, from) < 0) {
                include = 0;
            }
        }
        if (include && haveTo) {
            Date d;
            if (date_parse(view.issueDate, &d) == LIB_OK &&
                date_compare(d, to) > 0) {
                include = 0;
            }
        }
        if (include) {
            out[written++] = view;
        }
    }
    qsort(out, (size_t)written, sizeof(IssueView), cmp_issue_date_desc);
    rc = written;

done:
    free(issues);
    free(students);
    free(faculty);
    free(books);
    free(views);
    return rc;
}

static void issue_views_json_array(StrBuf *b, const IssueView *views, int n)
{
    int i;

    sb_put(b, "[");
    for (i = 0; i < n; ++i) {
        if (i > 0) {
            sb_put(b, ",");
        }
        json_issue_view(b, &views[i]);
    }
    sb_put(b, "]");
}

char *transactions_json(const TxnFilter *filter)
{
    IssueView *views;
    StrBuf data;
    int n;
    char *out;

    views = (IssueView *)malloc(sizeof(IssueView) * MAX_RECORDS);
    if (!views) {
        return json_fail("Out of memory");
    }
    n = transactions_query(filter, views, MAX_RECORDS);
    if (n < 0) {
        free(views);
        return json_fail(lib_last_error());
    }
    sb_init(&data);
    issue_views_json_array(&data, views, n);
    out = json_ok("Transactions loaded", data.data);
    sb_free(&data);
    free(views);
    return out;
}

char *transactions_csv(const TxnFilter *filter)
{
    IssueView *views;
    int n, i;
    StrBuf csv;
    char *out;

    views = (IssueView *)malloc(sizeof(IssueView) * MAX_RECORDS);
    if (!views) {
        return NULL;
    }
    n = transactions_query(filter, views, MAX_RECORDS);
    if (n < 0) {
        free(views);
        return NULL;
    }
    sb_init(&csv);
    sb_put(&csv, "Transaction ID,Person Type,Person ID,Person Name,Book ID,"
                 "Book Title,Issue Date,Due Date,Return Date,Status,"
                 "Days Overdue,Fine (Rs.)\r\n");
    for (i = 0; i < n; ++i) {
        char fine[16];
        char late[16];
        snprintf(fine, sizeof(fine), "%d", views[i].fine);
        snprintf(late, sizeof(late), "%d",
                 views[i].status == ISSUE_ACTIVE ? views[i].overdueDays : 0);
        csv_escape(&csv, views[i].txn);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].personType);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].personId);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].personName);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].bookId);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].bookTitle);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].issueDate);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].dueDate);
        sb_put(&csv, ",");
        csv_escape(&csv, views[i].returnDate);
        sb_put(&csv, ",");
        sb_put(&csv, views[i].status == ISSUE_ACTIVE ? "Active" : "Returned");
        sb_put(&csv, ",");
        sb_put(&csv, late);
        sb_put(&csv, ",");
        sb_put(&csv, fine);
        sb_put(&csv, "\r\n");
    }
    free(views);
    out = sb_release(&csv);
    return out;
}

/* ------------------------------------------------------------------ */
/*  Dashboard                                                          */
/* ------------------------------------------------------------------ */
char *dashboard_json(void)
{
    Settings settings;
    Student *students = NULL;
    Faculty *faculty = NULL;
    Book *books = NULL;
    Issue *issues = NULL;
    IssueView *views = NULL;
    TxnLog *logs = NULL;
    MonthAgg months[6];
    struct { char name[BOOK_CATEGORY_LEN]; int titles; int copies; int available; } cats[MAX_CATEGORIES];
    int ns = 0, nf = 0, nb = 0, ni = 0, nlog = 0;
    int nCat = 0;
    int i, j;
    int activeCount = 0;
    int overdueCount = 0;
    int fineTotal = 0;
    int copies = 0;
    int available = 0;
    Date today;
    char todayBuf[12] = "";
    StrBuf out;
    char *result = NULL;

    if (settings_load(&settings) != LIB_OK) {
        return json_fail(lib_last_error());
    }
    students = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    faculty = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    books = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    issues = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    views = (IssueView *)malloc(sizeof(IssueView) * MAX_RECORDS);
    logs = (TxnLog *)malloc(sizeof(TxnLog) * MAX_RECORDS);
    if (!students || !faculty || !books || !issues || !views || !logs) {
        result = json_fail("Out of memory while building the dashboard");
        goto cleanup;
    }

    if ((ns = student_load_all(students, MAX_RECORDS)) < 0) {
        result = json_fail(lib_last_error());
        goto cleanup;
    }
    if ((nf = faculty_load_all(faculty, MAX_RECORDS)) < 0) {
        result = json_fail(lib_last_error());
        goto cleanup;
    }
    if ((nb = book_load_all(books, MAX_RECORDS)) < 0) {
        result = json_fail(lib_last_error());
        goto cleanup;
    }
    if ((ni = issue_load_all(issues, MAX_RECORDS)) < 0) {
        result = json_fail(lib_last_error());
        goto cleanup;
    }

    if (date_today(&today) != LIB_OK) {
        today.y = 2026; today.m = 1; today.d = 1;
    }
    date_format(today, todayBuf, sizeof(todayBuf));

    for (i = 0; i < nb; ++i) {
        copies += books[i].total;
        available += books[i].available;
    }
    for (i = 0; i < ni; ++i) {
        IssueView v;

        build_view_fast(&issues[i], students, ns, faculty, nf, books, nb, &v);
        views[i] = v;
        if (v.status == ISSUE_ACTIVE) {
            ++activeCount;
            if (strcmp(v.personType, "student") == 0 && v.overdueDays > 0) {
                ++overdueCount;
            }
        } else if (strcmp(v.personType, "student") == 0 && v.fine > 0) {
            fineTotal += v.fine;
        }
    }

    /* Book distribution by category. */
    for (i = 0; i < nb; ++i) {
        int found = -1;
        for (j = 0; j < nCat; ++j) {
            if (strcmp(cats[j].name, books[i].category) == 0) {
                found = j;
                break;
            }
        }
        if (found < 0 && nCat < MAX_CATEGORIES) {
            found = nCat++;
            memset(cats[found].name, 0, sizeof(cats[found].name));
            strncpy(cats[found].name, books[i].category,
                    sizeof(cats[found].name) - 1);
            cats[found].titles = 0;
            cats[found].copies = 0;
            cats[found].available = 0;
        }
        if (found >= 0) {
            cats[found].titles += 1;
            cats[found].copies += books[i].total;
            cats[found].available += books[i].available;
        }
    }

    nlog = txn_log_load_all(logs, MAX_RECORDS);
    if (nlog < 0) {
        /* The chart simply stays empty if the audit log is unreadable. */
        lib_clear_error();
        nlog = 0;
    }
    months_init(months, 6, today);
    months_fill(months, 6, logs, nlog);

    /* Recent activity: newest 6 allocations / returns. */
    qsort(views, (size_t)ni, sizeof(IssueView), cmp_activity_desc);

    sb_init(&out);
    sb_put(&out, "{\"today\":");
    sb_json_string(&out, todayBuf);
    sb_put(&out, ",\"libraryName\":");
    sb_json_string(&out, settings.libraryName);

    sb_put(&out, ",\"stats\":{");
    sb_printf(&out, "\"students\":%d,", ns);
    sb_printf(&out, "\"faculty\":%d,", nf);
    sb_printf(&out, "\"titles\":%d,", nb);
    sb_printf(&out, "\"copies\":%d,", copies);
    sb_printf(&out, "\"available\":%d,", available);
    sb_printf(&out, "\"issued\":%d,", activeCount);
    sb_printf(&out, "\"issuedCopies\":%d,", copies - available);
    sb_printf(&out, "\"overdue\":%d,", overdueCount);
    sb_printf(&out, "\"fines\":%d,", fineTotal);
    sb_printf(&out, "\"consistent\":%s",
              (copies - available == activeCount) ? "true" : "false");
    sb_put(&out, "}");

    sb_put(&out, ",\"policy\":");
    json_settings(&out, &settings);

    /* Recently registered students (last five, newest first). */
    sb_put(&out, ",\"recentStudents\":[");
    {
        int shown = 0;
        for (i = ns - 1; i >= 0 && shown < 5; --i, ++shown) {
            if (shown > 0) {
                sb_put(&out, ",");
            }
            json_student(&out, &students[i]);
        }
    }
    sb_put(&out, "]");

    /* Recently added books. */
    sb_put(&out, ",\"recentBooks\":[");
    {
        int shown = 0;
        for (i = nb - 1; i >= 0 && shown < 5; --i, ++shown) {
            if (shown > 0) {
                sb_put(&out, ",");
            }
            json_book(&out, &books[i]);
        }
    }
    sb_put(&out, "]");

    /* Recent issues and returns. */
    sb_put(&out, ",\"recentActivity\":[");
    for (i = 0; i < ni && i < 6; ++i) {
        if (i > 0) {
            sb_put(&out, ",");
        }
        json_issue_view(&out, &views[i]);
    }
    sb_put(&out, "]");

    /* Category distribution. */
    sb_put(&out, ",\"categories\":[");
    for (i = 0; i < nCat; ++i) {
        if (i > 0) {
            sb_put(&out, ",");
        }
        sb_put(&out, "{");
        sb_json_key(&out, "category");
        sb_json_string(&out, cats[i].name);
        sb_printf(&out, ",\"titles\":%d,\"copies\":%d,\"available\":%d}",
                  cats[i].titles, cats[i].copies, cats[i].available);
    }
    sb_put(&out, "]");

    /* Six month transaction chart. */
    sb_put(&out, ",\"monthly\":[");
    for (i = 0; i < 6; ++i) {
        if (i > 0) {
            sb_put(&out, ",");
        }
        sb_put(&out, "{\"key\":");
        sb_json_string(&out, months[i].key);
        sb_put(&out, ",\"label\":");
        sb_json_string(&out, months[i].label);
        sb_printf(&out, ",\"issued\":%d,\"returned\":%d,\"fines\":%d}",
                  months[i].issued, months[i].returned, months[i].fines);
    }
    sb_put(&out, "]");

    sb_put(&out, "}");
    result = sb_release(&out);

cleanup:
    free(students);
    free(faculty);
    free(books);
    free(issues);
    free(views);
    free(logs);
    return result ? result : json_fail("Failed to build the dashboard");
}

/* ------------------------------------------------------------------ */
/*  Reports                                                            */
/* ------------------------------------------------------------------ */
static int build_report(const char *type, ReportTable *t)
{
    static const char *invCols[8] = {"Book ID", "ISBN", "Title", "Author",
                                     "Category", "Total", "Available", "Issued"};
    static const char *availCols[6] = {"Book ID", "ISBN", "Title", "Author",
                                       "Category", "Available"};
    static const char *issuedCols[9] = {"Transaction", "Borrower Type",
                                        "Borrower ID", "Borrower", "Book ID",
                                        "Book Title", "Issue Date", "Due Date",
                                        "Days Overdue"};
    static const char *stuCols[9] = {"Student ID", "Name", "Department",
                                     "Year", "Email", "Phone", "Registered",
                                     "Active Loans", "Fines (Rs.)"};
    static const char *facCols[8] = {"Faculty ID", "Name", "Department",
                                     "Email", "Phone", "Registered",
                                     "Active Loans", "Fines (Rs.)"};
    static const char *overCols[7] = {"Transaction", "Student ID", "Student",
                                      "Book Title", "Due Date",
                                      "Days Overdue", "Accrued Fine (Rs.)"};
    static const char *fineCols[6] = {"Transaction", "Student ID", "Student",
                                      "Book Title", "Return Date",
                                      "Fine (Rs.)"};
    static const char *monthCols[4] = {"Month", "Issued", "Returned",
                                       "Fines (Rs.)"};
    Settings settings;
    Student *students;
    Faculty *faculty;
    Book *books;
    Issue *issues;
    TxnLog *logs;
    int ns = 0, nf = 0, nb = 0, ni = 0, nlog = 0;
    int i;
    int rc;

    if (!type) {
        lib_set_error("No report type supplied");
        return LIB_ERR_INVALID;
    }
    if (settings_load(&settings) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    students = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    faculty = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    books = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    issues = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    logs = (TxnLog *)malloc(sizeof(TxnLog) * MAX_RECORDS);
    if (!students || !faculty || !books || !issues || !logs) {
        free(students); free(faculty); free(books); free(issues); free(logs);
        lib_set_error("Out of memory while building the report");
        return LIB_ERR_MEMORY;
    }
    if ((ns = student_load_all(students, MAX_RECORDS)) < 0 ||
        (nf = faculty_load_all(faculty, MAX_RECORDS)) < 0 ||
        (nb = book_load_all(books, MAX_RECORDS)) < 0 ||
        (ni = issue_load_all(issues, MAX_RECORDS)) < 0) {
        rc = LIB_ERR_FILE;
        goto done;
    }
    nlog = txn_log_load_all(logs, MAX_RECORDS);
    if (nlog < 0) {
        lib_clear_error();
        nlog = 0;
    }

    if (text_equals_ci(type, "inventory")) {
        int totalCopies = 0, totalAvail = 0;
        char buf[24];

        rt_init(t, "Complete book inventory", 8, invCols);
        for (i = 0; i < nb; ++i) {
            rt_cell(t, books[i].id);
            rt_cell(t, books[i].isbn);
            rt_cell(t, books[i].title);
            rt_cell(t, books[i].author);
            rt_cell(t, books[i].category);
            rt_cell_int(t, books[i].total);
            rt_cell_int(t, books[i].available);
            rt_cell_int(t, books[i].total - books[i].available);
            rt_row_end(t);
            totalCopies += books[i].total;
            totalAvail += books[i].available;
        }
        snprintf(buf, sizeof(buf), "%d", nb);
        rt_summary(t, "Titles catalogued", buf);
        snprintf(buf, sizeof(buf), "%d", totalCopies);
        rt_summary(t, "Physical copies", buf);
        snprintf(buf, sizeof(buf), "%d", totalAvail);
        rt_summary(t, "Copies on shelf", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "available")) {
        int onShelf = 0;
        char buf[24];

        rt_init(t, "Available books", 6, availCols);
        for (i = 0; i < nb; ++i) {
            if (books[i].available <= 0) {
                continue;
            }
            rt_cell(t, books[i].id);
            rt_cell(t, books[i].isbn);
            rt_cell(t, books[i].title);
            rt_cell(t, books[i].author);
            rt_cell(t, books[i].category);
            rt_cell_int(t, books[i].available);
            rt_row_end(t);
            onShelf += books[i].available;
        }
        snprintf(buf, sizeof(buf), "%d", onShelf);
        rt_summary(t, "Copies available", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "issued")) {
        int active = 0;

        rt_init(t, "Issued books (active allocations)", 9, issuedCols);
        for (i = 0; i < ni; ++i) {
            IssueView v;
            if (issues[i].status != ISSUE_ACTIVE) {
                continue;
            }
            build_view_fast(&issues[i], students, ns, faculty, nf, books, nb, &v);
            rt_cell(t, v.txn);
            rt_cell(t, v.personType);
            rt_cell(t, v.personId);
            rt_cell(t, v.personName);
            rt_cell(t, v.bookId);
            rt_cell(t, v.bookTitle);
            rt_cell(t, v.issueDate);
            rt_cell(t, v.dueDate);
            rt_cell_int(t, v.overdueDays);
            rt_row_end(t);
            ++active;
        }
        {
            char buf[24];
            snprintf(buf, sizeof(buf), "%d", active);
            rt_summary(t, "Active allocations", buf);
        }
        rc = LIB_OK;
    } else if (text_equals_ci(type, "students")) {
        char buf[24];

        rt_init(t, "Registered students", 9, stuCols);
        for (i = 0; i < ns; ++i) {
            int active = 0;
            int fines = 0;
            int k;
            for (k = 0; k < ni; ++k) {
                if (strcmp(issues[k].personId, students[i].id) != 0 ||
                    strcmp(issues[k].personType, "student") != 0) {
                    continue;
                }
                if (issues[k].status == ISSUE_ACTIVE) {
                    ++active;
                } else {
                    fines += issues[k].fine;
                }
            }
            rt_cell(t, students[i].id);
            rt_cell(t, students[i].name);
            rt_cell(t, students[i].dept);
            rt_cell(t, students[i].year);
            rt_cell(t, students[i].email);
            rt_cell(t, students[i].phone);
            rt_cell(t, students[i].created);
            rt_cell_int(t, active);
            rt_cell_int(t, fines);
            rt_row_end(t);
        }
        snprintf(buf, sizeof(buf), "%d", ns);
        rt_summary(t, "Students registered", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "faculty")) {
        char buf[24];

        rt_init(t, "Registered faculty", 8, facCols);
        for (i = 0; i < nf; ++i) {
            int active = 0;
            int fines = 0;
            int k;
            for (k = 0; k < ni; ++k) {
                if (strcmp(issues[k].personId, faculty[i].id) != 0 ||
                    strcmp(issues[k].personType, "faculty") != 0) {
                    continue;
                }
                if (issues[k].status == ISSUE_ACTIVE) {
                    ++active;
                } else {
                    fines += issues[k].fine;
                }
            }
            rt_cell(t, faculty[i].id);
            rt_cell(t, faculty[i].name);
            rt_cell(t, faculty[i].dept);
            rt_cell(t, faculty[i].email);
            rt_cell(t, faculty[i].phone);
            rt_cell(t, faculty[i].created);
            rt_cell_int(t, active);
            rt_cell_int(t, fines);
            rt_row_end(t);
        }
        snprintf(buf, sizeof(buf), "%d", nf);
        rt_summary(t, "Faculty registered", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "overdue")) {
        int count = 0;
        int accruedTotal = 0;
        char buf[24];

        rt_init(t, "Overdue student books", 7, overCols);
        for (i = 0; i < ni; ++i) {
            IssueView v;
            int accrued;
            if (issues[i].status != ISSUE_ACTIVE) {
                continue;
            }
            build_view_fast(&issues[i], students, ns, faculty, nf, books, nb, &v);
            if (strcmp(v.personType, "student") != 0 || v.overdueDays <= 0) {
                continue;
            }
            accrued = v.overdueDays * settings.studentFinePerDay;
            rt_cell(t, v.txn);
            rt_cell(t, v.personId);
            rt_cell(t, v.personName);
            rt_cell(t, v.bookTitle);
            rt_cell(t, v.dueDate);
            rt_cell_int(t, v.overdueDays);
            rt_cell_int(t, accrued);
            rt_row_end(t);
            ++count;
            accruedTotal += accrued;
        }
        snprintf(buf, sizeof(buf), "%d", count);
        rt_summary(t, "Overdue loans", buf);
        snprintf(buf, sizeof(buf), "%d", accruedTotal);
        rt_summary(t, "Accrued fine if returned today (Rs.)", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "fines")) {
        int total = 0;
        char buf[24];

        rt_init(t, "Fine collection report", 6, fineCols);
        for (i = 0; i < ni; ++i) {
            IssueView v;
            if (issues[i].status != ISSUE_RETURNED ||
                strcmp(issues[i].personType, "student") != 0 ||
                issues[i].fine <= 0) {
                continue;
            }
            build_view_fast(&issues[i], students, ns, faculty, nf, books, nb, &v);
            rt_cell(t, v.txn);
            rt_cell(t, v.personId);
            rt_cell(t, v.personName);
            rt_cell(t, v.bookTitle);
            rt_cell(t, v.returnDate);
            rt_cell_int(t, v.fine);
            rt_row_end(t);
            total += v.fine;
        }
        snprintf(buf, sizeof(buf), "%d", total);
        rt_summary(t, "Total fines recorded (Rs.)", buf);
        rc = LIB_OK;
    } else if (text_equals_ci(type, "monthly")) {
        MonthAgg months[12];
        Date today;
        int k;

        if (date_today(&today) != LIB_OK) {
            today.y = 2026; today.m = 1; today.d = 1;
        }
        months_init(months, 12, today);
        months_fill(months, 12, logs, nlog);
        rt_init(t, "Monthly transaction report (last 12 months)", 4, monthCols);
        for (k = 0; k < 12; ++k) {
            rt_cell(t, months[k].label);
            rt_cell_int(t, months[k].issued);
            rt_cell_int(t, months[k].returned);
            rt_cell_int(t, months[k].fines);
            rt_row_end(t);
        }
        rc = LIB_OK;
    } else {
        lib_set_error("Unknown report type '%s'", type);
        rc = LIB_ERR_INVALID;
    }

done:
    free(students);
    free(faculty);
    free(books);
    free(issues);
    free(logs);
    return rc;
}

char *report_json(const char *type)
{
    ReportTable t;
    StrBuf out;
    int rc;
    int i;
    char *result;

    /* Zero the table first: build_report() can fail before rt_init(),
     * and freeing uninitialised buffers would be undefined behaviour. */
    memset(&t, 0, sizeof(t));
    rc = build_report(type, &t);
    if (rc != LIB_OK) {
        rt_free(&t);
        return json_fail(lib_last_error());
    }
    sb_init(&out);
    sb_put(&out, "{\"title\":");
    sb_json_string(&out, t.title);
    sb_put(&out, ",\"columns\":[");
    for (i = 0; i < t.colCount; ++i) {
        if (i > 0) {
            sb_put(&out, ",");
        }
        sb_json_string(&out, t.headers[i]);
    }
    sb_put(&out, "],\"rows\":[");
    sb_put(&out, t.jsonRows.data ? t.jsonRows.data : "");
    sb_put(&out, "],\"rowCount\":");
    sb_printf(&out, "%d", t.rowCount);
    sb_put(&out, ",\"summary\":[");
    sb_put(&out, t.summary.data ? t.summary.data : "");
    sb_put(&out, "]}");

    result = sb_release(&out);
    rt_free(&t);
    return result;
}

char *report_csv(const char *type)
{
    ReportTable t;
    int rc;
    char *result;

    memset(&t, 0, sizeof(t));
    rc = build_report(type, &t);
    if (rc != LIB_OK) {
        rt_free(&t);
        return NULL;
    }
    result = sb_release(&t.csv);
    rt_free(&t);
    return result;
}
