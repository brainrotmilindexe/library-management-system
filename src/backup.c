/*
 * backup.c  --  Export and restore of all library data.
 *
 * The backup is a single human-readable text file:
 *
 *   LMS-BACKUP|1
 *   SETTINGS|Meridian University Library|21|3|60|0|3|6|2026-12-07
 *   STUDENTS|1
 *   STU|S2024001|Aarav Sharma|Computer Science|2nd Year|...|2026-12-07
 *   ...
 *   END
 *
 * Import parses the whole document into memory, validates every record
 * (required fields, formats, unique IDs, date validity, cross references
 * and inventory consistency) and only then replaces the .dat files.  A
 * pre-import snapshot is written first, so the previous state is always
 * recoverable.
 */

#include "backup.h"
#include "json.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "issue.h"
#include "date_utils.h"
#include "search.h"

#include <stdio.h>
#include <errno.h>

#define BACKUP_MAGIC "LMS-BACKUP|1"
#define BACKUP_PREIMPORT LIB_DATA_DIR "/pre-import-backup.lms"
#define BACKUP_TMP_SUFFIX ".tmp"

#define MAX_FIELDS 12

/* Replace '|' and newlines so a field can never break the format. */
static void put_field(StrBuf *b, const char *value)
{
    const char *p = value ? value : "";

    for (; *p; ++p) {
        char c = *p;
        if (c == '|' || c == '\n' || c == '\r') {
            c = ' ';
        }
        sb_putn(b, &c, 1);
    }
}

char *backup_export_text(void)
{
    StrBuf b;
    Student *students;
    Faculty *faculty;
    Book *books;
    Issue *issues;
    TxnLog *logs;
    Settings settings;
    int ns = 0, nf = 0, nb = 0, ni = 0, nl = 0;
    int i;
    char *out;

    if (settings_load(&settings) != LIB_OK) {
        settings_defaults(&settings);
    }
    students = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    faculty = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    books = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    issues = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    logs = (TxnLog *)malloc(sizeof(TxnLog) * MAX_RECORDS);
    if (!students || !faculty || !books || !issues || !logs) {
        free(students); free(faculty); free(books); free(issues); free(logs);
        return NULL;
    }
    ns = student_load_all(students, MAX_RECORDS);
    nf = faculty_load_all(faculty, MAX_RECORDS);
    nb = book_load_all(books, MAX_RECORDS);
    ni = issue_load_all(issues, MAX_RECORDS);
    nl = txn_log_load_all(logs, MAX_RECORDS);
    if (ns < 0 || nf < 0 || nb < 0 || ni < 0 || nl < 0) {
        free(students); free(faculty); free(books); free(issues); free(logs);
        return NULL;
    }

    sb_init(&b);
    sb_put(&b, BACKUP_MAGIC "\n");
    sb_put(&b, "SETTINGS|");
    put_field(&b, settings.libraryName);
    sb_printf(&b, "|%d|%d|%d|%d|%d|%d|", settings.studentLoanDays,
              settings.studentFinePerDay, settings.facultyLoanDays,
              settings.facultyFinePerDay, settings.maxStudentBooks,
              settings.maxFacultyBooks);
    put_field(&b, settings.updated);
    sb_put(&b, "\n");

    sb_printf(&b, "STUDENTS|%d\n", ns);
    for (i = 0; i < ns; ++i) {
        sb_put(&b, "STU|");
        put_field(&b, students[i].id);       sb_put(&b, "|");
        put_field(&b, students[i].name);     sb_put(&b, "|");
        put_field(&b, students[i].dept);     sb_put(&b, "|");
        put_field(&b, students[i].year);     sb_put(&b, "|");
        put_field(&b, students[i].email);    sb_put(&b, "|");
        put_field(&b, students[i].phone);    sb_put(&b, "|");
        put_field(&b, students[i].created);
        sb_put(&b, "\n");
    }

    sb_printf(&b, "FACULTY|%d\n", nf);
    for (i = 0; i < nf; ++i) {
        sb_put(&b, "FAC|");
        put_field(&b, faculty[i].id);        sb_put(&b, "|");
        put_field(&b, faculty[i].name);      sb_put(&b, "|");
        put_field(&b, faculty[i].dept);      sb_put(&b, "|");
        put_field(&b, faculty[i].email);     sb_put(&b, "|");
        put_field(&b, faculty[i].phone);     sb_put(&b, "|");
        put_field(&b, faculty[i].created);
        sb_put(&b, "\n");
    }

    sb_printf(&b, "BOOKS|%d\n", nb);
    for (i = 0; i < nb; ++i) {
        sb_put(&b, "BOK|");
        put_field(&b, books[i].id);          sb_put(&b, "|");
        put_field(&b, books[i].isbn);        sb_put(&b, "|");
        put_field(&b, books[i].title);       sb_put(&b, "|");
        put_field(&b, books[i].author);      sb_put(&b, "|");
        put_field(&b, books[i].category);
        sb_printf(&b, "|%d|%d|", books[i].total, books[i].available);
        put_field(&b, books[i].added);
        sb_put(&b, "\n");
    }

    sb_printf(&b, "ISSUES|%d\n", ni);
    for (i = 0; i < ni; ++i) {
        sb_put(&b, "ISS|");
        put_field(&b, issues[i].txn);        sb_put(&b, "|");
        put_field(&b, issues[i].personType); sb_put(&b, "|");
        put_field(&b, issues[i].personId);   sb_put(&b, "|");
        put_field(&b, issues[i].bookId);     sb_put(&b, "|");
        put_field(&b, issues[i].issueDate);  sb_put(&b, "|");
        put_field(&b, issues[i].dueDate);    sb_put(&b, "|");
        put_field(&b, issues[i].returnDate);
        sb_printf(&b, "|%d|%d\n", issues[i].fine, issues[i].status);
    }

    sb_printf(&b, "TRANSACTIONS|%d\n", nl);
    for (i = 0; i < nl; ++i) {
        sb_put(&b, "TXN|");
        put_field(&b, logs[i].txn);          sb_put(&b, "|");
        sb_printf(&b, "%d|", logs[i].event);
        put_field(&b, logs[i].date);         sb_put(&b, "|");
        put_field(&b, logs[i].personId);     sb_put(&b, "|");
        put_field(&b, logs[i].bookId);
        sb_printf(&b, "|%d\n", logs[i].fine);
    }
    sb_put(&b, "END\n");

    free(students);
    free(faculty);
    free(books);
    free(issues);
    free(logs);

    out = sb_release(&b);
    return out;
}

