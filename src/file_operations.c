/*
 * file_operations.c  --  Generic fixed-record storage layer + settings.
 *
 * Every .dat file has a small header (magic + version) followed by
 * records of a fixed size.  A fixed layout means a record can be
 * updated in place with fseek() without rewriting the file, which is
 * how a return marks one allocation without touching history.
 *
 * All functions return LIB_OK or a negative status code and set a
 * human readable message with lib_set_error().
 */

#include "library.h"
#include "date_utils.h"

#include <errno.h>

#ifdef _WIN32
#include <direct.h>
#define LIB_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#include <sys/types.h>
#define LIB_MKDIR(p) mkdir((p), 0777)
#endif

static char g_error[256];

/* ------------------------------------------------------------------ */
/*  Error handling                                                     */
/* ------------------------------------------------------------------ */
void lib_clear_error(void)
{
    g_error[0] = '\0';
}

void lib_set_error(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(g_error, sizeof(g_error), fmt, ap);
    va_end(ap);
}

const char *lib_last_error(void)
{
    return g_error[0] ? g_error : "Unknown error";
}

const char *lib_strerror(int code)
{
    switch (code) {
    case LIB_OK:            return "Success";
    case LIB_ERR_FILE:      return "File operation failed";
    case LIB_ERR_CORRUPT:   return "Data file is corrupted";
    case LIB_ERR_DUPLICATE: return "Duplicate record";
    case LIB_ERR_INVALID:   return "Invalid input";
    case LIB_ERR_NOT_FOUND: return "Record not found";
    case LIB_ERR_UNAVAILABLE: return "No copy available";
    case LIB_ERR_LIMIT:     return "Borrowing limit reached";
    case LIB_ERR_STATE:     return "Invalid state for this operation";
    case LIB_ERR_MEMORY:    return "Out of memory";
    default:                return "Unknown error";
    }
}

/* ------------------------------------------------------------------ */
/*  Directory + file helpers                                           */
/* ------------------------------------------------------------------ */
static int ensure_data_dir(void)
{
    int rc = LIB_MKDIR(LIB_DATA_DIR);

    if (rc == 0 || errno == EEXIST) {
        return LIB_OK;
    }
    lib_set_error("Cannot create the data directory (%s)", strerror(errno));
    return LIB_ERR_FILE;
}

int file_exists(const char *path)
{
    FILE *f;

    if (!path) {
        return 0;
    }
    f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    fclose(f);
    return 1;
}

long file_size_bytes(const char *path)
{
    FILE *f;
    long size;

    if (!path) {
        return 0;
    }
    f = fopen(path, "rb");
    if (!f) {
        return 0;
    }
    if (fseek(f, 0L, SEEK_END) != 0) {
        fclose(f);
        return 0;
    }
    size = ftell(f);
    fclose(f);
    return size < 0 ? 0 : size;
}

/* Create the file with its header if absent, otherwise verify the
 * magic string so a damaged or foreign file is reported, not used. */
int file_ensure(const char *path, const char *magic)
{
    FileHeader hdr;
    FILE *f;

    if (!path || !magic) {
        lib_set_error("Invalid file request");
        return LIB_ERR_INVALID;
    }
    if (ensure_data_dir() != LIB_OK) {
        return LIB_ERR_FILE;
    }

    f = fopen(path, "rb");
    if (!f) {
        f = fopen(path, "wb");
        if (!f) {
            lib_set_error("Cannot create data file (%s)", strerror(errno));
            return LIB_ERR_FILE;
        }
        memset(&hdr, 0, sizeof(hdr));
        strncpy(hdr.magic, magic, FILE_MAGIC_LEN - 1);
        hdr.magic[FILE_MAGIC_LEN - 1] = '\0';
        hdr.version = 1;
        hdr.reserved = 0;
        if (fwrite(&hdr, sizeof(hdr), 1, f) != 1) {
            fclose(f);
            lib_set_error("Cannot initialise data file header");
            return LIB_ERR_FILE;
        }
        if (fclose(f) != 0) {
            lib_set_error("Cannot close a newly created data file");
            return LIB_ERR_FILE;
        }
        return LIB_OK;
    }

    if (fread(&hdr, sizeof(hdr), 1, f) != 1) {
        fclose(f);
        lib_set_error("Data file is empty or truncated");
        return LIB_ERR_CORRUPT;
    }
    fclose(f);

    if (strncmp(hdr.magic, magic, FILE_MAGIC_LEN) != 0) {
        lib_set_error("Data file header mismatch (unexpected or corrupted file)");
        return LIB_ERR_CORRUPT;
    }
    return LIB_OK;
}

