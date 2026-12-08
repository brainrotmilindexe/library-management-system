/*
 * issue.c  --  Book allocation (issue) for students and faculty.
 *
 * One allocation = one Issue record in issues.dat plus one ISSUE event
 * in the append-only transactions.dat audit log.  The order of writes is
 * deliberate: the inventory is decremented first, and if the issue
 * record cannot be written the inventory change is rolled back, so a
 * failed disk write never leaves copies "lost".
 */

#include "issue.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "date_utils.h"
#include "search.h"

#include <stdio.h>

static Issue *load_buffer(int *count)
{
    Issue *list;
    int n;

    list = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while loading allocations");
        return NULL;
    }
    n = issue_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return NULL;
    }
    *count = n;
    return list;
}

int issue_load_all(Issue *out, int max)
{
    int n = 0;
    int rc;

    rc = file_read_records(PATH_ISSUES, MAGIC_ISSUE, out, sizeof(Issue), max,
                           &n);
    return (rc == LIB_OK) ? n : rc;
}

int issue_find_index(const char *txn)
{
    Issue *list;
    int n = 0;
    int i;
    int index = -1;

    if (!txn) {
        lib_set_error("No transaction ID supplied");
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].txn, txn) == 0) {
            index = i;
            break;
        }
    }
    free(list);
    if (index < 0) {
        lib_set_error("Transaction '%s' does not exist", txn);
        return LIB_ERR_NOT_FOUND;
    }
    return index;
}

int issue_find(const char *txn, Issue *out)
{
    Issue *list;
    int n = 0;
    int i;
    int found = 0;

    if (!txn || !out) {
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].txn, txn) == 0) {
            *out = list[i];
            found = 1;
            break;
        }
    }
    free(list);
    if (!found) {
        lib_set_error("Transaction '%s' does not exist", txn);
        return LIB_ERR_NOT_FOUND;
    }
    return LIB_OK;
}

int issue_count_active(void)
{
    Issue *list;
    int n = 0;
    int i;
    int count = 0;

    list = load_buffer(&n);
    if (!list) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        if (list[i].status == ISSUE_ACTIVE) {
            ++count;
        }
    }
    free(list);
    return count;
}

int issue_count_active_for(const char *personType, const char *personId)
{
    Issue *list;
    int n = 0;
    int i;
    int count = 0;

    list = load_buffer(&n);
    if (!list) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        if (list[i].status == ISSUE_ACTIVE &&
            strcmp(list[i].personType, personType) == 0 &&
            strcmp(list[i].personId, personId) == 0) {
            ++count;
        }
    }
    free(list);
    return count;
}

int issue_has_active(const char *personType, const char *personId,
                     const char *bookId)
{
    Issue *list;
    int n = 0;
    int i;
    int found = 0;

    list = load_buffer(&n);
    if (!list) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        if (list[i].status == ISSUE_ACTIVE &&
            strcmp(list[i].personType, personType) == 0 &&
            strcmp(list[i].personId, personId) == 0 &&
            strcmp(list[i].bookId, bookId) == 0) {
            found = 1;
            break;
        }
    }
    free(list);
    return found;
}

/* Transaction IDs look like TXN-00001 and are derived from the highest
 * existing ID, so they stay unique even after restarts. */
int issue_next_txn(char *out, size_t outSize)
{
    Issue *list;
    int n = 0;
    int i;
    int max = 0;

    if (!out || outSize < 12) {
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        int value = atoi(list[i].txn + 4);
        if (value > max) {
            max = value;
        }
    }
    free(list);
    snprintf(out, outSize, "TXN-%05d", max + 1);
    return LIB_OK;
}

