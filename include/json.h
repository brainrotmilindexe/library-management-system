/*
 * json.h  --  Tiny growable string buffer + JSON builders.
 *
 * The C core returns JSON text to JavaScript: the browser layer never
 * re-implements business rules, it only renders what these functions
 * produce.  Keeping the builders here keeps the module code readable.
 */

#ifndef JSON_H
#define JSON_H

#include <stddef.h>

typedef struct {
    char  *data;
    size_t len;
    size_t cap;
    int    failed;
} StrBuf;

void  sb_init(StrBuf *b);
void  sb_free(StrBuf *b);
void  sb_reset(StrBuf *b);
void  sb_put(StrBuf *b, const char *s);
void  sb_putn(StrBuf *b, const char *s, size_t n);
void  sb_printf(StrBuf *b, const char *fmt, ...);
void  sb_json_string(StrBuf *b, const char *s);
void  sb_json_key(StrBuf *b, const char *key);   /* emits "key": */
char *sb_release(StrBuf *b);                     /* malloc'd C string   */

/* Standard response envelopes: {"ok":true,"message":"..","data":..}    */
char *json_ok(const char *message, const char *dataJson);
char *json_fail(const char *message);
char *json_ok_own(const char *message, char *dataJson);

#endif /* JSON_H */
