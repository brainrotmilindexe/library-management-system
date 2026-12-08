/*
 * faculty.c  --  Faculty registration and lookup (faculty.dat).
 */

#include "faculty.h"
#include "search.h"
#include "date_utils.h"

static Faculty *load_buffer(int *count)
{
    Faculty *list;
    int n;

    list = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while loading faculty");
        return NULL;
    }
    n = faculty_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return NULL;
    }
    *count = n;
    return list;
}

int faculty_load_all(Faculty *out, int max)
{
    int n = 0;
    int rc;

    rc = file_read_records(PATH_FACULTY, MAGIC_FACULTY, out, sizeof(Faculty),
                           max, &n);
    return (rc == LIB_OK) ? n : rc;
}

int faculty_count(void)
{
    return file_record_count(PATH_FACULTY, MAGIC_FACULTY, sizeof(Faculty));
}

int faculty_find(const char *id, Faculty *out)
{
    Faculty *list;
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
        lib_set_error("Faculty ID '%s' is not registered", id);
        return LIB_ERR_NOT_FOUND;
    }
    return LIB_OK;
}

int faculty_is_valid(const Faculty *f)
{
    Date d;

    if (!f) {
        lib_set_error("No faculty data supplied");
        return LIB_ERR_INVALID;
    }
    if (!valid_identifier(f->id)) {
        lib_set_error("Faculty ID must be 3-15 characters using letters, "
                      "digits, '-', '_' or '/' and start with a letter or digit");
        return LIB_ERR_INVALID;
    }
    if (!valid_person_name(f->name)) {
        lib_set_error("Full name must be 2-63 characters and contain a letter");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(f->dept, 2, FACULTY_DEPT_LEN - 1)) {
        lib_set_error("Department is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_email(f->email)) {
        lib_set_error("Enter a valid email address, for example "
                      "faculty@university.edu");
        return LIB_ERR_INVALID;
    }
    if (!valid_phone(f->phone)) {
        lib_set_error("Enter a valid phone number with 10 to 12 digits");
        return LIB_ERR_INVALID;
    }
    if (date_parse(f->created, &d) != LIB_OK) {
        lib_set_error("Registration date is invalid");
        return LIB_ERR_INVALID;
    }
    return LIB_OK;
}

int faculty_add(const Faculty *f)
{
    Faculty *list;
    Faculty rec;
    int n = 0;
    int i;
    int rc;

    if (!f) {
        lib_set_error("No faculty data supplied");
        return LIB_ERR_INVALID;
    }
    if (faculty_is_valid(f) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    rec = *f;
    rec.id[FACULTY_ID_LEN - 1] = '\0';
    rec.name[FACULTY_NAME_LEN - 1] = '\0';
    rec.dept[FACULTY_DEPT_LEN - 1] = '\0';
    rec.email[FACULTY_EMAIL_LEN - 1] = '\0';
    rec.phone[FACULTY_PHONE_LEN - 1] = '\0';
    rec.created[11] = '\0';

    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, rec.id) == 0) {
            free(list);
            lib_set_error("Faculty ID '%s' already exists", rec.id);
            return LIB_ERR_DUPLICATE;
        }
    }
    free(list);

    rc = file_append_record(PATH_FACULTY, MAGIC_FACULTY, &rec, sizeof(rec));
    if (rc != LIB_OK) {
        return rc;
    }
    return LIB_OK;
}