/* Number of complete records stored in a file (header excluded). */
int file_record_count(const char *path, const char *magic, size_t recSize)
{
    FileHeader hdr;
    FILE *f;
    long size;
    int rc;

    if (recSize == 0) {
        return LIB_ERR_INVALID;
    }
    rc = file_ensure(path, magic);
    if (rc != LIB_OK) {
        return rc;
    }
    f = fopen(path, "rb");
    if (!f) {
        lib_set_error("Cannot open data file (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) {
        fclose(f);
        lib_set_error("Data file is truncated");
        return LIB_ERR_CORRUPT;
    }
    if (fseek(f, 0L, SEEK_END) != 0) {
        fclose(f);
        lib_set_error("Cannot measure the data file");
        return LIB_ERR_FILE;
    }
    size = ftell(f);
    fclose(f);
    if (size < (long)sizeof(FileHeader)) {
        return LIB_ERR_CORRUPT;
    }
    return (int)((size - (long)sizeof(FileHeader)) / (long)recSize);
}

/* Read up to max fixed-size records.  Sets *count to the number read. */
int file_read_records(const char *path, const char *magic, void *buf,
                      size_t recSize, int max, int *count)
{
    FileHeader hdr;
    FILE *f;
    int n = 0;
    int rc;

    if (count) {
        *count = 0;
    }
    if (!buf || recSize == 0 || max <= 0) {
        lib_set_error("Invalid read request");
        return LIB_ERR_INVALID;
    }
    rc = file_ensure(path, magic);
    if (rc != LIB_OK) {
        return rc;
    }
    f = fopen(path, "rb");
    if (!f) {
        lib_set_error("Cannot open data file for reading (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) {
        fclose(f);
        lib_set_error("Data file is truncated (missing header)");
        return LIB_ERR_CORRUPT;
    }
    while (n < max) {
        char *slot = (char *)buf + (size_t)n * recSize;
        size_t got = fread(slot, recSize, 1, f);
        if (got == 1) {
            ++n;
            continue;
        }
        if (ferror(f)) {
            fclose(f);
            lib_set_error("Read error while loading records");
            return LIB_ERR_FILE;
        }
        break;   /* clean EOF, or a torn trailing record */
    }
    fclose(f);
    if (count) {
        *count = n;
    }
    return LIB_OK;
}

/* Append one record.  Returns only LIB_OK when the bytes reached the file. */
int file_append_record(const char *path, const char *magic,
                       const void *rec, size_t recSize)
{
    FILE *f;
    int rc;

    rc = file_ensure(path, magic);
    if (rc != LIB_OK) {
        return rc;
    }
    f = fopen(path, "ab");
    if (!f) {
        lib_set_error("Cannot open data file for writing (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    if (fwrite(rec, recSize, 1, f) != 1) {
        fclose(f);
        lib_set_error("Failed to write the record to disk");
        return LIB_ERR_FILE;
    }
    if (fflush(f) != 0) {
        fclose(f);
        lib_set_error("Failed to flush the record to disk");
        return LIB_ERR_FILE;
    }
    if (fclose(f) != 0) {
        lib_set_error("Failed to close the data file after writing");
        return LIB_ERR_FILE;
    }
    return LIB_OK;
}

/* Overwrite record number `index` in place using fseek(). */
int file_update_record(const char *path, const char *magic, int index,
                       const void *rec, size_t recSize)
{
    FileHeader hdr;
    FILE *f;
    long offset;
    int rc;

    if (index < 0) {
        lib_set_error("Invalid record index");
        return LIB_ERR_INVALID;
    }
    rc = file_ensure(path, magic);
    if (rc != LIB_OK) {
        return rc;
    }
    f = fopen(path, "r+b");
    if (!f) {
        lib_set_error("Cannot open data file for update (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) {
        fclose(f);
        lib_set_error("Data file header is unreadable");
        return LIB_ERR_CORRUPT;
    }
    offset = (long)sizeof(FileHeader) + (long)index * (long)recSize;
    /* Never write past the end of the file: an out-of-range index would
     * otherwise grow the file with a hole and shift every later record. */
    if (fseek(f, 0L, SEEK_END) != 0) {
        fclose(f);
        lib_set_error("Cannot measure the data file");
        return LIB_ERR_FILE;
    }
    if (offset + (long)recSize > ftell(f)) {
        fclose(f);
        lib_set_error("Record %d is outside the data file", index);
        return LIB_ERR_CORRUPT;
    }
    if (fseek(f, offset, SEEK_SET) != 0) {
        fclose(f);
        lib_set_error("Cannot seek to the record to update");
        return LIB_ERR_FILE;
    }
    if (fwrite(rec, recSize, 1, f) != 1) {
        fclose(f);
        lib_set_error("Failed to update the record on disk");
        return LIB_ERR_FILE;
    }
    if (fflush(f) != 0) {
        fclose(f);
        lib_set_error("Failed to flush the updated record");
        return LIB_ERR_FILE;
    }
    if (fclose(f) != 0) {
        lib_set_error("Failed to close the data file after update");
        return LIB_ERR_FILE;
    }
    return LIB_OK;
}

/* Replace a whole file (used by backup restore). */
int file_rewrite_records(const char *path, const char *magic, const void *buf,
                         size_t recSize, int count)
{
    FileHeader hdr;
    FILE *f;
    int i;
    int rc;

    if (count < 0 || recSize == 0 || (count > 0 && !buf)) {
        lib_set_error("Invalid rewrite request");
        return LIB_ERR_INVALID;
    }
    rc = ensure_data_dir();
    if (rc != LIB_OK) {
        return rc;
    }
    f = fopen(path, "wb");
    if (!f) {
        lib_set_error("Cannot rewrite data file (%s)", strerror(errno));
        return LIB_ERR_FILE;
    }
    memset(&hdr, 0, sizeof(hdr));
    strncpy(hdr.magic, magic, FILE_MAGIC_LEN - 1);
    hdr.version = 1;

    if (fwrite(&hdr, sizeof(hdr), 1, f) != 1) {
        fclose(f);
        lib_set_error("Failed to write the data file header");
        return LIB_ERR_FILE;
    }
    for (i = 0; i < count; ++i) {
        const char *src = (const char *)buf + (size_t)i * recSize;
        if (fwrite(src, recSize, 1, f) != 1) {
            fclose(f);
            lib_set_error("Failed to write record %d", i + 1);
            return LIB_ERR_FILE;
        }
    }
    if (fflush(f) != 0 || fclose(f) != 0) {
        lib_set_error("Failed to finish writing the data file");
        return LIB_ERR_FILE;
    }
    return LIB_OK;
}

/* ------------------------------------------------------------------ */
/*  Settings                                                           */
/* ------------------------------------------------------------------ */
int settings_defaults(Settings *s)
{
    if (!s) {
        return LIB_ERR_INVALID;
    }
    memset(s, 0, sizeof(*s));
    strncpy(s->libraryName, LIB_DEFAULT_NAME, sizeof(s->libraryName) - 1);
    s->studentLoanDays = 21;      /* assignment policy */
    s->studentFinePerDay = 3;     /* Rs.3 per overdue day */
    s->facultyLoanDays = 60;      /* separately configurable */
    s->facultyFinePerDay = 0;     /* no faculty fine by default */
    s->maxStudentBooks = 3;
    s->maxFacultyBooks = 6;
    strncpy(s->updated, "2026-01-01", sizeof(s->updated) - 1);
    return LIB_OK;
}

int settings_load(Settings *s)
{
    Settings rec;
    int count = 0;
    int rc;

    if (!s) {
        return LIB_ERR_INVALID;
    }
    rc = file_read_records(PATH_SETTINGS, MAGIC_SETTINGS, &rec, sizeof(rec), 1,
                           &count);
    if (rc != LIB_OK) {
        return rc;
    }
    if (count == 0) {
        settings_defaults(s);
        return settings_save(s);
    }
    rec.libraryName[sizeof(rec.libraryName) - 1] = '\0';
    rec.updated[sizeof(rec.updated) - 1] = '\0';

    /* Guard against absurd values in a damaged settings record. */
    if (!valid_int_range(rec.studentLoanDays, 1, 365)) {
        rec.studentLoanDays = 21;
    }
    if (!valid_int_range(rec.studentFinePerDay, 0, 1000)) {
        rec.studentFinePerDay = 3;
    }
    if (!valid_int_range(rec.facultyLoanDays, 1, 365)) {
        rec.facultyLoanDays = 60;
    }
    if (!valid_int_range(rec.facultyFinePerDay, 0, 1000)) {
        rec.facultyFinePerDay = 0;
    }
    if (!valid_int_range(rec.maxStudentBooks, 1, 20)) {
        rec.maxStudentBooks = 3;
    }
    if (!valid_int_range(rec.maxFacultyBooks, 1, 20)) {
        rec.maxFacultyBooks = 6;
    }
    if (!valid_text_field(rec.libraryName, 1, 63)) {
        strncpy(rec.libraryName, LIB_DEFAULT_NAME, sizeof(rec.libraryName) - 1);
    }
    *s = rec;
    return LIB_OK;
}

int settings_save(const Settings *s)
{
    if (!s) {
        return LIB_ERR_INVALID;
    }
    return file_rewrite_records(PATH_SETTINGS, MAGIC_SETTINGS, s, sizeof(*s), 1);
}

/* ------------------------------------------------------------------ */
/*  Startup: make sure the data directory and every file exist.        */
/* ------------------------------------------------------------------ */
int lib_init_files(void)
{
    int rc;

    lib_clear_error();
    rc = ensure_data_dir();
    if (rc != LIB_OK) {
        return rc;
    }
    if ((rc = file_ensure(PATH_STUDENTS, MAGIC_STUDENT)) != LIB_OK) return rc;
    if ((rc = file_ensure(PATH_FACULTY, MAGIC_FACULTY)) != LIB_OK) return rc;
    if ((rc = file_ensure(PATH_BOOKS, MAGIC_BOOK)) != LIB_OK) return rc;
    if ((rc = file_ensure(PATH_ISSUES, MAGIC_ISSUE)) != LIB_OK) return rc;
    if ((rc = file_ensure(PATH_TRANSACTIONS, MAGIC_TXN)) != LIB_OK) return rc;
    if ((rc = file_ensure(PATH_SETTINGS, MAGIC_SETTINGS)) != LIB_OK) return rc;
    return LIB_OK;
}
