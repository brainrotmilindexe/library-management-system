/*
 * test_audit.c  --  Extra regression tests added during the project audit.
 *
 * These cover the boundary cases the main suite does not reach:
 * duplicate ISBN detection during an edit, future and pre-issue return
 * dates, copy reduction below the number on loan, unknown report names,
 * and a corrupted data file.  Same API and same file handling as the
 * browser build; run with: make test-audit
 */

#include "library.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *api_init(void);
const char *api_set_today(const char *isoDate);
const char *api_student_add(const char *id, const char *name, const char *dept,
                            const char *year, const char *email,
                            const char *phone, const char *created);
const char *api_student_list(const char *query);
const char *api_book_add(const char *id, const char *isbn, const char *title,
                         const char *author, const char *category, int total,
                         const char *added);
const char *api_book_update(const char *id, const char *isbn, const char *title,
                            const char *author, const char *category,
                            int totalCopies);
const char *api_book_get(const char *id);
const char *api_issue_student(const char *studentId, const char *bookId,
                              const char *date);
const char *api_issue_active(const char *personType, const char *personId);
const char *api_return_book(const char *txn, const char *returnDate);
const char *api_report(const char *type);

static int g_checks = 0;
static int g_failures = 0;

static void check(int condition, const char *label)
{
    ++g_checks;
    if (condition) {
        printf("  PASS  %s\n", label);
    } else {
        ++g_failures;
        printf("  FAIL  %s\n", label);
    }
}

static int has(const char *json, const char *needle)
{
    return (json && strstr(json, needle)) ? 1 : 0;
}

