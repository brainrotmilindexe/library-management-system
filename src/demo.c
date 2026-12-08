/*
 * demo.c  --  First-run demo data for the library.
 *
 * Every record below is created by calling the same functions the UI
 * calls.  That means IDs are uniqueness-checked, books start with all
 * copies available, issue_create() applies the configured loan period
 * and borrowing limits, and return_book() calculates the fine from the
 * calendar.  No record is written directly to a .dat file here.
 */

#include "demo.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "issue.h"
#include "date_utils.h"

#include <stdio.h>
#include <string.h>

static int add_student(const char *id, const char *name, const char *dept,
                       const char *year, const char *email, const char *phone,
                       const char *created)
{
    Student s;

    memset(&s, 0, sizeof(s));
    snprintf(s.id, sizeof(s.id), "%s", id);
    snprintf(s.name, sizeof(s.name), "%s", name);
    snprintf(s.dept, sizeof(s.dept), "%s", dept);
    snprintf(s.year, sizeof(s.year), "%s", year);
    snprintf(s.email, sizeof(s.email), "%s", email);
    snprintf(s.phone, sizeof(s.phone), "%s", phone);
    snprintf(s.created, sizeof(s.created), "%s", created);
    return student_add(&s);
}

static int add_faculty(const char *id, const char *name, const char *dept,
                       const char *email, const char *phone, const char *created)
{
    Faculty f;

    memset(&f, 0, sizeof(f));
    snprintf(f.id, sizeof(f.id), "%s", id);
    snprintf(f.name, sizeof(f.name), "%s", name);
    snprintf(f.dept, sizeof(f.dept), "%s", dept);
    snprintf(f.email, sizeof(f.email), "%s", email);
    snprintf(f.phone, sizeof(f.phone), "%s", phone);
    snprintf(f.created, sizeof(f.created), "%s", created);
    return faculty_add(&f);
}

static int add_book(const char *id, const char *isbn, const char *title,
                    const char *author, const char *category, int total,
                    const char *added)
{
    Book b;

    memset(&b, 0, sizeof(b));
    snprintf(b.id, sizeof(b.id), "%s", id);
    snprintf(b.isbn, sizeof(b.isbn), "%s", isbn);
    snprintf(b.title, sizeof(b.title), "%s", title);
    snprintf(b.author, sizeof(b.author), "%s", author);
    snprintf(b.category, sizeof(b.category), "%s", category);
    b.total = total;
    b.available = total;          /* book_add() also sets this */
    snprintf(b.added, sizeof(b.added), "%s", added);
    return book_add(&b);
}

/* Format "today + offset days" as YYYY-MM-DD. */
static int offset_date(int offset, char *out, size_t outSize)
{
    Date today;
    Date shifted;

    if (date_today(&today) != LIB_OK) {
        lib_set_error("The system date is not usable for demo data");
        return LIB_ERR_INVALID;
    }
    if (date_add_days(today, offset, &shifted) != LIB_OK) {
        lib_set_error("Could not calculate a demo loan date");
        return LIB_ERR_INVALID;
    }
    return date_format(shifted, out, outSize);
}

/*
 * Create one loan.  When returnedOffset is 0 the loan stays active;
 * otherwise it is returned on that day and the fine is calculated by
 * return_book() from the configured per-day rate.
 */
