/*
 * serialize.h  --  Record -> JSON serialisers used by the API layer.
 */

#ifndef SERIALIZE_H
#define SERIALIZE_H

#include "library.h"
#include "json.h"
#include "student.h"
#include "faculty.h"
#include "books.h"
#include "issue.h"

void json_student(StrBuf *b, const Student *s);
void json_faculty(StrBuf *b, const Faculty *f);
void json_book(StrBuf *b, const Book *bk);
void json_issue_view(StrBuf *b, const IssueView *v);
void json_settings(StrBuf *b, const Settings *s);

#endif /* SERIALIZE_H */