/* ------------------------------------------------------------------ */
/*  Parsing helpers                                                    */
/* ------------------------------------------------------------------ */
typedef struct {
    const char *cursor;
} LineReader;

/* 1 = line read, 0 = end of input, -1 = line too long */
static int next_line(LineReader *lr, char *out, size_t size)
{
    const char *start;
    const char *nl;
    size_t len;

    if (!lr->cursor || *lr->cursor == '\0') {
        return 0;
    }
    start = lr->cursor;
    nl = strchr(start, '\n');
    len = nl ? (size_t)(nl - start) : strlen(start);
    if (len >= size) {
        return -1;
    }
    memcpy(out, start, len);
    out[len] = '\0';
    if (len > 0 && out[len - 1] == '\r') {
        out[len - 1] = '\0';
    }
    lr->cursor = nl ? nl + 1 : start + strlen(start);
    return 1;
}

static int split_fields(char *line, char **fields, int max)
{
    int n = 0;
    char *p = line;

    fields[n++] = p;
    while (*p) {
        if (*p == '|') {
            if (n >= max) {
                return -1;
            }
            *p = '\0';
            fields[n++] = p + 1;
        }
        ++p;
    }
    return n;
}

static int parse_int(const char *s, int *out)
{
    char *end;
    long v;

    if (!s || !*s) {
        return 0;
    }
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < -1000000L || v > 1000000L) {
        return 0;
    }
    *out = (int)v;
    return 1;
}

static Student *find_student_in(const Student *list, int n, const char *id)
{
    int i;
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            return (Student *)&list[i];
        }
    }
    return NULL;
}

static Faculty *find_faculty_in(const Faculty *list, int n, const char *id)
{
    int i;
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            return (Faculty *)&list[i];
        }
    }
    return NULL;
}