static int add_loan(const char *personType, const char *personId,
                    const char *bookId, int issueOffset, int returnOffset)
{
    char issueDate[DATE_STR_LEN];
    char returnDate[DATE_STR_LEN];
    char txn[ISSUE_TXN_LEN];
    IssueView view;
    int overdueDays = 0;
    int fine = 0;
    int rc;

    if (offset_date(issueOffset, issueDate, sizeof(issueDate)) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    rc = issue_create(personType, personId, bookId, issueDate, txn);
    if (rc != LIB_OK) {
        return rc;
    }
    if (returnOffset == 0) {
        return LIB_OK;
    }
    if (offset_date(returnOffset, returnDate, sizeof(returnDate)) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    rc = return_book(txn, returnDate, &view, &overdueDays, &fine);
    if (rc != LIB_OK) {
        return rc;
    }
    return LIB_OK;
}

int demo_seed_if_empty(int *seeded)
{
    int issues;
    int rc;

    if (!seeded) {
        return LIB_ERR_INVALID;
    }
    *seeded = 0;

    issues = file_record_count(PATH_ISSUES, MAGIC_ISSUE, sizeof(Issue));
    if (issues < 0) {
        return issues;
    }
    /* Never mix demo data into an existing installation or a restored
     * backup.  One record of any kind means this is not a fresh start. */
    if (student_count() > 0 || faculty_count() > 0 || book_count() > 0 ||
        issues > 0) {
        lib_clear_error();
        return LIB_OK;
    }

    /* -- Students ------------------------------------------------------ */
    rc = add_student("S2023001", "Aarav Sharma", "Computer Science", "3rd Year",
                     "aarav.sharma@meridian.edu", "9812345670", "2023-07-15");
    if (rc == LIB_OK)
        rc = add_student("S2023002", "Diya Patel", "Electronics & Communication",
                         "3rd Year", "diya.patel@meridian.edu", "9823456781",
                         "2023-07-15");
    if (rc == LIB_OK)
        rc = add_student("S2023003", "Rohan Verma", "Mechanical Engineering",
                         "2nd Year", "rohan.verma@meridian.edu", "9834567892",
                         "2024-07-20");
    if (rc == LIB_OK)
        rc = add_student("S2023004", "Ananya Rao", "Computer Science", "2nd Year",
                         "ananya.rao@meridian.edu", "9845678903", "2024-07-20");
    if (rc == LIB_OK)
        rc = add_student("S2023005", "Kabir Singh", "Civil Engineering",
                         "4th Year", "kabir.singh@meridian.edu", "9856789014",
                         "2022-08-01");
    if (rc == LIB_OK)
        rc = add_student("S2023006", "Meera Nair", "Information Technology",
                         "1st Year", "meera.nair@meridian.edu", "9867890125",
                         "2025-07-28");
    if (rc == LIB_OK)
        rc = add_student("S2023007", "Arjun Mehta", "Electrical Engineering",
                         "2nd Year", "arjun.mehta@meridian.edu", "9878901236",
                         "2024-07-20");
    if (rc == LIB_OK)
        rc = add_student("S2023008", "Ishita Banerjee", "Biotechnology",
                         "1st Year", "ishita.banerjee@meridian.edu", "9889012347",
                         "2025-07-28");
    if (rc != LIB_OK) {
        return rc;
    }

    /* -- Faculty ------------------------------------------------------- */
    rc = add_faculty("F1001", "Dr. Meera Iyer", "Computer Science",
                     "meera.iyer@meridian.edu", "9901234567", "2018-06-11");
    if (rc == LIB_OK)
        rc = add_faculty("F1002", "Dr. Sanjay Kulkarni", "Mechanical Engineering",
                         "sanjay.kulkarni@meridian.edu", "9912345678",
                         "2016-01-09");
    if (rc == LIB_OK)
        rc = add_faculty("F1003", "Prof. Nandini Desai", "Information Technology",
                         "nandini.desai@meridian.edu", "9923456789",
                         "2019-03-04");
    if (rc == LIB_OK)
        rc = add_faculty("F1004", "Dr. Vikram Bose", "Physics",
                         "vikram.bose@meridian.edu", "9934567890", "2012-08-22");
    if (rc != LIB_OK) {
        return rc;
    }

    /* -- Books --------------------------------------------------------- */
    rc = add_book("B001", "9780131103627", "The C Programming Language",
                  "Brian W. Kernighan & Dennis M. Ritchie", "Programming", 4,
                  "2021-06-01");
    if (rc == LIB_OK)
        rc = add_book("B002", "9788183331630", "Let Us C", "Yashavant Kanetkar",
                      "Programming", 6, "2021-06-01");
    if (rc == LIB_OK)
        rc = add_book("B003", "9780198099307", "Data Structures Using C",
                      "Reema Thareja", "Programming", 3, "2021-06-01");
    if (rc == LIB_OK)
        rc = add_book("B004", "9780262046305", "Introduction to Algorithms",
                      "Thomas H. Cormen", "Computer Science", 2, "2021-11-12");
    if (rc == LIB_OK)
        rc = add_book("B005", "9781118063330", "Operating System Concepts",
                      "Abraham Silberschatz", "Computer Science", 3,
                      "2021-11-12");
    if (rc == LIB_OK)
        rc = add_book("B006", "9780132126953", "Computer Networks",
                      "Andrew S. Tanenbaum", "Networking", 3, "2022-01-18");
    if (rc == LIB_OK)
        rc = add_book("B007", "9780073523323", "Database System Concepts",
                      "Henry F. Korth", "Databases", 2, "2022-01-18");
    if (rc == LIB_OK)
        rc = add_book("B008", "9780132350884", "Clean Code",
                      "Robert C. Martin", "Software Engineering", 4,
                      "2022-03-07");
    if (rc == LIB_OK)
        rc = add_book("B009", "9780201616224", "The Pragmatic Programmer",
                      "Andrew Hunt & David Thomas", "Software Engineering", 2,
                      "2022-03-07");
    if (rc == LIB_OK)
        rc = add_book("B010", "9780073383095",
                      "Discrete Mathematics and Its Applications",
                      "Kenneth H. Rosen", "Mathematics", 3, "2022-07-25");
    if (rc == LIB_OK)
        rc = add_book("B011", "9781118885840", "Engineering Mechanics: Dynamics",
                      "J. L. Meriam & L. G. Kraige", "Mechanical", 2,
                      "2023-01-16");
    if (rc == LIB_OK)
        rc = add_book("B012", "9781118230718", "Fundamentals of Physics",
                      "David Halliday & Robert Resnick", "Physics", 3,
                      "2023-01-16");
    if (rc != LIB_OK) {
        return rc;
    }

    /* -- A few loans --------------------------------------------------- *
     * Offsets are relative to today so the dashboard always shows a live
     * overdue loan, loans still within their period, and two completed
     * returns (one late with a fine, one on time for faculty).          */
    rc = add_loan("student", "S2023001", "B001", -32, 0);   /* overdue    */
    if (rc == LIB_OK)
        rc = add_loan("student", "S2023002", "B002", -5, 0); /* on time   */
    if (rc == LIB_OK)
        rc = add_loan("faculty", "F1001", "B005", -15, 0);   /* on time   */
    if (rc == LIB_OK)
        rc = add_loan("student", "S2023003", "B004", -40, -9); /* ₹30 fine */
    if (rc == LIB_OK)
        rc = add_loan("faculty", "F1002", "B003", -30, -4);  /* no fine   */
    if (rc != LIB_OK) {
        return rc;
    }

    *seeded = 1;
    lib_clear_error();
    return LIB_OK;
}
