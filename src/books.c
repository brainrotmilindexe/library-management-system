/*
 * books.c  --  Book inventory.
 *
 * Inventory invariant: 0 <= available <= total.
 * book_adjust_available() is the single place that changes the count;
 * it refuses to go below zero or above the number of copies owned, so
 * a double return or a double issue cannot corrupt the inventory.
 */

#include "books.h"
#include "search.h"
#include "date_utils.h"

static Book *load_buffer(int *count)
{
    Book *list;
    int n;

    list = (Book *)malloc(sizeof(Book) * MAX_RECORDS);
    if (!list) {
        lib_set_error("Out of memory while loading books");
        return NULL;
    }
    n = book_load_all(list, MAX_RECORDS);
    if (n < 0) {
        free(list);
        return NULL;
    }
    *count = n;
    return list;
}

int book_load_all(Book *out, int max)
{
    int n = 0;
    int rc;

    rc = file_read_records(PATH_BOOKS, MAGIC_BOOK, out, sizeof(Book), max, &n);
    return (rc == LIB_OK) ? n : rc;
}

int book_count(void)
{
    return file_record_count(PATH_BOOKS, MAGIC_BOOK, sizeof(Book));
}

int book_total_copies(void)
{
    Book *list;
    int n = 0;
    int i;
    int total = 0;

    list = load_buffer(&n);
    if (!list) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        total += list[i].total;
    }
    free(list);
    return total;
}

int book_total_available(void)
{
    Book *list;
    int n = 0;
    int i;
    int total = 0;

    list = load_buffer(&n);
    if (!list) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        total += list[i].available;
    }
    free(list);
    return total;
}

int book_find_index(const char *id)
{
    Book *list;
    int n = 0;
    int i;
    int index = -1;

    if (!id) {
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            index = i;
            break;
        }
    }
    free(list);
    if (index < 0) {
        lib_set_error("Book ID '%s' does not exist in the inventory", id);
        return LIB_ERR_NOT_FOUND;
    }
    return index;
}

int book_find(const char *id, Book *out)
{
    Book *list;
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
        lib_set_error("Book ID '%s' does not exist in the inventory", id);
        return LIB_ERR_NOT_FOUND;
    }
    return LIB_OK;
}

int book_is_valid(const Book *b)
{
    Date d;

    if (!b) {
        lib_set_error("No book data supplied");
        return LIB_ERR_INVALID;
    }
    if (!valid_identifier(b->id)) {
        lib_set_error("Book ID must be 3-15 characters using letters, digits, "
                      "'-', '_' or '/' and start with a letter or digit");
        return LIB_ERR_INVALID;
    }
    if (!valid_isbn(b->isbn)) {
        lib_set_error("ISBN must contain 10 or 13 digits (hyphens allowed)");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(b->title, 1, BOOK_TITLE_LEN - 1)) {
        lib_set_error("Book title is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(b->author, 1, BOOK_AUTHOR_LEN - 1)) {
        lib_set_error("Author name is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_text_field(b->category, 1, BOOK_CATEGORY_LEN - 1)) {
        lib_set_error("Category is required");
        return LIB_ERR_INVALID;
    }
    if (!valid_int_range(b->total, 1, 9999)) {
        lib_set_error("Total copies must be between 1 and 9999");
        return LIB_ERR_INVALID;
    }
    if (b->available < 0 || b->available > b->total) {
        lib_set_error("Available copies must be between 0 and the total copies");
        return LIB_ERR_INVALID;
    }
    if (date_parse(b->added, &d) != LIB_OK) {
        lib_set_error("Date added is invalid");
        return LIB_ERR_INVALID;
    }
    return LIB_OK;
}

int book_add(const Book *b)
{
    Book *list;
    Book rec;
    int n = 0;
    int i;
    int rc;

    if (!b) {
        lib_set_error("No book data supplied");
        return LIB_ERR_INVALID;
    }
    rec = *b;
    rec.id[BOOK_ID_LEN - 1] = '\0';
    rec.isbn[BOOK_ISBN_LEN - 1] = '\0';
    rec.title[BOOK_TITLE_LEN - 1] = '\0';
    rec.author[BOOK_AUTHOR_LEN - 1] = '\0';
    rec.category[BOOK_CATEGORY_LEN - 1] = '\0';
    rec.added[11] = '\0';

    if (book_is_valid(&rec) != LIB_OK) {
        return LIB_ERR_INVALID;
    }

    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, rec.id) == 0) {
            free(list);
            lib_set_error("Book ID '%s' already exists", rec.id);
            return LIB_ERR_DUPLICATE;
        }
        if (strcmp(list[i].isbn, rec.isbn) == 0) {
            char existingId[BOOK_ID_LEN];
            snprintf(existingId, sizeof(existingId), "%s", list[i].id);
            free(list);
            lib_set_error("ISBN '%s' is already catalogued under book %s",
                          rec.isbn, existingId);
            return LIB_ERR_DUPLICATE;
        }
    }
    free(list);

    /* A newly catalogued title starts with every copy on the shelf. */
    rec.available = rec.total;
    rc = file_append_record(PATH_BOOKS, MAGIC_BOOK, &rec, sizeof(rec));
    if (rc != LIB_OK) {
        return rc;
    }
    return LIB_OK;
}

