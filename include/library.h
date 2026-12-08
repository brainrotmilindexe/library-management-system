/*
 * library.h  --  Shared definitions for the Meridian University Library
 *                Management System (C / WebAssembly).
 *
 * This header holds the constants, status codes, the settings record,
 * the generic file-operation API and the cross-module helpers that
 * every other C module needs.  All persistent storage is done with the
 * C standard library (fopen / fread / fwrite / fseek / fclose / remove).
 */

#ifndef LIBRARY_H
#define LIBRARY_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

#define LIB_VERSION "1.0.0"
#define LIB_DEFAULT_NAME "Meridian University Library"

/* ------------------------------------------------------------------ */
/*  Storage locations.  The data directory is mounted by the browser   */
/*  on an IndexedDB-backed Emscripten filesystem (IDBFS), so the .dat  */
/*  files survive page reloads and browser restarts.                   */
/* ------------------------------------------------------------------ */
#ifndef LIB_DATA_DIR
#define LIB_DATA_DIR "/data"
#endif

#define PATH_STUDENTS     LIB_DATA_DIR "/students.dat"
#define PATH_FACULTY      LIB_DATA_DIR "/faculty.dat"
#define PATH_BOOKS        LIB_DATA_DIR "/books.dat"
#define PATH_ISSUES       LIB_DATA_DIR "/issues.dat"
#define PATH_TRANSACTIONS LIB_DATA_DIR "/transactions.dat"
#define PATH_SETTINGS     LIB_DATA_DIR "/settings.dat"

/* Magic strings written into every file header.  A mismatch means the
 * file is not a library data file (corruption detection). */
#define MAGIC_STUDENT  "LMS-STU-1"
#define MAGIC_FACULTY  "LMS-FAC-1"
#define MAGIC_BOOK     "LMS-BOK-1"
#define MAGIC_ISSUE    "LMS-ISS-1"
#define MAGIC_TXN      "LMS-TXN-1"
#define MAGIC_SETTINGS "LMS-SET-1"

#define FILE_MAGIC_LEN 12
#define MAX_RECORDS 8192

/* ------------------------------------------------------------------ */
/*  Status codes returned by the C business logic.                     */
/* ------------------------------------------------------------------ */
#define LIB_OK             0
#define LIB_ERR_FILE     (-1)   /* fopen/fread/fwrite failure           */
#define LIB_ERR_CORRUPT  (-2)   /* bad magic / bad record layout        */
#define LIB_ERR_DUPLICATE (-3)  /* duplicate primary key                */
#define LIB_ERR_INVALID  (-4)   /* invalid input / invalid date         */
#define LIB_ERR_NOT_FOUND (-5)  /* record does not exist                */
#define LIB_ERR_UNAVAILABLE (-6)/* no copy available / inventory guard  */
#define LIB_ERR_LIMIT    (-7)   /* borrowing limit reached              */
#define LIB_ERR_STATE    (-8)   /* operation invalid for current state  */
#define LIB_ERR_MEMORY   (-9)   /* malloc failure                       */

/* ------------------------------------------------------------------ */
/*  Every data file starts with this header record.                    */
/* ------------------------------------------------------------------ */
typedef struct {
    char magic[FILE_MAGIC_LEN];
    int  version;
    int  reserved;
} FileHeader;

/* ------------------------------------------------------------------ */
/*  Library policy settings (persisted in settings.dat).               */
/*  Student policy defaults to the assignment specification:           */
/*  21 borrowing days and Rs.3 per overdue calendar day.               */
/*  Faculty policy is separately configurable, as the assignment       */
/*  does not specify one.                                              */
/* ------------------------------------------------------------------ */
typedef struct {
    char libraryName[64];
    int  studentLoanDays;      /* default 21                             */
    int  studentFinePerDay;    /* default 3  (rupees per overdue day)    */
    int  facultyLoanDays;      /* default 60                             */
    int  facultyFinePerDay;    /* default 0  (no faculty fine)           */
    int  maxStudentBooks;      /* default 3  active allocations          */
    int  maxFacultyBooks;      /* default 6  active allocations          */
    char updated[12];          /* YYYY-MM-DD of the last policy change   */
} Settings;

/* ------------------------------------------------------------------ */
/*  Error reporting: one global, human readable last-error message.    */
/* ------------------------------------------------------------------ */
const char *lib_strerror(int code);
void        lib_set_error(const char *fmt, ...);
const char *lib_last_error(void);
void        lib_clear_error(void);

/* ------------------------------------------------------------------ */
/*  Settings persistence.                                              */
/* ------------------------------------------------------------------ */
int settings_defaults(Settings *s);
int settings_load(Settings *s);
int settings_save(const Settings *s);

/* ------------------------------------------------------------------ */
/*  Generic fixed-record file operations (file_operations.c).          */
/* ------------------------------------------------------------------ */
int  lib_init_files(void);
int  file_exists(const char *path);
long file_size_bytes(const char *path);
int  file_ensure(const char *path, const char *magic);
int  file_record_count(const char *path, const char *magic, size_t recSize);
int  file_read_records(const char *path, const char *magic, void *buf,
                       size_t recSize, int max, int *count);
int  file_append_record(const char *path, const char *magic,
                        const void *rec, size_t recSize);
int  file_update_record(const char *path, const char *magic, int index,
                        const void *rec, size_t recSize);
int  file_rewrite_records(const char *path, const char *magic, const void *buf,
                          size_t recSize, int count);

/* ------------------------------------------------------------------ */
/*  Shared input validation helpers (validation.c).                    */
/* ------------------------------------------------------------------ */
int valid_identifier(const char *s);          /* IDs: letters/digits/-_/  */
int valid_person_name(const char *s);
int valid_email(const char *s);
int valid_phone(const char *s);
int valid_text_field(const char *s, int minLen, int maxLen);
int valid_isbn(const char *s);
int valid_int_range(int value, int min, int max);
int copy_field(char *dst, size_t dstSize, const char *src);
int contains_pipe(const char *s);

/* ------------------------------------------------------------------ */
/*  Case-insensitive text search helpers (search.c).                   */
/* ------------------------------------------------------------------ */
int text_contains_ci(const char *haystack, const char *needle);
int text_equals_ci(const char *a, const char *b);
void text_trim(char *s);

#endif /* LIBRARY_H */
