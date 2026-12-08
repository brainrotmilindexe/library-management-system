/*
 * serialize.c  --  Record structures to JSON.
 */

#include "serialize.h"

void json_student(StrBuf *b, const Student *s)
{
    sb_put(b, "{");
    sb_json_key(b, "id");         sb_json_string(b, s->id);        sb_put(b, ",");
    sb_json_key(b, "name");       sb_json_string(b, s->name);      sb_put(b, ",");
    sb_json_key(b, "dept");       sb_json_string(b, s->dept);      sb_put(b, ",");
    sb_json_key(b, "year");       sb_json_string(b, s->year);      sb_put(b, ",");
    sb_json_key(b, "email");      sb_json_string(b, s->email);     sb_put(b, ",");
    sb_json_key(b, "phone");      sb_json_string(b, s->phone);     sb_put(b, ",");
    sb_json_key(b, "created");    sb_json_string(b, s->created);
    sb_put(b, "}");
}

void json_faculty(StrBuf *b, const Faculty *f)
{
    sb_put(b, "{");
    sb_json_key(b, "id");         sb_json_string(b, f->id);        sb_put(b, ",");
    sb_json_key(b, "name");       sb_json_string(b, f->name);      sb_put(b, ",");
    sb_json_key(b, "dept");       sb_json_string(b, f->dept);      sb_put(b, ",");
    sb_json_key(b, "email");      sb_json_string(b, f->email);     sb_put(b, ",");
    sb_json_key(b, "phone");      sb_json_string(b, f->phone);     sb_put(b, ",");
    sb_json_key(b, "created");    sb_json_string(b, f->created);
    sb_put(b, "}");
}

void json_book(StrBuf *b, const Book *bk)
{
    sb_put(b, "{");
    sb_json_key(b, "id");         sb_json_string(b, bk->id);       sb_put(b, ",");
    sb_json_key(b, "isbn");       sb_json_string(b, bk->isbn);     sb_put(b, ",");
    sb_json_key(b, "title");      sb_json_string(b, bk->title);    sb_put(b, ",");
    sb_json_key(b, "author");     sb_json_string(b, bk->author);   sb_put(b, ",");
    sb_json_key(b, "category");   sb_json_string(b, bk->category); sb_put(b, ",");
    sb_json_key(b, "total");      sb_printf(b, "%d", bk->total);   sb_put(b, ",");
    sb_json_key(b, "available");  sb_printf(b, "%d", bk->available); sb_put(b, ",");
    sb_json_key(b, "issued");     sb_printf(b, "%d", bk->total - bk->available);
    sb_put(b, ",");
    sb_json_key(b, "added");      sb_json_string(b, bk->added);
    sb_put(b, "}");
}

void json_issue_view(StrBuf *b, const IssueView *v)
{
    sb_put(b, "{");
    sb_json_key(b, "txn");        sb_json_string(b, v->txn);          sb_put(b, ",");
    sb_json_key(b, "personType"); sb_json_string(b, v->personType);   sb_put(b, ",");
    sb_json_key(b, "personId");   sb_json_string(b, v->personId);     sb_put(b, ",");
    sb_json_key(b, "personName"); sb_json_string(b, v->personName);   sb_put(b, ",");
    sb_json_key(b, "bookId");     sb_json_string(b, v->bookId);       sb_put(b, ",");
    sb_json_key(b, "bookTitle");  sb_json_string(b, v->bookTitle);    sb_put(b, ",");
    sb_json_key(b, "issueDate");  sb_json_string(b, v->issueDate);    sb_put(b, ",");
    sb_json_key(b, "dueDate");    sb_json_string(b, v->dueDate);      sb_put(b, ",");
    sb_json_key(b, "returnDate"); sb_json_string(b, v->returnDate);   sb_put(b, ",");
    sb_json_key(b, "fine");       sb_printf(b, "%d", v->fine);        sb_put(b, ",");
    sb_json_key(b, "status");
    sb_json_string(b, v->status == ISSUE_ACTIVE ? "active" : "returned");
    sb_put(b, ",");
    sb_json_key(b, "overdueDays"); sb_printf(b, "%d", v->overdueDays);
    sb_put(b, "}");
}

void json_settings(StrBuf *b, const Settings *s)
{
    sb_put(b, "{");
    sb_json_key(b, "libraryName");  sb_json_string(b, s->libraryName); sb_put(b, ",");
    sb_json_key(b, "studentLoanDays");  sb_printf(b, "%d", s->studentLoanDays);
    sb_put(b, ",");
    sb_json_key(b, "studentFinePerDay"); sb_printf(b, "%d", s->studentFinePerDay);
    sb_put(b, ",");
    sb_json_key(b, "facultyLoanDays");  sb_printf(b, "%d", s->facultyLoanDays);
    sb_put(b, ",");
    sb_json_key(b, "facultyFinePerDay"); sb_printf(b, "%d", s->facultyFinePerDay);
    sb_put(b, ",");
    sb_json_key(b, "maxStudentBooks");  sb_printf(b, "%d", s->maxStudentBooks);
    sb_put(b, ",");
    sb_json_key(b, "maxFacultyBooks");  sb_printf(b, "%d", s->maxFacultyBooks);
    sb_put(b, ",");
    sb_json_key(b, "updated");      sb_json_string(b, s->updated);
    sb_put(b, "}");
}