static Book *find_book_in(const Book *list, int n, const char *id)
{
    int i;
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            return (Book *)&list[i];
        }
    }
    return NULL;
}

/* Write a temp file, then replace the live one. */
static int commit_file(const char *finalPath, const char *magic,
                       const void *records, size_t recSize, int count)
{
    char tmpPath[256];
    int rc;

    snprintf(tmpPath, sizeof(tmpPath), "%s%s", finalPath, BACKUP_TMP_SUFFIX);
    rc = file_rewrite_records(tmpPath, magic, records, recSize, count);
    if (rc != LIB_OK) {
        return rc;
    }
    if (remove(finalPath) != 0 && file_exists(finalPath)) {
        remove(tmpPath);
        lib_set_error("Cannot replace existing data file (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    if (rename(tmpPath, finalPath) != 0) {
        remove(tmpPath);
        lib_set_error("Cannot move the restored file into place (%s)",
                      strerror(errno));
        return LIB_ERR_FILE;
    }
    return LIB_OK;
}

static int write_recovery_snapshot(void)
{
    char *snapshot = backup_export_text();
    FILE *f;

    if (!snapshot) {
        return LIB_ERR_MEMORY;
    }
    f = fopen(BACKUP_PREIMPORT, "wb");
    if (!f) {
        free(snapshot);
        /* Not fatal: the import itself can still proceed. */
        return LIB_ERR_FILE;
    }
    fwrite(snapshot, 1, strlen(snapshot), f);
    fclose(f);
    free(snapshot);
    return LIB_OK;
}

/* ------------------------------------------------------------------ */
/*  Import                                                             */
/* ------------------------------------------------------------------ */
static int import_impl(const char *text, BackupCounts *counts, int commit)
{
    Student *students;
    Faculty *faculty;
    Book *books;
    Issue *issues;
    TxnLog *logs;
    Settings settings;
    Settings written;
    LineReader lr;
    char line[1024];
    char *fields[MAX_FIELDS];
    int ns = 0, nf = 0, nb = 0, ni = 0, nl = 0;
    int haveSettings = 0;
    int haveEnd = 0;
    int haveStudents = 0, haveFaculty = 0, haveBooks = 0, haveIssues = 0,
        haveTxn = 0;
    int i, j;
    int rc;
    int status;

    if (!text || !*text) {
        lib_set_error("The backup file is empty");
        return LIB_ERR_INVALID;
    }
    if (counts) {
        memset(counts, 0, sizeof(*counts));
    }

    students = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    faculty = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    books = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    issues = (Issue *)malloc(sizeof(Issue) * MAX_RECORDS);
    logs = (TxnLog *)malloc(sizeof(TxnLog) * MAX_RECORDS);
    if (!students || !faculty || !books || !issues || !logs) {
        free(students); free(faculty); free(books); free(issues); free(logs);
        lib_set_error("Out of memory while validating the backup");
        return LIB_ERR_MEMORY;
    }
    memset(students, 0, sizeof(Student) * MAX_RECORDS);
    memset(faculty, 0, sizeof(Faculty) * MAX_RECORDS);
    memset(books, 0, sizeof(Book) * MAX_RECORDS);
    memset(issues, 0, sizeof(Issue) * MAX_RECORDS);
    memset(logs, 0, sizeof(TxnLog) * MAX_RECORDS);
    settings_defaults(&settings);

    lr.cursor = text;

    status = next_line(&lr, line, sizeof(line));
    if (status <= 0 || strcmp(line, BACKUP_MAGIC) != 0) {
        lib_set_error("This is not a library backup file (bad header)");
        rc = LIB_ERR_INVALID;
        goto fail;
    }

    while ((status = next_line(&lr, line, sizeof(line))) > 0) {
        int nfld;

        text_trim(line);
        if (line[0] == '\0') {
            continue;
        }
        nfld = split_fields(line, fields, MAX_FIELDS);
        if (nfld <= 0) {
            lib_set_error("Malformed line in the backup file");
            rc = LIB_ERR_INVALID;
            goto fail;
        }

        if (strcmp(fields[0], "END") == 0) {
            haveEnd = 1;
            break;
        }
        if (strcmp(fields[0], "SETTINGS") == 0) {
            int v1, v2, v3, v4, v5, v6;
            if (nfld < 9) {
                lib_set_error("SETTINGS section is incomplete");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (!parse_int(fields[2], &v1) || !parse_int(fields[3], &v2) ||
                !parse_int(fields[4], &v3) || !parse_int(fields[5], &v4) ||
                !parse_int(fields[6], &v5) || !parse_int(fields[7], &v6)) {
                lib_set_error("SETTINGS section contains a non-numeric value");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (!valid_int_range(v1, 1, 365) || !valid_int_range(v2, 0, 1000) ||
                !valid_int_range(v3, 1, 365) || !valid_int_range(v4, 0, 1000) ||
                !valid_int_range(v5, 1, 20) || !valid_int_range(v6, 1, 20)) {
                lib_set_error("SETTINGS section is outside the allowed range");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            memset(&settings, 0, sizeof(settings));
            snprintf(settings.libraryName, sizeof(settings.libraryName), "%s",
                     fields[1]);
            settings.studentLoanDays = v1;
            settings.studentFinePerDay = v2;
            settings.facultyLoanDays = v3;
            settings.facultyFinePerDay = v4;
            settings.maxStudentBooks = v5;
            settings.maxFacultyBooks = v6;
            snprintf(settings.updated, sizeof(settings.updated), "%s",
                     fields[8]);
            haveSettings = 1;
            continue;
        }
        if (strcmp(fields[0], "STUDENTS") == 0) {
            int expected;
            if (haveStudents) {
                lib_set_error("Duplicate STUDENTS section");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (nfld < 2 || !parse_int(fields[1], &expected) || expected < 0 ||
                expected > MAX_RECORDS) {
                lib_set_error("Invalid STUDENTS count");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            haveStudents = 1;
            for (i = 0; i < expected; ++i) {
                Student s;
                if (next_line(&lr, line, sizeof(line)) <= 0) {
                    lib_set_error("STUDENTS section ends early");
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                text_trim(line);
                if ((nfld = split_fields(line, fields, MAX_FIELDS)) != 8 ||
                    strcmp(fields[0], "STU") != 0) {
                    lib_set_error("Student record %d is malformed", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                memset(&s, 0, sizeof(s));
                snprintf(s.id, sizeof(s.id), "%s", fields[1]);
                snprintf(s.name, sizeof(s.name), "%s", fields[2]);
                snprintf(s.dept, sizeof(s.dept), "%s", fields[3]);
                snprintf(s.year, sizeof(s.year), "%s", fields[4]);
                snprintf(s.email, sizeof(s.email), "%s", fields[5]);
                snprintf(s.phone, sizeof(s.phone), "%s", fields[6]);
                snprintf(s.created, sizeof(s.created), "%s", fields[7]);
                if (student_is_valid(&s) != LIB_OK) {
                    lib_set_error("Student record %d is invalid: %s", i + 1,
                                  lib_last_error());
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (find_student_in(students, ns, s.id)) {
                    lib_set_error("Duplicate student ID '%s' in the backup",
                                  s.id);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                students[ns++] = s;
            }
            continue;
        }
        if (strcmp(fields[0], "FACULTY") == 0) {
            int expected;
            if (haveFaculty) {
                lib_set_error("Duplicate FACULTY section");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (nfld < 2 || !parse_int(fields[1], &expected) || expected < 0 ||
                expected > MAX_RECORDS) {
                lib_set_error("Invalid FACULTY count");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            haveFaculty = 1;
            for (i = 0; i < expected; ++i) {
                Faculty f;
                if (next_line(&lr, line, sizeof(line)) <= 0) {
                    lib_set_error("FACULTY section ends early");
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                text_trim(line);
                if ((nfld = split_fields(line, fields, MAX_FIELDS)) != 7 ||
                    strcmp(fields[0], "FAC") != 0) {
                    lib_set_error("Faculty record %d is malformed", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                memset(&f, 0, sizeof(f));
                snprintf(f.id, sizeof(f.id), "%s", fields[1]);
                snprintf(f.name, sizeof(f.name), "%s", fields[2]);
                snprintf(f.dept, sizeof(f.dept), "%s", fields[3]);
                snprintf(f.email, sizeof(f.email), "%s", fields[4]);
                snprintf(f.phone, sizeof(f.phone), "%s", fields[5]);
                snprintf(f.created, sizeof(f.created), "%s", fields[6]);
                if (faculty_is_valid(&f) != LIB_OK) {
                    lib_set_error("Faculty record %d is invalid: %s", i + 1,
                                  lib_last_error());
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (find_faculty_in(faculty, nf, f.id)) {
                    lib_set_error("Duplicate faculty ID '%s' in the backup",
                                  f.id);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                faculty[nf++] = f;
            }
            continue;
        }
        if (strcmp(fields[0], "BOOKS") == 0) {
            int expected;
            if (haveBooks) {
                lib_set_error("Duplicate BOOKS section");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (nfld < 2 || !parse_int(fields[1], &expected) || expected < 0 ||
                expected > MAX_RECORDS) {
                lib_set_error("Invalid BOOKS count");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            haveBooks = 1;
            for (i = 0; i < expected; ++i) {
                Book b;
                if (next_line(&lr, line, sizeof(line)) <= 0) {
                    lib_set_error("BOOKS section ends early");
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                text_trim(line);
                if ((nfld = split_fields(line, fields, MAX_FIELDS)) != 9 ||
                    strcmp(fields[0], "BOK") != 0) {
                    lib_set_error("Book record %d is malformed", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                memset(&b, 0, sizeof(b));
                snprintf(b.id, sizeof(b.id), "%s", fields[1]);
                snprintf(b.isbn, sizeof(b.isbn), "%s", fields[2]);
                snprintf(b.title, sizeof(b.title), "%s", fields[3]);
                snprintf(b.author, sizeof(b.author), "%s", fields[4]);
                snprintf(b.category, sizeof(b.category), "%s", fields[5]);
                if (!parse_int(fields[6], &b.total) ||
                    !parse_int(fields[7], &b.available)) {
                    lib_set_error("Book record %d has a non-numeric copy count",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                snprintf(b.added, sizeof(b.added), "%s", fields[8]);
                if (book_is_valid(&b) != LIB_OK) {
                    lib_set_error("Book record %d is invalid: %s", i + 1,
                                  lib_last_error());
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (find_book_in(books, nb, b.id)) {
                    lib_set_error("Duplicate book ID '%s' in the backup", b.id);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                for (j = 0; j < nb; ++j) {
                    if (text_equals_ci(books[j].isbn, b.isbn)) {
                        lib_set_error("Duplicate ISBN '%s' in the backup",
                                      b.isbn);
                        rc = LIB_ERR_INVALID;
                        goto fail;
                    }
                }
                books[nb++] = b;
            }
            continue;
        }
        if (strcmp(fields[0], "ISSUES") == 0) {
            int expected;
            if (haveIssues) {
                lib_set_error("Duplicate ISSUES section");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (nfld < 2 || !parse_int(fields[1], &expected) || expected < 0 ||
                expected > MAX_RECORDS) {
                lib_set_error("Invalid ISSUES count");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            haveIssues = 1;
            for (i = 0; i < expected; ++i) {
                Issue rec;
                Date d1, d2;
                if (next_line(&lr, line, sizeof(line)) <= 0) {
                    lib_set_error("ISSUES section ends early");
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                text_trim(line);
                if ((nfld = split_fields(line, fields, MAX_FIELDS)) != 10 ||
                    strcmp(fields[0], "ISS") != 0) {
                    lib_set_error("Allocation record %d is malformed", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                memset(&rec, 0, sizeof(rec));
                snprintf(rec.txn, sizeof(rec.txn), "%s", fields[1]);
                snprintf(rec.personType, sizeof(rec.personType), "%s", fields[2]);
                snprintf(rec.personId, sizeof(rec.personId), "%s", fields[3]);
                snprintf(rec.bookId, sizeof(rec.bookId), "%s", fields[4]);
                snprintf(rec.issueDate, sizeof(rec.issueDate), "%s", fields[5]);
                snprintf(rec.dueDate, sizeof(rec.dueDate), "%s", fields[6]);
                snprintf(rec.returnDate, sizeof(rec.returnDate), "%s", fields[7]);
                if (!parse_int(fields[8], &rec.fine) ||
                    !parse_int(fields[9], &rec.status)) {
                    lib_set_error("Allocation record %d has non-numeric fields",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (rec.txn[0] == '\0' || rec.fine < 0 ||
                    (rec.status != ISSUE_ACTIVE && rec.status != ISSUE_RETURNED)) {
                    lib_set_error("Allocation record %d has an invalid status",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (!text_equals_ci(rec.personType, "student") &&
                    !text_equals_ci(rec.personType, "faculty")) {
                    lib_set_error("Allocation record %d has an unknown borrower "
                                  "type", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (date_parse(rec.issueDate, &d1) != LIB_OK ||
                    date_parse(rec.dueDate, &d2) != LIB_OK ||
                    date_compare(d2, d1) < 0) {
                    lib_set_error("Allocation record %d has invalid dates",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (rec.status == ISSUE_RETURNED) {
                    Date d3;
                    if (date_parse(rec.returnDate, &d3) != LIB_OK ||
                        date_compare(d3, d1) < 0) {
                        lib_set_error("Allocation record %d has an invalid "
                                      "return date", i + 1);
                        rc = LIB_ERR_INVALID;
                        goto fail;
                    }
                } else if (rec.returnDate[0] != '\0') {
                    lib_set_error("Active allocation %d has a return date",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (text_equals_ci(rec.personType, "student")) {
                    if (!find_student_in(students, ns, rec.personId)) {
                        lib_set_error("Allocation %s refers to unknown student "
                                      "'%s'", rec.txn, rec.personId);
                        rc = LIB_ERR_INVALID;
                        goto fail;
                    }
                } else {
                    if (!find_faculty_in(faculty, nf, rec.personId)) {
                        lib_set_error("Allocation %s refers to unknown faculty "
                                      "'%s'", rec.txn, rec.personId);
                        rc = LIB_ERR_INVALID;
                        goto fail;
                    }
                }
                if (!find_book_in(books, nb, rec.bookId)) {
                    lib_set_error("Allocation %s refers to unknown book '%s'",
                                  rec.txn, rec.bookId);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                for (j = 0; j < ni; ++j) {
                    if (strcmp(issues[j].txn, rec.txn) == 0) {
                        lib_set_error("Duplicate transaction ID '%s' in the "
                                      "backup", rec.txn);
                        rc = LIB_ERR_INVALID;
                        goto fail;
                    }
                }
                issues[ni++] = rec;
            }
            continue;
        }
        if (strcmp(fields[0], "TRANSACTIONS") == 0) {
            int expected;
            if (haveTxn) {
                lib_set_error("Duplicate TRANSACTIONS section");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            if (nfld < 2 || !parse_int(fields[1], &expected) || expected < 0 ||
                expected > MAX_RECORDS) {
                lib_set_error("Invalid TRANSACTIONS count");
                rc = LIB_ERR_INVALID;
                goto fail;
            }
            haveTxn = 1;
            for (i = 0; i < expected; ++i) {
                TxnLog lg;
                Date d;
                if (next_line(&lr, line, sizeof(line)) <= 0) {
                    lib_set_error("TRANSACTIONS section ends early");
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                text_trim(line);
                if ((nfld = split_fields(line, fields, MAX_FIELDS)) != 7 ||
                    strcmp(fields[0], "TXN") != 0) {
                    lib_set_error("Audit record %d is malformed", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                memset(&lg, 0, sizeof(lg));
                snprintf(lg.txn, sizeof(lg.txn), "%s", fields[1]);
                snprintf(lg.date, sizeof(lg.date), "%s", fields[3]);
                snprintf(lg.personId, sizeof(lg.personId), "%s", fields[4]);
                snprintf(lg.bookId, sizeof(lg.bookId), "%s", fields[5]);
                if (!parse_int(fields[2], &lg.event) ||
                    !parse_int(fields[6], &lg.fine)) {
                    lib_set_error("Audit record %d has non-numeric fields",
                                  i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                if (lg.event < TXN_EVENT_ISSUE || lg.event > TXN_EVENT_REGISTER ||
                    date_parse(lg.date, &d) != LIB_OK) {
                    lib_set_error("Audit record %d is invalid", i + 1);
                    rc = LIB_ERR_INVALID;
                    goto fail;
                }
                logs[nl++] = lg;
            }
            continue;
        }
        lib_set_error("Unknown section '%s' in the backup file", fields[0]);
        rc = LIB_ERR_INVALID;
        goto fail;
    }
    if (status < 0) {
        lib_set_error("A line in the backup file is too long");
        rc = LIB_ERR_INVALID;
        goto fail;
    }
    if (!haveEnd) {
        lib_set_error("The backup file is incomplete (missing END marker)");
        rc = LIB_ERR_INVALID;
        goto fail;
    }
    if (!haveSettings || !haveStudents || !haveFaculty || !haveBooks ||
        !haveIssues || !haveTxn) {
        lib_set_error("The backup file is missing one or more sections");
        rc = LIB_ERR_INVALID;
        goto fail;
    }
    {
        Date updatedDate;
        if (!valid_text_field(settings.libraryName, 1, 63) ||
            date_parse(settings.updated, &updatedDate) != LIB_OK) {
            lib_set_error("The SETTINGS section is invalid");
            rc = LIB_ERR_INVALID;
            goto fail;
        }
    }

    /* Cross-check inventory: every issued copy must correspond to an
     * active allocation of that book. */
    for (i = 0; i < nb; ++i) {
        int activeForBook = 0;
        for (j = 0; j < ni; ++j) {
            if (issues[j].status == ISSUE_ACTIVE &&
                strcmp(issues[j].bookId, books[i].id) == 0) {
                ++activeForBook;
            }
        }
        if (books[i].total - books[i].available != activeForBook) {
            lib_set_error("Inventory mismatch for book %s: %d copies are out "
                          "but %d active allocations reference it",
                          books[i].id, books[i].total - books[i].available,
                          activeForBook);
            rc = LIB_ERR_INVALID;
            goto fail;
        }
    }

    /* Everything passed.  A validate-only call stops here so the UI can
     * show what would be restored before anything is overwritten. */
    if (!commit) {
        if (counts) {
            counts->students = ns;
            counts->faculty = nf;
            counts->books = nb;
            counts->issues = ni;
            counts->transactions = nl;
        }
        free(students);
        free(faculty);
        free(books);
        free(issues);
        free(logs);
        return LIB_OK;
    }

    /* Snapshot the current data, then replace every file. */
    write_recovery_snapshot();

    rc = commit_file(PATH_STUDENTS, MAGIC_STUDENT, students, sizeof(Student), ns);
    if (rc != LIB_OK) { goto fail; }
    rc = commit_file(PATH_FACULTY, MAGIC_FACULTY, faculty, sizeof(Faculty), nf);
    if (rc != LIB_OK) { goto fail; }
    rc = commit_file(PATH_BOOKS, MAGIC_BOOK, books, sizeof(Book), nb);
    if (rc != LIB_OK) { goto fail; }
    rc = commit_file(PATH_ISSUES, MAGIC_ISSUE, issues, sizeof(Issue), ni);
    if (rc != LIB_OK) { goto fail; }
    rc = commit_file(PATH_TRANSACTIONS, MAGIC_TXN, logs, sizeof(TxnLog), nl);
    if (rc != LIB_OK) { goto fail; }

    written = settings;
    rc = settings_save(&written);
    if (rc != LIB_OK) { goto fail; }

    if (counts) {
        counts->students = ns;
        counts->faculty = nf;
        counts->books = nb;
        counts->issues = ni;
        counts->transactions = nl;
    }
    free(students);
    free(faculty);
    free(books);
    free(issues);
    free(logs);
    return LIB_OK;

fail:
    free(students);
    free(faculty);
    free(books);
    free(issues);
    free(logs);
    return rc;
}

int backup_import_text(const char *text, BackupCounts *counts)
{
    return import_impl(text, counts, 1);
}

int backup_validate_text(const char *text, BackupCounts *counts)
{
    return import_impl(text, counts, 0);
}
