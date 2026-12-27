/* ------------------------------------------------------------------ */
/*  lstr#xlt.c - transform operations                                 */
/*                                                                    */
/*  Translate, strip, space, copies, reverse, changestr, countstr.    */
/*  None of these functions share state; the allocator travels with   */
/*  the call and all temporary buffers are freed on the error path.   */
/*                                                                    */
/*  (c) 2026 mvslovers                                                */
/* ------------------------------------------------------------------ */

#include <string.h>
#include <ctype.h>

#include "lstr.h"

int lstr_translate(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
               const lstr_t *tableo, const lstr_t *tablei, char pad)
{
    size_t i;
    int    rc;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;

    rc = lstr_reserve(a, to, from->len);
    if (rc != LSTR_OK) return rc;

    if (tableo == NULL && tablei == NULL) {
        /* REXX default: uppercase translation. */
        for (i = 0; i < from->len; i++) {
            to->data[i] = (unsigned char)toupper(from->data[i]);
        }
    } else {
        for (i = 0; i < from->len; i++) {
            unsigned char c = from->data[i];
            const unsigned char *hit;
            unsigned char result = (unsigned char)pad;

            if (tablei != NULL && tablei->len > 0) {
                hit = (const unsigned char *)
                      memchr(tablei->data, c, tablei->len);
            } else {
                /* NULL tablei means identity: position = c. */
                hit = NULL;
            }

            if (tablei == NULL) {
                /* Identity input: look up position c in tableo. */
                if (tableo != NULL && c < tableo->len) {
                    result = tableo->data[c];
                } else {
                    result = (unsigned char)pad;
                }
            } else if (hit != NULL) {
                size_t k = (size_t)(hit - tablei->data);
                if (tableo != NULL && k < tableo->len) {
                    result = tableo->data[k];
                } else {
                    result = (unsigned char)pad;
                }
            } else {
                /* Not in tablei: pass through unchanged. */
                result = c;
            }
            to->data[i] = result;
        }
    }
    to->len = from->len;
    return LSTR_OK;
}

int lstr_strip(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
           int option, char strip_char)
{
    size_t start = 0;
    size_t end;
    size_t n;
    int    rc;
    unsigned char sc = (unsigned char)strip_char;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;
    end = from->len;

    if (option == LSTR_STRIP_LEADING || option == LSTR_STRIP_BOTH) {
        while (start < end && from->data[start] == sc) start++;
    }
    if (option == LSTR_STRIP_TRAILING || option == LSTR_STRIP_BOTH) {
        while (end > start && from->data[end - 1] == sc) end--;
    }

    n = end - start;
    rc = lstr_reserve(a, to, n);
    if (rc != LSTR_OK) return rc;
    if (n > 0) memcpy(to->data, from->data + start, n);
    to->len = n;
    return LSTR_OK;
}

/* Count the words of s and the characters in them. */
static void count_words(const lstr_t *s, size_t *words, size_t *chars)
{
    size_t i;

    *words = 0;
    *chars = 0;
    for (i = 0; i < s->len; i++) {
        if (isspace(s->data[i])) continue;
        if (i == 0 || isspace(s->data[i - 1])) (*words)++;
        (*chars)++;
    }
}

int lstr_space(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
           size_t n, char pad)
{
    size_t i;
    size_t words;
    size_t total;         /* first the characters of all words */
    int    rc;
    int    first_word = 1;
    unsigned char padb = (unsigned char)pad;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;

    /* Size the result from the number of words. An upper bound taken
     * from from->len can wrap although the result is small, as with
     * one word and a large n. */
    count_words(from, &words, &total);
    if (words > 1) {
        if (n > ((size_t)-1 - total) / (words - 1)) return LSTR_ERR_NOMEM;
        total += (words - 1) * n;
    }
    rc = lstr_reserve(a, to, total);
    if (rc != LSTR_OK) return rc;

    to->len = 0;
    i = 0;
    while (i < from->len) {
        /* Skip whitespace. */
        while (i < from->len && isspace(from->data[i])) i++;
        if (i >= from->len) break;

        if (!first_word) {
            size_t k;
            for (k = 0; k < n; k++) {
                to->data[to->len++] = padb;
            }
        }
        first_word = 0;

        /* Copy the word. */
        while (i < from->len && !isspace(from->data[i])) {
            to->data[to->len++] = from->data[i++];
        }
    }
    return LSTR_OK;
}

