/*
 * search.c  --  Case-insensitive substring search over the record files.
 *
 * The query is matched against several fields per record (for example
 * a book matches on ID, ISBN, title, author or category).  Filtering is
 * done while streaming the records, so no index has to be maintained.
 */

#include "search.h"
#include "library.h"

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

int text_contains_ci(const char *haystack, const char *needle)
{
    size_t hn;
    size_t nn;
    size_t i;

    if (!needle || needle[0] == '\0') {
        return 1;
    }
    if (!haystack) {
        return 0;
    }
    nn = strlen(needle);
    hn = strlen(haystack);
    if (nn > hn) {
        return 0;
    }
    for (i = 0; i + nn <= hn; ++i) {
        size_t j;
        for (j = 0; j < nn; ++j) {
            if (lower((unsigned char)haystack[i + j]) !=
                lower((unsigned char)needle[j])) {
                break;
            }
        }
        if (j == nn) {
            return 1;
        }
    }
    return 0;
}

int text_equals_ci(const char *a, const char *b)
{
    if (!a || !b) {
        return 0;
    }
    while (*a && *b) {
        if (lower((unsigned char)*a) != lower((unsigned char)*b)) {
            return 0;
        }
        ++a;
        ++b;
    }
    return (*a == '\0' && *b == '\0') ? 1 : 0;
}

void text_trim(char *s)
{
    char *start = s;
    char *end;

    if (!s) {
        return;
    }
    while (*start && isspace((unsigned char)*start)) {
        ++start;
    }
    if (start != s) {
        memmove(s, start, strlen(start) + 1);
    }
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        --end;
    }
    *end = '\0';
}

static int student_matches(const Student *s, const char *query)
{
    return text_contains_ci(s->id, query) ||
           text_contains_ci(s->name, query) ||
           text_contains_ci(s->dept, query) ||
           text_contains_ci(s->year, query) ||
           text_contains_ci(s->email, query) ||
           text_contains_ci(s->phone, query);
}

int student_search(const char *query, Student *out, int max)
{
    Student *list;
    int n = 0;
    int i;
    int written = 0;

    if (!out || max <= 0) {
        lib_set_error("Invalid search request");
        return LIB_ERR_INVALID;
    }
    list = (Student *)malloc(sizeof(Student) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while searching students");
        return LIB_ERR_MEMORY;
    }
    n = student_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return n;
    }
    for (i = 0; i < n && written < max; ++i) {
        if (student_matches(&list[i], query ? query : "")) {
            out[written++] = list[i];
        }
    }
    free(list);
    return written;
}

static int faculty_matches(const Faculty *f, const char *query)
{
    return text_contains_ci(f->id, query) ||
           text_contains_ci(f->name, query) ||
           text_contains_ci(f->dept, query) ||
           text_contains_ci(f->email, query) ||
           text_contains_ci(f->phone, query);
}

int faculty_search(const char *query, Faculty *out, int max)
{
    Faculty *list;
    int n = 0;
    int i;
    int written = 0;

    if (!out || max <= 0) {
        lib_set_error("Invalid search request");
        return LIB_ERR_INVALID;
    }
    list = (Faculty *)malloc(sizeof(Faculty) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while searching faculty");
        return LIB_ERR_MEMORY;
    }
    n = faculty_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return n;
    }
    for (i = 0; i < n && written < max; ++i) {
        if (faculty_matches(&list[i], query ? query : "")) {
            out[written++] = list[i];
        }
    }
    free(list);
    return written;
}

static int book_matches(const Book *b, const char *query)
{
    return text_contains_ci(b->id, query) ||
           text_contains_ci(b->isbn, query) ||
           text_contains_ci(b->title, query) ||
           text_contains_ci(b->author, query) ||
           text_contains_ci(b->category, query);
}

int book_search(const char *query, const char *filter, Book *out, int max)
{
    Book *list;
    int n = 0;
    int i;
    int written = 0;
    int wantAvailable = 0;
    int wantUnavailable = 0;

    if (!out || max <= 0) {
        lib_set_error("Invalid search request");
        return LIB_ERR_INVALID;
    }
    if (filter && text_equals_ci(filter, "available")) {
        wantAvailable = 1;
    } else if (filter && text_equals_ci(filter, "unavailable")) {
        wantUnavailable = 1;
    }

    list = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while searching books");
        return LIB_ERR_MEMORY;
    }
    n = book_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return n;
    }
    for (i = 0; i < n && written < max; ++i) {
        if (wantAvailable && list[i].available <= 0) {
            continue;
        }
        if (wantUnavailable && list[i].available != 0) {
            continue;
        }
        if (book_matches(&list[i], query ? query : "")) {
            out[written++] = list[i];
        }
    }
    free(list);
    return written;
}
