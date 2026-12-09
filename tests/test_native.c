/*
 * test_native.c  --  Executable test suite for the C library core.
 *
 * These tests call exactly the same API functions that the browser calls
 * (api_student_add, api_issue_student, api_return_book, ...), compiled
 * with the host C compiler against a scratch data directory.  That makes
 * the results meaningful for the WebAssembly build too: the business
 * logic and the file handling are identical, only the runtime changes.
 *
 * Run "make test" from the project root to build and execute the suite.
 */

#include "library.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Exported API (same signatures as the WebAssembly build). */
const char *api_init(void);
const char *api_set_today(const char *isoDate);
const char *api_student_add(const char *id, const char *name, const char *dept,
                            const char *year, const char *email,
                            const char *phone, const char *created);
const char *api_student_list(const char *query);
const char *api_student_get(const char *id);
const char *api_faculty_add(const char *id, const char *name, const char *dept,
                            const char *email, const char *phone,
                            const char *created);
const char *api_faculty_list(const char *query);
const char *api_book_add(const char *id, const char *isbn, const char *title,
                         const char *author, const char *category, int total,
                         const char *added);
const char *api_book_list(const char *query, const char *filter);
const char *api_book_get(const char *id);
const char *api_issue_student(const char *studentId, const char *bookId,
                              const char *date);
const char *api_issue_faculty(const char *facultyId, const char *bookId,
                              const char *date);
const char *api_return_book(const char *txn, const char *returnDate);
const char *api_transactions(const char *personType, const char *status,
                             const char *query, const char *fromDate,
                             const char *toDate);
const char *api_dashboard(void);
const char *api_report(const char *type);
const char *api_report_csv(const char *type);
const char *api_backup_export(void);
const char *api_backup_import(const char *text, const char *mode);
const char *api_settings_save(const char *name, int studentLoanDays,
                              int studentFinePerDay, int facultyLoanDays,
                              int facultyFinePerDay, int maxStudentBooks,
                              int maxFacultyBooks, const char *updated);
