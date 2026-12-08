/*
 * books.h  --  Book inventory record (books.dat).
 *
 * available is always kept inside [0, total].  Every issue decrements
 * it, every return increments it, and both operations are guarded so
 * the count can never go negative or above the number of copies held.
 */

#ifndef BOOKS_H
#define BOOKS_H

#include "library.h"

#define BOOK_ID_LEN 16
#define BOOK_ISBN_LEN 24
#define BOOK_TITLE_LEN 100
#define BOOK_AUTHOR_LEN 64
#define BOOK_CATEGORY_LEN 40

typedef struct {
    char id[BOOK_ID_LEN];
    char isbn[BOOK_ISBN_LEN];
    char title[BOOK_TITLE_LEN];
    char author[BOOK_AUTHOR_LEN];
    char category[BOOK_CATEGORY_LEN];
    int  total;        /* physical copies owned     */
    int  available;    /* copies currently on shelf */
    char added[12];
} Book;

int book_load_all(Book *out, int max);
int book_find(const char *id, Book *out);
int book_find_index(const char *id);
int book_add(const Book *b);
int book_update(const Book *b);          /* total copies / details    */
int book_adjust_available(const char *id, int delta);
int book_count(void);
int book_total_copies(void);
int book_total_available(void);
int book_is_valid(const Book *b);

#endif /* BOOKS_H */
