/*
 * returns.c  --  Book return, overdue calculation and fines.
 *
 * Fine policy (students): Rs.3 for every overdue CALENDAR day.
 *   fine = max(0, returnDate - dueDate) * finePerDay
 * Returning on or before the due date is always Rs.0; one day late is
 * Rs.3; five days late is Rs.15.
 *
 * Faculty use their own separately configurable policy (default: no
 * fine, 60 day loan), because the assignment does not specify one.
 *
 * A transaction can be returned exactly once: an already returned
 * record is rejected with LIB_ERR_STATE, and the inventory is restored
 * only on the successful transition, so a double return cannot inflate
 * the available copy count.
 */

#include "issue.h"
#include "books.h"
#include "date_utils.h"

int return_book(const char *txn, const char *returnDate, IssueView *out,
                int *overdueDays, int *fine)
{
    Issue *list;
    Issue rec;
    Book book;
    Settings settings;
    Date returned;
    Date due;
    Date issued;
    int n = 0;
    int index = -1;
    int i;
    int late = 0;
    int finePerDay = 0;
    int fineValue = 0;
    int rc;

    if (!txn || !returnDate) {
        lib_set_error("Transaction ID and return date are required");
        return LIB_ERR_INVALID;
    }
    if (date_parse(returnDate, &returned) != LIB_OK) {
        lib_set_error("Return date '%s' is not a valid calendar date",
                      returnDate);
        return LIB_ERR_INVALID;
    }

    list = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while loading allocations");
        return LIB_ERR_MEMORY;
    }
    n = issue_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return n;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].txn, txn) == 0) {
            index = i;
            rec = list[i];
            break;
        }
    }
    free(list);

    if (index < 0) {
        lib_set_error("Transaction '%s' does not exist", txn);
        return LIB_ERR_NOT_FOUND;
    }
    if (rec.status != ISSUE_ACTIVE) {
        lib_set_error("Transaction '%s' was already returned on %s",
                      rec.txn, rec.returnDate[0] ? rec.returnDate : "an earlier date");
        return LIB_ERR_STATE;
    }
    if (date_parse(rec.issueDate, &issued) != LIB_OK ||
        date_parse(rec.dueDate, &due) != LIB_OK) {
        lib_set_error("The stored dates for transaction %s are invalid", txn);
        return LIB_ERR_CORRUPT;
    }
    if (date_compare(returned, issued) < 0) {
        lib_set_error("Return date cannot be before the issue date (%s)",
                      rec.issueDate);
        return LIB_ERR_INVALID;
    }
    /* A book cannot come back tomorrow: a future date would record the
     * return before it happened and count days that have not passed. */
    {
        Date today;
        if (date_today(&today) == LIB_OK && date_compare(returned, today) > 0) {
            lib_set_error("Return date cannot be in the future");
            return LIB_ERR_INVALID;
        }
    }

    late = date_diff_days(returned, due);
    if (late < 0) {
        late = 0;
    }

    rc = settings_load(&settings);
    if (rc != LIB_OK) {
        return rc;
    }
    if (strcmp(rec.personType, "faculty") == 0) {
        finePerDay = settings.facultyFinePerDay;
    } else {
        finePerDay = settings.studentFinePerDay;
    }
    fineValue = late * finePerDay;

    /* The book must still exist before the return is recorded. */
    rc = book_find(rec.bookId, &book);
    if (rc != LIB_OK) {
        lib_set_error("Cannot return '%s': the book is missing from the "
                      "inventory", rec.bookId);
        return LIB_ERR_NOT_FOUND;
    }

    /* Copy goes back on the shelf first ... */
    rc = book_adjust_available(rec.bookId, +1);
    if (rc != LIB_OK) {
        return rc;
    }
    /* ... then the allocation is closed. Undo the shelf change if the
     * update cannot be persisted. */
    rec.status = ISSUE_RETURNED;
    strncpy(rec.returnDate, returnDate, sizeof(rec.returnDate) - 1);
    rec.returnDate[sizeof(rec.returnDate) - 1] = '\0';
    rec.fine = fineValue;

    rc = file_update_record(PATH_ISSUES, MAGIC_ISSUE, index, &rec, sizeof(rec));
    if (rc != LIB_OK) {
        book_adjust_available(rec.bookId, -1);
        lib_set_error("Could not save the return; the copy was taken back "
                      "off the shelf to keep inventory consistent");
        return rc;
    }
    txn_log_append(&rec, TXN_EVENT_RETURN, returnDate);
    lib_clear_error();

    if (out) {
        issue_build_view(&rec, out);
    }
    if (overdueDays) {
        *overdueDays = late;
    }
    if (fine) {
        *fine = fineValue;
    }
    return LIB_OK;
}