const char *api_db_info(void);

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
    char txnFirst[24] = "";
    char txnFaculty[24] = "";
    char txnLate[24] = "";
    char txnFive[24] = "";
    char due[24] = "";
    char *backup;
    char *corrupted;
    int value = 0;

    printf("== Library Management System - C core test suite ==\n\n");
    system("rm -rf ./test-data");

    /* Setup ------------------------------------------------------- */
    r = (char *)api_init();
    check(has(r, "\"persistence\""), "T00 initialise data directory and files");
    release(r);

    r = (char *)api_set_today("2026-03-10");
    check(has(r, "\"ok\":true"), "T00c set application date to 2026-03-10");
    release(r);

    /* 1. Student registration ------------------------------------- */
    r = (char *)api_student_add("S2024001", "Aarav Sharma", "Computer Science",
                                "2nd Year", "aarav@university.edu",
                                "9876543210", "2026-01-10");
    check(has(r, "\"ok\":true"), "T01 register a student");
    release(r);

    r = (char *)api_student_add("S2024001", "Duplicate Person", "Physics",
                                "1st Year", "dup@university.edu", "9812345670",
                                "2026-01-11");
    check(has(r, "\"ok\":false") && has(r, "already exists"),
          "T01b reject duplicate student ID");
    release(r);

    r = (char *)api_student_add("S2024003", "Bad Email", "Physics", "1st Year",
                                "not-an-email", "9812345671", "2026-01-11");
    check(has(r, "\"ok\":false"), "T01c reject invalid email address");
    release(r);

    r = (char *)api_student_add("S2024004", "Bad Phone", "Physics", "1st Year",
                                "ok@university.edu", "12ab", "2026-01-11");
    check(has(r, "\"ok\":false"), "T01d reject invalid phone number");
    release(r);

    r = (char *)api_student_add("S2024002", "Diya Patel", "Mathematics",
                                "3rd Year", "diya@university.edu",
                                "9823456781", "2026-02-02");
    check(has(r, "\"ok\":true"), "T01e register a second student");
    release(r);

    /* 2. Faculty registration ------------------------------------- */
    r = (char *)api_faculty_add("F1001", "Dr. Meera Iyer", "Physics",
                                "meera@university.edu", "9812345678",
                                "2026-01-05");
    check(has(r, "\"ok\":true"), "T02 register a faculty member");
    release(r);

    r = (char *)api_faculty_add("F1001", "Duplicate Faculty", "Physics",
                                "dup@university.edu", "9812345679",
                                "2026-01-05");
    check(has(r, "\"ok\":false"), "T02b reject duplicate faculty ID");
    release(r);

    /* 3. Book inventory ------------------------------------------- */
    r = (char *)api_book_add("B001", "9780131103627", "The C Programming Language",
                             "Brian Kernighan & Dennis Ritchie",
                             "Computer Science", 3, "2026-01-02");
    check(has(r, "\"ok\":true"), "T03 add a new book (3 copies)");
    release(r);

    r = (char *)api_book_add("B001", "9780131103627", "Duplicate Title",
                             "Someone", "Computer Science", 1, "2026-01-02");
    check(has(r, "\"ok\":false"), "T03b reject duplicate book ID");
    release(r);

    r = (char *)api_book_add("B002", "9780262033848", "Introduction to Algorithms",
                             "Cormen, Leiserson, Rivest, Stein",
                             "Computer Science", 1, "2026-01-03");
    check(has(r, "\"ok\":true"), "T03c add a single-copy book");
    release(r);

    r = (char *)api_book_add("B003", "9788173711466", "Operating System Concepts",
                             "Abraham Silberschatz", "Computer Science", 2,
                             "2026-01-04");
    check(has(r, "\"ok\":true"), "T03d add a second multi-copy book");
    release(r);

    r = (char *)api_book_add("B004", "9780070635463", "Data Structures",
                             "Seymour Lipschutz", "Computer Science", 2,
                             "2024-01-04");
    check(has(r, "\"ok\":true"), "T03e add a book for date-edge tests");
    release(r);

    r = (char *)api_book_add("B005", "9788120349391", "Digital Logic Design",
                             "M. Morris Mano", "Electronics", 1, "2026-02-01");
    check(has(r, "\"ok\":true"), "T03f add a book for borrowing-limit test");
    release(r);

    r = (char *)api_book_add("B006", "978-0-13-468599-1", "Clean Code",
                             "Robert C. Martin", "Software Engineering", 2,
                             "2026-02-05");
    check(has(r, "\"ok\":true"), "T03g ISBN with hyphens accepted");
    release(r);

    /* 4. Issue to a student --------------------------------------- */
    r = (char *)api_issue_student("S9999", "B001", "2026-01-10");
    check(has(r, "\"ok\":false") && has(r, "not registered"),
          "T05 reject issue to an unregistered student");
    release(r);

    r = (char *)api_issue_student("S2024001", "B999", "2026-01-10");
    check(has(r, "\"ok\":false"), "T05b reject issue of a nonexistent book");
    release(r);

    r = (char *)api_issue_student("S2024001", "B001", "2026-01-10");
    check(has(r, "\"ok\":true"), "T04 issue an available book to a student");
    get_string(r, "txn", txnFirst, sizeof(txnFirst));
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2026-01-31") == 0,
          "T04b due date is issue date + 21 days (2026-01-31)");
    check(has(r, "\"copiesAvailable\":2"), "T04c available copies decreased to 2");
    release(r);

    r = (char *)api_issue_student("S2024001", "B001", "2026-01-12");
    check(has(r, "\"ok\":false") && has(r, "active loan"),
          "T04d reject duplicate active allocation of the same book");
    release(r);

    /* 5. Issue to faculty ----------------------------------------- */
    r = (char *)api_issue_faculty("F1001", "B002", "2026-01-05");
    check(has(r, "\"ok\":true"), "T07 issue a book to faculty");
    get_string(r, "txn", txnFaculty, sizeof(txnFaculty));
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2026-03-06") == 0,
          "T07b faculty due date uses the 60 day faculty policy");
    release(r);

    /* 6. Unavailable book ----------------------------------------- */
    r = (char *)api_issue_student("S2024002", "B002", "2026-03-01");
    check(has(r, "\"ok\":false") && has(r, "no available copies"),
          "T06 reject issue when no copy is available");
    release(r);

    /* 8. Return on time ------------------------------------------- */
    r = (char *)api_book_get("B002");
    check(has(r, "\"available\":0"), "T06b single-copy book shows 0 available");
    release(r);

    r = (char *)api_return_book(txnFirst, "2026-01-31");
    check(has(r, "\"ok\":true"), "T08 return a student book on its due date");
    get_int(r, "overdueDays", &value);
    check(value == 0, "T08b overdue days is 0");
    get_int(r, "fine", &value);
    check(value == 0, "T08c fine is Rs.0 when returned on time");
    check(has(r, "\"copiesAvailable\":3"), "T08d available copies restored to 3");
    release(r);

    /* 12. Duplicate return ---------------------------------------- */
    r = (char *)api_return_book(txnFirst, "2026-02-05");
    check(has(r, "\"ok\":false") && has(r, "already returned"),
          "T12 reject returning the same transaction twice");
    release(r);

    r = (char *)api_book_get("B001");
    check(has(r, "\"available\":3"),
          "T12b double return did not inflate the inventory");
    release(r);

    /* 9. One day late --------------------------------------------- */
    r = (char *)api_issue_student("S2024001", "B001", "2026-02-01");
    get_string(r, "txn", txnLate, sizeof(txnLate));
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2026-02-22") == 0, "T09 due date crosses into February");
    release(r);

    r = (char *)api_return_book(txnLate, "2026-02-23");
    get_int(r, "overdueDays", &value);
    check(value == 1, "T09b one calendar day late");
    get_int(r, "fine", &value);
    check(value == 3, "T09c fine is Rs.3 for one overdue day");
    release(r);

    /* 10. Five days late ------------------------------------------ */
    r = (char *)api_issue_student("S2024001", "B003", "2026-03-01");
    get_string(r, "txn", txnFive, sizeof(txnFive));
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2026-03-22") == 0, "T10 due date is 2026-03-22");
    release(r);

    /* Move the application date past the return date: a return can only
     * be recorded for today or an earlier day. */
    r = (char *)api_set_today("2026-04-02");
    release(r);

    r = (char *)api_return_book(txnFive, "2026-03-27");
    get_int(r, "overdueDays", &value);
    check(value == 5, "T10b five calendar days late");
    get_int(r, "fine", &value);
    check(value == 15, "T10c fine is Rs.15 (5 days x Rs.3)");
    release(r);

    /* 11. Faculty return, no fine --------------------------------- */
    r = (char *)api_return_book(txnFaculty, "2026-04-01");
    check(has(r, "\"ok\":true"), "T11 return a faculty allocation");
    get_int(r, "overdueDays", &value);
    check(value == 26, "T11b faculty overdue days calculated (26)");
    get_int(r, "fine", &value);
    check(value == 0, "T11c faculty fine is Rs.0 under the default policy");
    release(r);

    /* 13. Inventory after returns --------------------------------- */
    r = (char *)api_book_get("B003");
    check(has(r, "\"available\":2"), "T13 inventory restored after returns");
    release(r);

    r = (char *)api_report("inventory");
    check(has(r, "\"rowCount\":6"), "T13b inventory report lists every title");
    release(r);

    r = (char *)api_report_csv("inventory");
    check(has(r, "Book ID,ISBN,Title"), "T13c CSV export has a header row");
    release(r);

    /* Date edge cases: leap year and month boundaries -------------- */
    r = (char *)api_issue_student("S2024002", "B004", "2024-02-20");
    check(has(r, "\"ok\":true"), "T16a issue a book in a leap year");
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2024-03-12") == 0,
          "T16b leap year: 2024-02-20 + 21 days = 2024-03-12");
    get_string(r, "txn", txnFirst, sizeof(txnFirst));
    release(r);

    r = (char *)api_return_book(txnFirst, "2024-02-22");
    get_int(r, "fine", &value);
    check(value == 0, "T16c early return before a leap-year due date is free");
    release(r);

    r = (char *)api_issue_student("S2024002", "B004", "2023-01-25");
    get_string(r, "dueDate", due, sizeof(due));
    check(strcmp(due, "2023-02-15") == 0,
          "T16d month boundary: 2023-01-25 + 21 days = 2023-02-15");
    get_string(r, "txn", txnFive, sizeof(txnFive));
    release(r);

    r = (char *)api_return_book(txnFive, "2023-02-16");
    get_int(r, "fine", &value);
    check(value == 3, "T16e one day late across a month boundary = Rs.3");
    release(r);

    /* Borrowing limit -------------------------------------------- */
    r = (char *)api_issue_student("S2024002", "B001", "2026-03-05");
    check(has(r, "\"ok\":true"), "T17a second active loan");
    release(r);
    r = (char *)api_issue_student("S2024002", "B003", "2026-03-05");
    check(has(r, "\"ok\":true"), "T17b second active loan");
    release(r);
    r = (char *)api_issue_student("S2024002", "B006", "2026-03-05");
    check(has(r, "\"ok\":true"), "T17c third active loan (at the limit)");
    release(r);
    r = (char *)api_issue_student("S2024002", "B005", "2026-03-05");
    check(has(r, "\"ok\":false") && has(r, "limit"),
          "T17d borrowing limit of 3 books enforced");
    release(r);

    /* Overdue filter --------------------------------------------- */
    r = (char *)api_transactions("student", "overdue", "", "", "");
    check(has(r, "\"ok\":true"), "T18 overdue transaction filter runs");
    release(r);

    r = (char *)api_settings_save("Library Management System", 21, 3, 60, 0,
                                  3, 6, "2026-03-10");
    check(has(r, "\"ok\":true"), "T18b policy settings saved");
    release(r);

    r = (char *)api_settings_save("X", 21, 3, 60, 0, 3, 6, "2026-03-10");
    check(has(r, "\"ok\":false"), "T18c invalid settings rejected");
    release(r);

    /* Dashboard -------------------------------------------------- */
    r = (char *)api_dashboard();
    check(has(r, "\"students\":2"), "T18d dashboard counts registered students");
    check(has(r, "\"consistent\":true"), "T18e inventory and loans agree");
    check(has(r, "\"titles\":6"), "T18f dashboard counts book titles");
    release(r);

    /* 14. Persistence across a reload ---------------------------- */
    r = (char *)api_init();
    release(r);
    r = (char *)api_student_get("S2024001");
    check(has(r, "Aarav Sharma"), "T14 records persist after re-initialisation");
    release(r);

    r = (char *)api_student_list("");
    check(has(r, "\"ok\":true") && has(r, "Diya Patel"),
          "T14b student listing reloads from disk");
    release(r);

    r = (char *)api_db_info();
    check(has(r, "students.dat"), "T14c file information available for backup page");
    release(r);

    /* Search ----------------------------------------------------- */
    r = (char *)api_book_list("Ritchie", "all");
    check(has(r, "The C Programming Language"), "T19 search books by author");
    release(r);

    r = (char *)api_book_list("", "available");
    check(has(r, "\"ok\":true"), "T19b available-books filter");
    release(r);

    r = (char *)api_faculty_list("Meera");
    check(has(r, "Dr. Meera Iyer"), "T19c search faculty by name");
    release(r);

    /* 15. Backup export and restore ------------------------------ */
    backup = (char *)api_backup_export();
    check(has(backup, "LMS-BACKUP|1"), "T15a backup export has a valid header");
    check(has(backup, "STU|S2024001|Aarav Sharma"),
          "T15b backup contains student records");
    check(has(backup, "ISS|TXN-"), "T15c backup contains allocations");
    check(has(backup, "END"), "T15d backup ends with the END marker");

    r = (char *)api_backup_import(backup, "");
    check(has(r, "\"ok\":false"), "T15e restore without confirmation is refused");
    release(r);

    r = (char *)api_backup_import(backup, "replace");
    check(has(r, "\"ok\":true"), "T15f backup restored with confirmation");
    check(has(r, "\"students\":2"), "T15g restored student count reported");
    release(r);

    r = (char *)api_student_list("");
    check(has(r, "Aarav Sharma") && has(r, "Diya Patel"),
          "T15h records present after restore");
    release(r);

    r = (char *)api_book_get("B002");
    check(has(r, "\"available\":1"),
          "T15i inventory consistent after restore");
    release(r);

    r = (char *)api_backup_import("this is not a backup", "replace");
    check(has(r, "\"ok\":false") && has(r, "not a library backup"),
          "T15j invalid backup rejected");
    release(r);

    corrupted = (char *)malloc(strlen(backup) + 8);
    strcpy(corrupted, backup);
    {
        char *p = strstr(corrupted, "LMS-BACKUP|1");
        if (p) {
            p[11] = '7';   /* wrong version */
        }
    }
    r = (char *)api_backup_import(corrupted, "replace");
    check(has(r, "\"ok\":false"), "T15k corrupted backup header rejected");
    release(r);
    free(corrupted);

    /* Broken cross-reference must be rejected. */
    corrupted = (char *)malloc(strlen(backup) + 8);
    strcpy(corrupted, backup);
    {
        char *p = strstr(corrupted, "ISS|TXN-");
        if (p) {
            char *id = strchr(p, '|');
            if (id) {
                id = strchr(id + 1, '|');   /* personType */
                if (id) {
                    id = strchr(id + 1, '|'); /* personId starts */
                    if (id) {
                        memcpy(id + 1, "ZZZZ", 4); /* unknown student */
                    }
                }
            }
        }
    }
    r = (char *)api_backup_import(corrupted, "replace");
    check(has(r, "\"ok\":false"), "T15l backup with unknown student rejected");
    release(r);
    free(corrupted);

    r = (char *)api_student_list("");
    check(has(r, "Aarav Sharma"),
          "T15m a rejected restore leaves existing data intact");
    release(r);

    free(backup);

    printf("\n%d checks, %d failures\n", g_checks, g_failures);
    if (g_failures == 0) {
        printf("ALL TESTS PASSED\n");
    }
    return g_failures == 0 ? 0 : 1;
}
