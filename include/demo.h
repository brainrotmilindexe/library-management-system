/*
 * demo.h  --  First-run demo data.
 *
 * A brand new installation starts with no records, which leaves every
 * dashboard figure at zero.  This module creates a small, realistic
 * university library (students, faculty, books and a few loans) using the
 * ordinary C business functions -- student_add(), faculty_add(),
 * book_add(), issue_create() and return_book() -- so the demo data obeys
 * exactly the same validation, inventory and fine rules as user input.
 */

#ifndef DEMO_H
#define DEMO_H

#include "library.h"

/*
 * Populate an empty database.  If any student, faculty, book or allocation
 * record already exists, nothing is written and *seeded is set to 0.
 * Returns LIB_OK on success (including the "already has data" case).
 */
int demo_seed_if_empty(int *seeded);

#endif /* DEMO_H */
