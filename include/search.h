/*
 * search.h  --  Case-insensitive record searching.
 */

#ifndef SEARCH_H
#define SEARCH_H

#include "student.h"
#include "faculty.h"
#include "books.h"

/* Query "" returns every record.  Results are written into `out` and the
 * count is returned; a negative value is an error code. */
int student_search(const char *query, Student *out, int max);
int faculty_search(const char *query, Faculty *out, int max);

/* filter: "all" | "available" | "unavailable" */
int book_search(const char *query, const char *filter, Book *out, int max);

#endif /* SEARCH_H */
