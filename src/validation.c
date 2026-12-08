/*
 * validation.c  --  Input validation shared by every module.
 *
 * The browser form does light HTML hints, but the authoritative checks
 * live here: every API call revalidates its arguments inside C, so a
 * stale page or a hand-written API call cannot insert bad records.
 */

#include "library.h"

/* IDs: 3..15 characters, letters/digits and - _ / only, must start
 * with a letter or digit.  Examples: S2024001, FAC-CSE-12, B-1042. */
int valid_identifier(const char *s)
{
    size_t i;
    size_t n;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if (n < 3 || n > 15) {
        return 0;
    }
    if (!isalnum((unsigned char)s[0])) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '/') {
            continue;
        }
        return 0;
    }
    return 1;
}

/* Names: 2..63 bytes, must contain a letter, no control characters.
 * Bytes >= 0x80 are allowed so non-Latin names work. */
int valid_person_name(const char *s)
{
    size_t i;
    size_t n;
    int hasLetter = 0;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if (n < 2 || n > 63) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == '|') {
            return 0;
        }
        if (isalpha(c) || c >= 0x80) {
            hasLetter = 1;
        }
    }
    return hasLetter;
}

int valid_email(const char *s)
{
    const char *at;
    const char *dot;
    size_t n;
    size_t i;
    size_t localLen;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if (n < 6 || n > 79) {
        return 0;
    }
    at = strchr(s, '@');
    if (!at || strchr(at + 1, '@')) {
        return 0;
    }
    localLen = (size_t)(at - s);
    if (localLen < 1) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c <= ' ' || c == '|') {
            return 0;
        }
    }
    dot = strchr(at + 1, '.');
    if (!dot || dot == at + 1 || dot[1] == '\0') {
        return 0;
    }
    if (strlen(at + 1) < 4) {
        return 0;
    }
    if (s[n - 1] == '.' || s[n - 1] == '-' || s[n - 1] == '@') {
        return 0;
    }
    return 1;
}

/* Phone: 10 to 12 digits after ignoring spaces, dashes, brackets and
 * an optional leading '+'. */
int valid_phone(const char *s)
{
    size_t i;
    int digits = 0;
    size_t n;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if (n < 10 || n > 20) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (isdigit(c)) {
            ++digits;
            continue;
        }
        if (c == ' ' || c == '-' || c == '(' || c == ')' || c == '+') {
            continue;
        }
        return 0;
    }
    return (digits >= 10 && digits <= 12) ? 1 : 0;
}

int valid_text_field(const char *s, int minLen, int maxLen)
{
    size_t n;
    size_t i;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if ((int)n < minLen || (int)n > maxLen) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == '|') {
            return 0;
        }
    }
    return 1;
}

/* ISBN: 10 or 13 significant characters (digits, last of ISBN-10 may be
 * X).  Hyphens and spaces are tolerated, as printed on the book. */
int valid_isbn(const char *s)
{
    size_t i;
    size_t n;
    int significant = 0;

    if (!s) {
        return 0;
    }
    n = strlen(s);
    if (n < 9 || n > 23) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (isdigit(c)) {
            ++significant;
        } else if ((c == 'x' || c == 'X') && i == n - 1) {
            ++significant;
        } else if (c == '-' || c == ' ') {
            continue;
        } else {
            return 0;
        }
    }
    return (significant == 10 || significant == 13) ? 1 : 0;
}

int valid_int_range(int value, int min, int max)
{
    return (value >= min && value <= max) ? 1 : 0;
}

int copy_field(char *dst, size_t dstSize, const char *src)
{
    size_t n;

    if (!dst || !src || dstSize == 0) {
        return LIB_ERR_INVALID;
    }
    n = strlen(src);
    if (n >= dstSize) {
        return LIB_ERR_INVALID;
    }
    memcpy(dst, src, n + 1);
    return LIB_OK;
}

int contains_pipe(const char *s)
{
    return (s && strchr(s, '|')) ? 1 : 0;
}
