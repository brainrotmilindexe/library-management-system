/*
 * faculty.h  --  Faculty record (fixed-size, stored in faculty.dat).
 */

#ifndef FACULTY_H
#define FACULTY_H

#include "library.h"

#define FACULTY_ID_LEN 16
#define FACULTY_NAME_LEN 64
#define FACULTY_DEPT_LEN 48
#define FACULTY_EMAIL_LEN 80
#define FACULTY_PHONE_LEN 20

typedef struct {
    char id[FACULTY_ID_LEN];
    char name[FACULTY_NAME_LEN];
    char dept[FACULTY_DEPT_LEN];
    char email[FACULTY_EMAIL_LEN];
    char phone[FACULTY_PHONE_LEN];
    char created[12];
} Faculty;

int faculty_load_all(Faculty *out, int max);
int faculty_find(const char *id, Faculty *out);
int faculty_add(const Faculty *f);
int faculty_count(void);
int faculty_is_valid(const Faculty *f);

#endif /* FACULTY_H */