/* Join an allocation with the person and book it refers to. */
int issue_build_view(const Issue *rec, IssueView *out)
{
    Student student;
    Faculty faculty;
    Book book;
    Date today;
    Date due;

    if (!rec || !out) {
        return LIB_ERR_INVALID;
    }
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
        if (faculty_find(rec->personId, &faculty) == LIB_OK) {
            strncpy(out->personName, faculty.name, sizeof(out->personName) - 1);
        } else {
            strncpy(out->personName, "Unknown faculty",
                    sizeof(out->personName) - 1);
        }
    } else {
        if (student_find(rec->personId, &student) == LIB_OK) {
            strncpy(out->personName, student.name, sizeof(out->personName) - 1);
        } else {
            strncpy(out->personName, "Unknown student",
                    sizeof(out->personName) - 1);
        }
    }
    if (book_find(rec->bookId, &book) == LIB_OK) {
        strncpy(out->bookTitle, book.title, sizeof(out->bookTitle) - 1);
    } else {
        strncpy(out->bookTitle, "Unknown title", sizeof(out->bookTitle) - 1);
    }
    lib_clear_error();

    out->overdueDays = 0;
    if (rec->status == ISSUE_ACTIVE &&
        date_today(&today) == LIB_OK &&
        date_parse(rec->dueDate, &due) == LIB_OK) {
        int late = date_diff_days(today, due);
        out->overdueDays = (late > 0) ? late : 0;
    }
    return LIB_OK;
}

int issue_active_view(const char *personType, const char *personId,
                      IssueView *out, int max)
{
    Issue *list;
    int n = 0;
    int i;
    int written = 0;

    if (!personType || !personId || !out || max <= 0) {
        lib_set_error("Invalid request");
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n && written < max; ++i) {
        if (list[i].status != ISSUE_ACTIVE) {
            continue;
        }
        if (strcmp(list[i].personType, personType) != 0 ||
            strcmp(list[i].personId, personId) != 0) {
            continue;
        }
        issue_build_view(&list[i], &out[written]);
        ++written;
    }
    free(list);
    return written;
}

int txn_log_append(const Issue *rec, int event, const char *date)
{
    TxnLog log;

    if (!rec || !date) {
        return LIB_ERR_INVALID;
    }
    memset(&log, 0, sizeof(log));
    strncpy(log.txn, rec->txn, sizeof(log.txn) - 1);
    log.event = event;
    strncpy(log.date, date, sizeof(log.date) - 1);
    strncpy(log.personId, rec->personId, sizeof(log.personId) - 1);
    strncpy(log.bookId, rec->bookId, sizeof(log.bookId) - 1);
    log.fine = rec->fine;
    return file_append_record(PATH_TRANSACTIONS, MAGIC_TXN, &log, sizeof(log));
}

int txn_log_load_all(TxnLog *out, int max)
{
    int n = 0;
    int rc;

    rc = file_read_records(PATH_TRANSACTIONS, MAGIC_TXN, out, sizeof(TxnLog),
                           max, &n);
    return (rc == LIB_OK) ? n : rc;
}