/* Update descriptive fields and the total number of copies owned.
 * Available copies are recalculated so that the copies currently out on
 * loan stay out: issued = oldTotal - oldAvailable. */
int book_update(const Book *b)
{
    Book *list;
    Book rec;
    Book old;
    int n = 0;
    int i;
    int index = -1;
    int issued;
    int rc;

    if (!b) {
        lib_set_error("No book data supplied");
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, b->id) == 0) {
            index = i;
            old = list[i];
            break;
        }
    }
    if (index < 0) {
        free(list);
        lib_set_error("Book ID '%s' does not exist in the inventory", b->id);
        return LIB_ERR_NOT_FOUND;
    }

    /* Check the whole file for the ISBN, skipping this record.  Checking
     * inside the search loop missed titles stored after this one. */
    for (i = 0; i < n; ++i) {
        if (i != index && strcmp(list[i].isbn, b->isbn) == 0) {
            char existingId[BOOK_ID_LEN];
            snprintf(existingId, sizeof(existingId), "%s", list[i].id);
            free(list);
            lib_set_error("ISBN '%s' is already catalogued under book %s",
                          b->isbn, existingId);
            return LIB_ERR_DUPLICATE;
        }
    }
    free(list);

    rec = old;
    strncpy(rec.isbn, b->isbn, BOOK_ISBN_LEN - 1);
    strncpy(rec.title, b->title, BOOK_TITLE_LEN - 1);
    strncpy(rec.author, b->author, BOOK_AUTHOR_LEN - 1);
    strncpy(rec.category, b->category, BOOK_CATEGORY_LEN - 1);
    rec.total = b->total;
    rec.isbn[BOOK_ISBN_LEN - 1] = '\0';
    rec.title[BOOK_TITLE_LEN - 1] = '\0';
    rec.author[BOOK_AUTHOR_LEN - 1] = '\0';
    rec.category[BOOK_CATEGORY_LEN - 1] = '\0';

    issued = old.total - old.available;
    if (rec.total < issued) {
        lib_set_error("Cannot reduce copies to %d: %d copies are currently "
                      "issued to readers", rec.total, issued);
        return LIB_ERR_UNAVAILABLE;
    }
    rec.available = rec.total - issued;

    if (book_is_valid(&rec) != LIB_OK) {
        return LIB_ERR_INVALID;
    }
    rc = file_update_record(PATH_BOOKS, MAGIC_BOOK, index, &rec, sizeof(rec));
    return rc;
}

/* The only place available copies change.  Negative delta = issue,
 * positive delta = return. */
int book_adjust_available(const char *id, int delta)
{
    Book *list;
    Book rec;
    int n = 0;
    int i;
    int index = -1;
    int rc;

    if (!id) {
        lib_set_error("No book ID supplied");
        return LIB_ERR_INVALID;
    }
    list = load_buffer(&n);
    if (!list) {
        return LIB_ERR_MEMORY;
    }
    for (i = 0; i < n; ++i) {
        if (strcmp(list[i].id, id) == 0) {
            index = i;
            rec = list[i];
            break;
        }
    }
    free(list);

    if (index < 0) {
        lib_set_error("Book ID '%s' does not exist in the inventory", id);
        return LIB_ERR_NOT_FOUND;
    }
    if (delta < 0 && rec.available <= 0) {
        lib_set_error("No copy of '%s' is available right now", rec.title);
        return LIB_ERR_UNAVAILABLE;
    }
    if (delta > 0 && rec.available >= rec.total) {
        lib_set_error("Inventory inconsistency: all %d copies of '%s' are "
                      "already on the shelf", rec.total, rec.title);
        return LIB_ERR_UNAVAILABLE;
    }
    rec.available += delta;
    if (rec.available < 0 || rec.available > rec.total) {
        lib_set_error("Refusing to change availability outside 0..%d",
                      rec.total);
        return LIB_ERR_UNAVAILABLE;
    }
    rc = file_update_record(PATH_BOOKS, MAGIC_BOOK, index, &rec, sizeof(rec));
    return rc;
}
