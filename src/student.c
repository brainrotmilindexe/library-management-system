/*
 * student.c  --  Student registration and lookup.
 *
 * Records live in students.dat as fixed-size Student structures written
 * with fwrite() and read back with fread().  The student ID is the
 * primary key and duplicates are rejected here, not in JavaScript.
 */

#include "student.h"
#include "search.h"
#include "date_utils.h"

/* Load the whole file into a heap array.  Returns count or <0. */
static Student *load_buffer(int *count)
{
    Student *list;
    int n;

    list = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while loading students");
        return NULL;
    }
    n = student_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return NULL;
    }
    *count = n;
    return list;
}

int student_load_all(Student *out, int max)
{
    int n = 0;
    int rc;

    rc = file_read_records(PATH_STUDENTS, MAGIC_STUDENT, out, sizeof(Student),
                           max, &n);
    return (rc == LIB_OK) ? n : rc;
}

int student_count(void)
{
    return file_record_count(PATH_STUDENTS, MAGIC_STUDENT, sizeof(Student));
}

int student_find(const char *id, Student *out)
{
    Student *list;
    int n = 0;
    int i;
    int found = 0;

    if (!id || !out) {
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            *out = list[i];
            found = 1;
            break;
        }
    }
    free(list);
    if (!found) {
        lib_set_error("Student ID '%s' is not registered", id);
        return LIB_ERR_NOT_FOUND;
    }
    return LIB_OK;
}

/* Field-by-field validation with a specific message per problem. */
int student_is_valid(const Student *s)
{
    Date d;

    if (!s) {
        lib_set_error("No student data supplied");
        return LIB_ERR_INVALID;
    }
    if (!valid_identifier(s->id)) {
        lib_set_error("Student ID must be 3-15 characters using letters, "
                      "digits, '-', '_' or '/' and start with a letter or digit");
        return LIB_ERR_INVALID;
    }
    if (!valid_person_name(s->name)) {
        lib_set_error("Full name must be 2-63 characters and contain a letter");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(s->dept, 2, STUDENT_DEPT_LEN - 1)) {
        lib_set_error("Department is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(s->year, 1, STUDENT_YEAR_LEN - 1)) {
        lib_set_error("Academic year is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_email(s->email)) {
        lib_set_error("Enter a valid email address, for example "
                      "student@university.edu");
        return LIB_ERR_INVALID;
    }
    if (!valid_phone(s->phone)) {
        lib_set_error("Enter a valid phone number with 10 to 12 digits");
        return LIB_ERR_INVALID;
    }
    if (date_parse(s->created, &d) != LIB_OK) {
        lib_set_error("Registration date is invalid");
        return LIB_ERR_INVALID;
    }
    return LIB_OK;
}

int student_add(const Student *s)
{
    Student *list;
    Student rec;
    int n = 0;
    int i;
    int rc;

    if (!s) {
        lib_set_error("No student data supplied");
        return LIB_ERR_INVALID;
    }
    if (student_is_valid(s) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    rec = *s;
    rec.id[STUDENT_ID_LEN - 1] = '\0';
    rec.name[STUDENT_NAME_LEN - 1] = '\0';
    rec.dept[STUDENT_DEPT_LEN - 1] = '\0';
    rec.year[STUDENT_YEAR_LEN - 1] = '\0';
    rec.email[STUDENT_EMAIL_LEN - 1] = '\0';
    rec.phone[STUDENT_PHONE_LEN - 1] = '\0';
    rec.created[11] = '\0';

    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, rec.id) == 0) {
            free(list);
            lib_set_error("Student ID '%s' already exists", rec.id);
            return LIB_ERR_DUPLICATE;
        }
    }
    free(list);

    rc = file_append_record(PATH_STUDENTS, MAGIC_STUDENT, &rec, sizeof(rec));
    if (rc != LIB_OK) {
        return rc;
    }
    return LIB_OK;
}