static int get_string(const char *json, const char *key, char *out, size_t n)
{
    char pattern[64];
    const char *start;
    const char *end;
    size_t len;

    out[0] = '\0';
    if (!json) {
        return 0;
    }
    snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    start = strstr(json, pattern);
    if (!start) {
        return 0;
    }
    start += strlen(pattern);
    end = strchr(start, '"');
    if (!end) {
        return 0;
    }
    len = (size_t)(end - start);
    if (len >= n) {
        return 0;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    return 1;
}

static int get_int(const char *json, const char *key, int *out)
{
    char pattern[64];
    const char *start;

    if (!json) {
        return 0;
    }
    snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    start = strstr(json, pattern);
    if (!start) {
        return 0;
    }
    *out = atoi(start + strlen(pattern));
    return 1;
}

static void release(const char *s)
{
    free((void *)s);
}

int main(void)
{
    char *r;
    char txn[24] = "";
    char txn2[24] = "";
    int value = 0;
    FILE *f;

    printf("== Library Management System - audit regression tests ==\n\n");
    system("rm -rf ./audit-data");

    r = (char *)api_init();
    check(has(r, "\"ok\":true") || has(r, "\"version\""), "A00 initialise data files");
    release(r);

    r = (char *)api_set_today("2026-03-10");
    release(r);

    /* Empty database: every read must still answer cleanly. */
    r = (char *)api_student_list("");
    check(has(r, "\"ok\":true") && has(r, "\"data\":[]"),
          "A00b empty student file lists as an empty array");
    release(r);
    r = (char *)api_report("inventory");
    check(has(r, "\"rowCount\":0"), "A00c inventory report on an empty library");
    release(r);

    r = (char *)api_student_add("S1", "Test Reader", "Computer Science",
                                "2nd Year", "reader@library.edu",
                                "9876543210", "2026-01-01");
    check(has(r, "\"ok\":false"), "A01 short student ID rejected by C validation");
    release(r);

    r = (char *)api_student_add("S1001", "Test Reader", "Computer Science",
                                "2nd Year", "reader@library.edu",
                                "9876543210", "2026-01-01");
    check(has(r, "\"ok\":true"), "A01b register a student");
    release(r);

    r = (char *)api_book_add("B001", "9780131103627", "Book One", "Author One",
                             "Programming", 2, "2026-01-01");
    check(has(r, "\"ok\":true"), "A02 add Book One (2 copies)");
    release(r);

    r = (char *)api_book_add("B002", "9780262033848", "Book Two", "Author Two",
                             "Programming", 1, "2026-01-01");
    check(has(r, "\"ok\":true"), "A02b add Book Two (1 copy)");
    release(r);

    /* Editing a record to another title's ISBN must be refused. */
    r = (char *)api_book_update("B001", "9780262033848", "Book One", "Author One",
                                "Programming", 2);
    check(has(r, "\"ok\":false"), "A03 book edit cannot reuse another title's ISBN");
    release(r);

    /* The record is unchanged after the refused edit. */
    r = (char *)api_book_get("B001");
    check(has(r, "9780131103627"), "A03b refused edit left the record intact");
    release(r);

    r = (char *)api_issue_student("S1001", "B001", "2026-03-01");
    check(has(r, "\"ok\":true"), "A04 issue Book One");
    get_string(r, "txn", txn, sizeof(txn));
    release(r);

    /* 2026-03-01 + 21 days = 2026-03-22, so this is one day late.
     * Advance the application date first: a return cannot be dated in
     * the future. */
    r = (char *)api_set_today("2026-03-25");
    release(r);
    r = (char *)api_return_book(txn, "2026-03-23");
    check(has(r, "\"ok\":true"), "A05 return after the due date is accepted");
    get_int(r, "fine", &value);
    check(value == 3, "A05b one day late costs Rs.3");
    release(r);

    /* A return date in the future must not be recorded as history. */
    r = (char *)api_issue_student("S1001", "B001", "2026-03-05");
    get_string(r, "txn", txn2, sizeof(txn2));
    release(r);
    r = (char *)api_return_book(txn2, "2026-04-30");
    check(has(r, "\"ok\":false"), "A06 return date in the future rejected");
    release(r);

    r = (char *)api_return_book(txn2, "2026-03-01");
    check(has(r, "\"ok\":false"), "A06b return date before the issue date rejected");
    release(r);

    r = (char *)api_return_book(txn2, "2026-03-05");
    check(has(r, "\"ok\":true"), "A06c valid return still works");
    release(r);

    r = (char *)api_return_book(txn2, "2026-03-06");
    check(has(r, "\"ok\":false"), "A07 second return of the same loan rejected");
    release(r);

    /* Book Two is a single copy: once issued it must report as unavailable. */
    r = (char *)api_issue_student("S1001", "B002", "2026-03-06");
    check(has(r, "\"ok\":true"), "A08 issue the single copy");
    get_string(r, "txn", txn, sizeof(txn));
    release(r);

    r = (char *)api_issue_student("S1001", "B002", "2026-03-07");
    check(has(r, "\"ok\":false") &&
              (has(r, "active loan") || has(r, "no available copies")),
          "A08b a title with one copy cannot be issued twice");
    release(r);

    /* Copies on loan cannot be removed from the inventory. */
    r = (char *)api_book_update("B001", "9780131103627", "Book One", "Author One",
                                "Programming", 0);
    check(has(r, "\"ok\":false"), "A09 total copies below 1 rejected");
    release(r);

    r = (char *)api_student_add("S1002", "Second Reader", "Physics",
                                "1st Year", "second@library.edu",
                                "9876543211", "2026-01-02");
    release(r);

    /* Two copies on loan, then try to own only one. */
    r = (char *)api_issue_student("S1001", "B001", "2026-03-07");
    get_string(r, "txn", txn2, sizeof(txn2));
    release(r);
    r = (char *)api_issue_student("S1002", "B001", "2026-03-07");
    release(r);
    r = (char *)api_book_update("B001", "9780131103627", "Book One", "Author One",
                                "Programming", 1);
    check(has(r, "\"ok\":false") && has(r, "issued"),
          "A09b cannot reduce copies below the number on loan");
    release(r);

    r = (char *)api_book_get("B001");
    get_int(r, "available", &value);
    check(value == 0, "A09c availability unchanged after the refused edit");
    release(r);

    r = (char *)api_issue_active("visitor", "S1001");
    check(has(r, "\"ok\":false"), "A10 unknown borrower type rejected");
    release(r);

    r = (char *)api_issue_student("S1001", "B999", "2026-03-07");
    check(has(r, "\"ok\":false"), "A10b unknown book ID rejected");
    release(r);

    r = (char *)api_report("no-such-report");
    check(has(r, "\"ok\":false"), "A11 unknown report name rejected");
    release(r);

    /* A damaged header must be reported, not read as records. */
    f = fopen(LIB_DATA_DIR "/books.dat", "wb");
    if (f) {
        fputs("this is not a library file", f);
        fclose(f);
    }
    r = (char *)api_book_get("B001");
    check(has(r, "\"ok\":false"), "A12 corrupted data file reported as an error");
    release(r);

    system("rm -rf ./audit-data");
    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    if (g_failures == 0) {
        printf("ALL AUDIT TESTS PASSED\n");
    }
    return g_failures == 0 ? 0 : 1;
}