/* ------------------------------------------------------------------ */
/*  The allocation workflow shared by students and faculty.            */
/* ------------------------------------------------------------------ */
int issue_create(const char *personType, const char *personId,
                 const char *bookId, const char *issueDate, char *txnOut)
{
    Settings settings;
    Student student;
    Faculty faculty;
    Book book;
    Date issueDateValue;
    Date dueDateValue;
    char dueBuf[12];
    char txn[ISSUE_TXN_LEN];
    Issue rec;
    int rc;
    int limit;
    int loanDays;
    int activeCount;

    if (!personType || !personId || !bookId || !issueDate || !txnOut) {
        lib_set_error("Missing allocation details");
        return LIB_ERR_INVALID;
    }
    if (strcmp(personType, "student") != 0 &&
        strcmp(personType, "faculty") != 0) {
        lib_set_error("Unknown borrower type '%s'", personType);
        return LIB_ERR_INVALID;
    }
    if (date_parse(issueDate, &issueDateValue) != LIB_OK) {
        lib_set_error("Issue date '%s' is not a valid calendar date",
                      issueDate);
        return LIB_ERR_INVALID;
    }
    if (date_today(&dueDateValue) == LIB_OK &&
        date_compare(issueDateValue, dueDateValue) > 0) {
        lib_set_error("Issue date cannot be in the future");
        return LIB_ERR_INVALID;
    }

    rc = settings_load(&settings);
    if (rc != LIB_OK) {
        return rc;
    }

    if (strcmp(personType, "student") == 0) {
        if (!valid_identifier(personId)) {
            lib_set_error("Student ID is not valid");
            return LIB_ERR_INVALID;
        }
        rc = student_find(personId, &student);
        if (rc != LIB_OK) {
            return LIB_ERR_NOT_FOUND;   /* message set by student_find */
        }
        limit = settings.maxStudentBooks;
        loanDays = settings.studentLoanDays;
    } else {
        if (!valid_identifier(personId)) {
            lib_set_error("Faculty ID is not valid");
            return LIB_ERR_INVALID;
        }
        rc = faculty_find(personId, &faculty);
        if (rc != LIB_OK) {
            return LIB_ERR_NOT_FOUND;
        }
        limit = settings.maxFacultyBooks;
        loanDays = settings.facultyLoanDays;
    }

    rc = book_find(bookId, &book);
    if (rc != LIB_OK) {
        return LIB_ERR_NOT_FOUND;
    }
    if (book.available <= 0) {
        lib_set_error("'%s' has no available copies (all %d are issued)",
                      book.title, book.total);
        return LIB_ERR_UNAVAILABLE;
    }
    if (issue_has_active(personType, personId, bookId)) {
        lib_set_error("This borrower already has an active loan of '%s'",
                      book.title);
        return LIB_ERR_DUPLICATE;
    }
    activeCount = issue_count_active_for(personType, personId);
    if (activeCount >= limit) {
        lib_set_error("Borrowing limit reached: %d active loans allowed",
                      limit);
        return LIB_ERR_LIMIT;
    }

    if (date_add_days(issueDateValue, loanDays, &dueDateValue) != LIB_OK) {
        lib_set_error("Cannot calculate a due date for this issue date");
        return LIB_ERR_INVALID;
    }
    date_format(dueDateValue, dueBuf, sizeof(dueBuf));

    rc = issue_next_txn(txn, sizeof(txn));
    if (rc != LIB_OK) {
        return rc;
    }

    memset(&rec, 0, sizeof(rec));
    strncpy(rec.txn, txn, sizeof(rec.txn) - 1);
    strncpy(rec.personType, personType, sizeof(rec.personType) - 1);
    strncpy(rec.personId, personId, sizeof(rec.personId) - 1);
    strncpy(rec.bookId, bookId, sizeof(rec.bookId) - 1);
    strncpy(rec.issueDate, issueDate, sizeof(rec.issueDate) - 1);
    strncpy(rec.dueDate, dueBuf, sizeof(rec.dueDate) - 1);
    rec.returnDate[0] = '\0';
    rec.fine = 0;
    rec.status = ISSUE_ACTIVE;

    /* Inventory first; roll the count back if the record cannot be saved. */
    rc = book_adjust_available(bookId, -1);
    if (rc != LIB_OK) {
        return rc;
    }
    rc = file_append_record(PATH_ISSUES, MAGIC_ISSUE, &rec, sizeof(rec));
    if (rc != LIB_OK) {
        book_adjust_available(bookId, +1);
        lib_set_error("Could not save the allocation; the copy was released "
                      "back to the shelf");
        return rc;
    }
    /* Audit log is auxiliary; a failure here does not invalidate the loan. */
    txn_log_append(&rec, TXN_EVENT_ISSUE, issueDate);
    lib_clear_error();

    strncpy(txnOut, txn, ISSUE_TXN_LEN - 1);
    txnOut[ISSUE_TXN_LEN - 1] = '\0';
    return LIB_OK;
}
