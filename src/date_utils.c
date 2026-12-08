/*
 * date_utils.c  --  Exact calendar arithmetic.
 *
 * The day serial number is computed with the civil-from-days algorithm
 * (proleptic Gregorian calendar), so adding 21 days to 2026-01-25 gives
 * 2026-02-15 and 2024-02-20 + 21 days gives 2024-03-12 across a leap
 * February.  No month-length tables are used for the arithmetic itself,
 * only for validation, which removes a whole class of off-by-one bugs.
 */

#include "library.h"
#include "date_utils.h"

#include <time.h>

static long days_from_civil(int y, unsigned m, unsigned d)
{
    long era;
    unsigned yoe;
    unsigned doy;
    unsigned doe;
    long yy = (long)y - (m <= 2u ? 1 : 0);

    era = (yy >= 0 ? yy : yy - 399) / 400;
    yoe = (unsigned)(yy - era * 400);
    doy = (153u * (m + (m > 2u ? (unsigned)-3 : 9u)) + 2u) / 5u + d - 1u;
    doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097L + (long)doe - 719468L;
}

static void civil_from_days(long z, int *y, int *m, int *d)
{
    long era;
    unsigned doe;
    unsigned yoe;
    unsigned yy;
    unsigned doy;
    unsigned mp;
    unsigned dd;
    unsigned mm;

    z += 719468L;
    era = (z >= 0 ? z : z - 146096L) / 146097L;
    doe = (unsigned)(z - era * 146097L);
    yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    yy = yoe + (unsigned)era * 400u;
    doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    mp = (5u * doy + 2u) / 153u;
    dd = doy - (153u * mp + 2u) / 5u + 1u;
    mm = mp + (mp < 10u ? 3u : (unsigned)-9);

    *y = (int)(yy + (mm <= 2u ? 1u : 0u));
    *m = (int)mm;
    *d = (int)dd;
}

int date_is_leap(int y)
{
    return ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)) ? 1 : 0;
}

int days_in_month(int y, int m)
{
    static const int lengths[13] = {0, 31, 28, 31, 30, 31, 30,
                                    31, 31, 30, 31, 30, 31};

    if (m < 1 || m > 12) {
        return 0;
    }
    if (m == 2 && date_is_leap(y)) {
        return 29;
    }
    return lengths[m];
}

int date_valid_parts(int y, int m, int d)
{
    if (y < 1970 || y > 2100) {
        return 0;
    }
    if (m < 1 || m > 12) {
        return 0;
    }
    if (d < 1 || d > days_in_month(y, m)) {
        return 0;
    }
    return 1;
}

int date_is_reasonable(Date d)
{
    return date_valid_parts(d.y, d.m, d.d);
}

/* Strict "YYYY-MM-DD" parser. */
int date_parse(const char *text, Date *out)
{
    int y, m, d;
    int i;

    if (!text || !out) {
        return LIB_ERR_INVALID;
    }
    if (strlen(text) != 10 || text[4] != '-' || text[7] != '-') {
        return LIB_ERR_INVALID;
    }
    for (i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!isdigit((unsigned char)text[i])) {
            return LIB_ERR_INVALID;
        }
    }
    y = (text[0] - '0') * 1000 + (text[1] - '0') * 100 +
        (text[2] - '0') * 10 + (text[3] - '0');
    m = (text[5] - '0') * 10 + (text[6] - '0');
    d = (text[8] - '0') * 10 + (text[9] - '0');

    if (!date_valid_parts(y, m, d)) {
        return LIB_ERR_INVALID;
    }
    out->y = y;
    out->m = m;
    out->d = d;
    return LIB_OK;
}

long date_to_serial(Date d)
{
    return days_from_civil(d.y, (unsigned)d.m, (unsigned)d.d);
}

Date date_from_serial(long serial)
{
    Date d;

    civil_from_days(serial, &d.y, &d.m, &d.d);
    return d;
}

int date_add_days(Date base, int days, Date *out)
{
    long serial;

    if (!out) {
        return LIB_ERR_INVALID;
    }
    serial = date_to_serial(base);
    *out = date_from_serial(serial + (long)days);
    if (!date_is_reasonable(*out)) {
        return LIB_ERR_INVALID;
    }
    return LIB_OK;
}

int date_diff_days(Date later, Date earlier)
{
    return (int)(date_to_serial(later) - date_to_serial(earlier));
}

int date_compare(Date a, Date b)
{
    long sa = date_to_serial(a);
    long sb = date_to_serial(b);

    if (sa < sb) {
        return -1;
    }
    if (sa > sb) {
        return 1;
    }
    return 0;
}

int date_format(Date d, char *out, size_t outSize)
{
    if (!out || outSize < DATE_STR_LEN) {
        return LIB_ERR_INVALID;
    }
    snprintf(out, outSize, "%04d-%02d-%02d", d.y, d.m, d.d);
    return LIB_OK;
}

static char g_today[12];

void date_set_today(const char *isoDate)
{
    Date d;

    if (isoDate && date_parse(isoDate, &d) == LIB_OK) {
        snprintf(g_today, sizeof(g_today), "%s", isoDate);
    } else {
        g_today[0] = '\0';
    }
}

int date_today(Date *out)
{
    time_t now;

    if (g_today[0] != '\0' && out) {
        return date_parse(g_today, out);
    }
    now = time(NULL);
    struct tm *lt = localtime(&now);

    if (!lt || !out) {
        return LIB_ERR_INVALID;
    }
    out->y = lt->tm_year + 1900;
    out->m = lt->tm_mon + 1;
    out->d = lt->tm_mday;
    if (!date_is_reasonable(*out)) {
        return LIB_ERR_INVALID;
    }
    return LIB_OK;
}

int date_month_key(Date d, char *out, size_t outSize)
{
    if (!out || outSize < 8) {
        return LIB_ERR_INVALID;
    }
    snprintf(out, outSize, "%04d-%02d", d.y, d.m);
    return LIB_OK;
}

int date_month_label(Date d, char *out, size_t outSize)
{
    static const char *names[13] = {"", "Jan", "Feb", "Mar", "Apr", "May",
                                    "Jun", "Jul", "Aug", "Sep", "Oct",
                                    "Nov", "Dec"};

    if (!out || outSize < 9 || d.m < 1 || d.m > 12) {
        return LIB_ERR_INVALID;
    }
    snprintf(out, outSize, "%s %d", names[d.m], d.y);
    return LIB_OK;
}
