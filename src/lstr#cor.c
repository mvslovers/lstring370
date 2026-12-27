/* ------------------------------------------------------------------ */
/*  lstr#cor.c - lstring370 core operations                           */
/*                                                                    */
/*  This module is the only place where the injected allocator's      */
/*  alloc/dealloc callbacks are invoked. All other lstring370         */
/*  modules grow and release buffers through lstr_reserve and         */
/*  lstr_free from here.                                              */
/*                                                                    */
/*  (c) 2026 mvslovers                                                */
/* ------------------------------------------------------------------ */

#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "lstr.h"
#include "lstralloc.h"

/* ------------------------------------------------------------------ */
/*  Default allocator (malloc/free)                                   */
/* ------------------------------------------------------------------ */

static void *default_alloc(size_t size, void *ctx)
{
    (void)ctx;
    return malloc(size);
}

static void default_dealloc(void *ptr, size_t size, void *ctx)
{
    (void)size;
    (void)ctx;
    free(ptr);
}

/* The default allocator is a static struct of function pointers.
 * Function pointers are immutable; sharing the struct between
 * threads / environments is reentrancy-safe. */
static struct lstr_alloc default_allocator = {
    default_alloc,
    default_dealloc,
    NULL
};

struct lstr_alloc *lstr_default_alloc(void)
{
    return &default_allocator;
}

/* ------------------------------------------------------------------ */
/*  Capacity management                                               */
/* ------------------------------------------------------------------ */

/* Minimum allocation: small enough not to waste space on tiny
 * strings, large enough to avoid a regrow on the very next byte. */
#define LSTR_MIN_CAPACITY 16

/* The largest capacity round_capacity() can reach by doubling: the
 * largest power of two in size_t, 2 GB on MVS. Above it the doubling
 * wraps to 0 and never gets there. */
#define LSTR_MAX_CAPACITY (((size_t)-1 >> 1) + 1)

static size_t round_capacity(size_t need)
{
    size_t cap = LSTR_MIN_CAPACITY;
    while (cap < need) {
        cap *= 2;
    }
    return cap;
}

int lstr_reserve(struct lstr_alloc *a, lstr_t *s, size_t need)
{
    unsigned char *new_buf;
    size_t         new_cap;

    if (a == NULL || s == NULL) return LSTR_ERR_BADARG;
    if (need <= s->cap) return LSTR_OK;
    if (need > LSTR_MAX_CAPACITY) return LSTR_ERR_NOMEM;

    new_cap = round_capacity(need);
    new_buf = (unsigned char *)(*a->alloc)(new_cap, a->ctx);
    if (new_buf == NULL) return LSTR_ERR_NOMEM;

    if (s->data != NULL) {
        if (s->len > 0) {
            memcpy(new_buf, s->data, s->len);
        }
        (*a->dealloc)(s->data, s->cap, a->ctx);
    }

    s->data   = new_buf;
    s->cap = new_cap;
    return LSTR_OK;
}

void lstr_free(struct lstr_alloc *a, lstr_t *s)
{
    if (s == NULL) return;
    if (s->data != NULL && a != NULL) {
        (*a->dealloc)(s->data, s->cap, a->ctx);
    }
    lstr_init(s);
}

/* ------------------------------------------------------------------ */
/*  Copy / concatenate                                                */
/* ------------------------------------------------------------------ */

int lstr_set_cstr(struct lstr_alloc *a, lstr_t *s, const char *src)
{
    size_t n;
    int    rc;

    if (s == NULL || src == NULL) return LSTR_ERR_BADARG;
    n = strlen(src);
    rc = lstr_reserve(a, s, n);
    if (rc != LSTR_OK) return rc;
    if (n > 0) memcpy(s->data, src, n);
    s->len = n;
    return LSTR_OK;
}

int lstr_copy(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
{
    int rc;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;
    rc = lstr_reserve(a, to, from->len);
    if (rc != LSTR_OK) return rc;
    if (from->len > 0) memcpy(to->data, from->data, from->len);
    to->len = from->len;
    return LSTR_OK;
}

int lstr_append_cstr(struct lstr_alloc *a, lstr_t *s, const char *src)
{
    size_t n;
    int    rc;

    if (s == NULL || src == NULL) return LSTR_ERR_BADARG;
    n = strlen(src);
    if (n == 0) return LSTR_OK;
    if (n > (size_t)-1 - s->len) return LSTR_ERR_NOMEM;
    rc = lstr_reserve(a, s, s->len + n);
    if (rc != LSTR_OK) return rc;
    memcpy(s->data + s->len, src, n);
    s->len += n;
    return LSTR_OK;
}

int lstr_append(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
{
    int rc;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;
    if (from->len == 0) return LSTR_OK;
    if (from->len > (size_t)-1 - to->len) return LSTR_ERR_NOMEM;
    rc = lstr_reserve(a, to, to->len + from->len);
    if (rc != LSTR_OK) return rc;
    memcpy(to->data + to->len, from->data, from->len);
    to->len += from->len;
    return LSTR_OK;
}

/* ------------------------------------------------------------------ */
/*  Case translation (EBCDIC-aware via <ctype.h>)                     */
/* ------------------------------------------------------------------ */

void lstr_upper(lstr_t *s)
{
    size_t i;
    if (s == NULL || s->data == NULL) return;
    for (i = 0; i < s->len; i++) {
        s->data[i] = (unsigned char)toupper(s->data[i]);
    }
}

void lstr_lower(lstr_t *s)
{
    size_t i;
    if (s == NULL || s->data == NULL) return;
    for (i = 0; i < s->len; i++) {
        s->data[i] = (unsigned char)tolower(s->data[i]);
    }
}
