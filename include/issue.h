/*
 * issue.h  --  Allocation records and the transaction audit log.
 *
 * issues.dat holds one Issue record per allocation (active or returned);
 * it is the authoritative transaction table.  transactions.dat holds an
 * append-only event log (ISSUE / RETURN) which drives the monthly
 * activity charts without touching historical rows.
 */

#ifndef ISSUE_H
#define ISSUE_H

#include "library.h"
#include "books.h"

#define ISSUE_TXN_LEN 20
#define ISSUE_TYPE_LEN 10     /* "student" | "faculty" */
#define ISSUE_DATE_LEN 12

#define ISSUE_ACTIVE 0
#define ISSUE_RETURNED 1

typedef struct {
    char txn[ISSUE_TXN_LEN];
    char personType[ISSUE_TYPE_LEN];
    char personId[16];
    char bookId[16];
    char issueDate[ISSUE_DATE_LEN];
    char dueDate[ISSUE_DATE_LEN];
    char returnDate[ISSUE_DATE_LEN];   /* empty while active */
    int  fine;                         /* rupees */
    int  status;                       /* ISSUE_ACTIVE / ISSUE_RETURNED */
} Issue;

#define TXN_EVENT_ISSUE 1
#define TXN_EVENT_RETURN 2
#define TXN_EVENT_REGISTER 3

typedef struct {
    char txn[ISSUE_TXN_LEN];
    int  event;
    char date[ISSUE_DATE_LEN];
    char personId[16];
    char bookId[16];
    int  fine;
} TxnLog;

typedef struct {
    char txn[ISSUE_TXN_LEN];
    char personType[ISSUE_TYPE_LEN];
    char personId[16];
    char personName[64];
    char bookId[16];
    char bookTitle[BOOK_TITLE_LEN];
    char issueDate[ISSUE_DATE_LEN];
    char dueDate[ISSUE_DATE_LEN];
    char returnDate[ISSUE_DATE_LEN];
    int  fine;
    int  status;
    int  overdueDays;
} IssueView;

int  issue_load_all(Issue *out, int max);
int  issue_find_index(const char *txn);
int  issue_find(const char *txn, Issue *out);
int  issue_count_active(void);
int  issue_count_active_for(const char *personType, const char *personId);
int  issue_has_active(const char *personType, const char *personId,
                      const char *bookId);
int  issue_next_txn(char *out, size_t outSize);
int  issue_create(const char *personType, const char *personId,
                  const char *bookId, const char *issueDate, char *txnOut);
int  issue_active_view(const char *personType, const char *personId,
                       IssueView *out, int max);
int  issue_build_view(const Issue *rec, IssueView *out);
int  txn_log_append(const Issue *rec, int event, const char *date);
int  txn_log_load_all(TxnLog *out, int max);

/* returns.c */
int  return_book(const char *txn, const char *returnDate, IssueView *out,
                 int *overdueDays, int *fine);

#endif /* ISSUE_H */
