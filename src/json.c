/*
 * json.c  --  Growable string buffer and JSON response envelopes.
 *
 * Written in plain C so that no JavaScript library has to build the
 * data the C core reports.  Strings are escaped properly, so library
 * names containing quotes or backslashes cannot break the output.
 */

#include "library.h"
#include "json.h"

#include <stdarg.h>

#define SB_INITIAL 256

void sb_init(StrBuf *b)
{
    b->data = (char *)malloc(SB_INITIAL);
    b->len = 0;
    b->cap = SB_INITIAL;
    b->failed = 0;
    if (b->data) {
        b->data[0] = '\0';
    } else {
        b->failed = 1;
    }
}

void sb_free(StrBuf *b)
{
    if (b) {
        free(b->data);
        b->data = NULL;
        b->len = 0;
        b->cap = 0;
    }
}

void sb_reset(StrBuf *b)
{
    b->len = 0;
    if (b->data) {
        b->data[0] = '\0';
    }
}

static int sb_reserve(StrBuf *b, size_t extra)
{
    size_t need = b->len + extra + 1;
    char *grown;
    size_t newCap;

    if (b->failed) {
        return 0;
    }
    if (need <= b->cap) {
        return 1;
    }
    newCap = b->cap;
    while (newCap < need) {
        newCap *= 2;
    }
    grown = (char *)realloc(b->data, newCap);
    if (!grown) {
        b->failed = 1;
        return 0;
    }
    b->data = grown;
    b->cap = newCap;
    return 1;
}

void sb_putn(StrBuf *b, const char *s, size_t n)
{
    if (!s || !sb_reserve(b, n)) {
        return;
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

void sb_put(StrBuf *b, const char *s)
{
    if (s) {
        sb_putn(b, s, strlen(s));
    }
}

void sb_printf(StrBuf *b, const char *fmt, ...)
{
    char stack[512];
    va_list ap;
    int written;

    va_start(ap, fmt);
    written = vsnprintf(stack, sizeof(stack), fmt, ap);
    va_end(ap);

    if (written < 0) {
        b->failed = 1;
        return;
    }
    if ((size_t)written < sizeof(stack)) {
        sb_putn(b, stack, (size_t)written);
        return;
    }
    /* Rare: longer than the scratch buffer. */
    {
        char *heap = (char *)malloc((size_t)written + 1);
        if (!heap) {
            b->failed = 1;
            return;
        }
        va_start(ap, fmt);
        vsnprintf(heap, (size_t)written + 1, fmt, ap);
        va_end(ap);
        sb_putn(b, heap, (size_t)written);
        free(heap);
    }
}

/* Emit a properly escaped JSON string literal. */
void sb_json_string(StrBuf *b, const char *s)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");

    sb_put(b, "\"");
    while (*p) {
        switch (*p) {
        case '"':  sb_put(b, "\\\""); break;
        case '\\': sb_put(b, "\\\\"); break;
        case '\n': sb_put(b, "\\n");  break;
        case '\r': sb_put(b, "\\r");  break;
        case '\t': sb_put(b, "\\t");  break;
        case '\b': sb_put(b, "\\b");  break;
        case '\f': sb_put(b, "\\f");  break;
        default:
            if (*p < 0x20) {
                sb_printf(b, "\\u%04x", (unsigned)*p);
            } else {
                sb_putn(b, (const char *)p, 1);
            }
        }
        ++p;
    }
    sb_put(b, "\"");
}

void sb_json_key(StrBuf *b, const char *key)
{
    sb_json_string(b, key);
    sb_put(b, ":");
}

char *sb_release(StrBuf *b)
{
    char *out;

    if (b->failed || !b->data) {
        sb_free(b);
        out = (char *)malloc(3);
        if (out) {
            strcpy(out, "{}");
        }
        return out;
    }
    out = b->data;
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
    return out;
}

char *json_ok_own(const char *message, char *dataJson)
{
    StrBuf b;

    sb_init(&b);
    sb_put(&b, "{\"ok\":true,\"message\":");
    sb_json_string(&b, message ? message : "OK");
    sb_put(&b, ",\"data\":");
    sb_put(&b, dataJson ? dataJson : "null");
    sb_put(&b, "}");
    free(dataJson);
    return sb_release(&b);
}

char *json_ok(const char *message, const char *dataJson)
{
    StrBuf b;

    sb_init(&b);
    sb_put(&b, "{\"ok\":true,\"message\":");
    sb_json_string(&b, message ? message : "OK");
    sb_put(&b, ",\"data\":");
    sb_put(&b, dataJson ? dataJson : "null");
    sb_put(&b, "}");
    return sb_release(&b);
}

char *json_fail(const char *message)
{
    StrBuf b;

    sb_init(&b);
    sb_put(&b, "{\"ok\":false,\"message\":");
    sb_json_string(&b, message ? message : "Operation failed");
    sb_put(&b, ",\"data\":null}");
    return sb_release(&b);
}
