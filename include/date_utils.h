/*
 * date_utils.h  --  Calendar arithmetic used by the loan/fine logic.
 *
 * Dates are handled as (year, month, day) structures and converted to
 * a Julian-style day serial number.  That makes "due date = issue date
 * + 21 calendar days" and "overdue days = return - due" exact across
 * month boundaries, year boundaries and leap years -- no approximations.
 */

#ifndef DATE_UTILS_H
#define DATE_UTILS_H

#include "library.h"

typedef struct {
    int y;
    int m;
    int d;
} Date;

#define DATE_STR_LEN 12   /* "YYYY-MM-DD" + terminator */

int  date_parse(const char *text, Date *out);
int  date_valid_parts(int y, int m, int d);
int  date_is_leap(int y);
int  days_in_month(int y, int m);
long date_to_serial(Date d);
Date date_from_serial(long serial);
int  date_add_days(Date base, int days, Date *out);
int  date_diff_days(Date later, Date earlier);  /* later - earlier       */
int  date_compare(Date a, Date b);
int  date_format(Date d, char *out, size_t outSize);
int  date_today(Date *out);
/* "Today" as supplied by the browser clock (YYYY-MM-DD).  Using the
 * browser's local date keeps due-date and overdue calculations in step
 * with what the reader sees in the top bar.  "" restores the C clock. */
void date_set_today(const char *isoDate);
int  date_month_key(Date d, char *out, size_t outSize);  /* "YYYY-MM"   */
int  date_month_label(Date d, char *out, size_t outSize);/* "Mar 2026"  */
int  date_is_reasonable(Date d);   /* 1970-01-01 .. 2100-12-31            */

#endif /* DATE_UTILS_H */
