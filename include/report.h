/*
 * report.h  --  Dashboard statistics, reports and transaction queries.
 */

#ifndef REPORT_H
#define REPORT_H

#include "issue.h"
#include "json.h"

/* Transaction query used by the Transactions page and its CSV export. */
typedef struct {
    const char *personType;  /* "all" | "student" | "faculty"              */
    const char *status;      /* "all" | "active" | "returned" | "overdue"  */
    const char *query;       /* free text: ids, names, titles              */
    const char *fromDate;    /* "" or YYYY-MM-DD (issue date range)        */
    const char *toDate;      /* "" or YYYY-MM-DD                           */
} TxnFilter;

int  transactions_query(const TxnFilter *filter, IssueView *out, int max);

char *dashboard_json(void);              /* malloc'd JSON object          */
char *report_json(const char *type);     /* table report for the UI       */
char *report_csv(const char *type);      /* same report as CSV text       */
char *transactions_json(const TxnFilter *filter);
char *transactions_csv(const TxnFilter *filter);

#endif /* REPORT_H */
