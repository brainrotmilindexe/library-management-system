/*
 * student.h  --  Student record (fixed-size, stored in students.dat).
 */

#ifndef STUDENT_H
#define STUDENT_H

#include "library.h"

#define STUDENT_ID_LEN 16
#define STUDENT_NAME_LEN 64
#define STUDENT_DEPT_LEN 48
#define STUDENT_YEAR_LEN 16
#define STUDENT_EMAIL_LEN 80
#define STUDENT_PHONE_LEN 20

typedef struct {
    char id[STUDENT_ID_LEN];
    char name[STUDENT_NAME_LEN];
    char dept[STUDENT_DEPT_LEN];
    char year[STUDENT_YEAR_LEN];
    char email[STUDENT_EMAIL_LEN];
    char phone[STUDENT_PHONE_LEN];
    char created[12];              /* YYYY-MM-DD registration date */
} Student;

int student_load_all(Student *out, int max);      /* count, or <0 error  */
int student_find(const char *id, Student *out);   /* LIB_OK / NOT_FOUND  */
int student_add(const Student *s);                /* LIB_OK / error      */
int student_count(void);
int student_is_valid(const Student *s);

#endif /* STUDENT_H */
