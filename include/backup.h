/*
 * backup.h  --  Plain-text backup export and validated restore.
 */

#ifndef BACKUP_H
#define BACKUP_H

#include "library.h"

typedef struct {
    int students;
    int faculty;
    int books;
    int issues;
    int transactions;
} BackupCounts;

/* Serialise every record file into a single text document. */
char *backup_export_text(void);

/* Validate the whole document first, snapshot the current data, then
 * replace every .dat file.  Nothing is written unless validation of all
 * sections succeeds. */
int backup_import_text(const char *text, BackupCounts *counts);

/* Validation only: counts are filled in, nothing is written. */
int backup_validate_text(const char *text, BackupCounts *counts);

#endif /* BACKUP_H */