int lstr_copies(struct lstr_alloc *a, lstr_t *to, const lstr_t *from, size_t n)
{
    size_t total;
    size_t k;
    int    rc;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;

    if (n == 0 || from->len == 0) {
        rc = lstr_reserve(a, to, 0);
        if (rc != LSTR_OK) return rc;
        to->len = 0;
        return LSTR_OK;
    }

    if (n > (size_t)-1 / from->len) return LSTR_ERR_NOMEM;
    total = from->len * n;
    rc = lstr_reserve(a, to, total);
    if (rc != LSTR_OK) return rc;

    for (k = 0; k < n; k++) {
        memcpy(to->data + k * from->len, from->data, from->len);
    }
    to->len = total;
    return LSTR_OK;
}

int lstr_reverse(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
{
    size_t i;
    int    rc;

    if (to == NULL || from == NULL) return LSTR_ERR_BADARG;
    rc = lstr_reserve(a, to, from->len);
    if (rc != LSTR_OK) return rc;

    for (i = 0; i < from->len; i++) {
        to->data[i] = from->data[from->len - 1 - i];
    }
    to->len = from->len;
    return LSTR_OK;
}

int lstr_changestr(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
               const lstr_t *old_str, const lstr_t *new_str)
{
    /* First pass: count occurrences of old_str in from so we can
     * size 'to' in one shot. Second pass: copy with substitution. */
    size_t i;
    size_t hits = 0;
    size_t total;
    int    rc;

    if (to == NULL || from == NULL ||
        old_str == NULL || new_str == NULL) return LSTR_ERR_BADARG;

    if (old_str->len == 0 || from->len < old_str->len) {
        return lstr_copy(a, to, from);
    }

    for (i = 0; i + old_str->len <= from->len; ) {
        if (from->data[i] == old_str->data[0] &&
            memcmp(from->data + i, old_str->data, old_str->len) == 0) {
            hits++;
            i += old_str->len;
        } else {
            i++;
        }
    }

    if (hits == 0) return lstr_copy(a, to, from);

    /* new_total = from->len - hits*old->len + hits*new->len */
    total = from->len - hits * old_str->len;
    if (new_str->len > 0 && hits > ((size_t)-1 - total) / new_str->len)
        return LSTR_ERR_NOMEM;
    total += hits * new_str->len;
    rc = lstr_reserve(a, to, total);
    if (rc != LSTR_OK) return rc;

    {
        size_t src_i = 0;
        size_t dst_i = 0;
        while (src_i < from->len) {
            if (src_i + old_str->len <= from->len &&
                from->data[src_i] == old_str->data[0] &&
                memcmp(from->data + src_i, old_str->data,
                       old_str->len) == 0) {
                if (new_str->len > 0) {
                    memcpy(to->data + dst_i, new_str->data, new_str->len);
                    dst_i += new_str->len;
                }
                src_i += old_str->len;
            } else {
                to->data[dst_i++] = from->data[src_i++];
            }
        }
        to->len = dst_i;
    }
    return LSTR_OK;
}

size_t lstr_countstr(const lstr_t *needle, const lstr_t *haystack)
{
    size_t i;
    size_t count = 0;

    if (needle == NULL || haystack == NULL) return 0;
    if (needle->len == 0 || haystack->len < needle->len) return 0;

    for (i = 0; i + needle->len <= haystack->len; ) {
        if (haystack->data[i] == needle->data[0] &&
            memcmp(haystack->data + i, needle->data,
                   needle->len) == 0) {
            count++;
            i += needle->len;
        } else {
            i++;
        }
    }
    return count;
}
