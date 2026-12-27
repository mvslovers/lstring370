/* ------------------------------------------------------------------ */
/*  lstr.h - Length-prefixed string library for MVS 3.8j              */
/*                                                                    */
/*  All strings are length-prefixed lstr_t records with explicit      */
/*  capacity and an injectable allocator. Functions never call        */
/*  malloc/free directly; growth and release go through the           */
/*  lstr_alloc the caller passes in.                                  */
/*                                                                    */
/*  Every public function carries an asm() alias: an external name    */
/*  is cut to 8 characters, so lstr_substr and lstr_subword would     */
/*  both become LSTR@SUB.                                             */
/*                                                                    */
/*  (c) 2026 mvslovers                                                */
/* ------------------------------------------------------------------ */

#ifndef LSTR_H
#define LSTR_H

#include <stddef.h>
#include <stdio.h>
#include "lstralloc.h"

/* ================================================================== */
/*  String record                                                     */
/* ================================================================== */

struct lstr {
    unsigned char *data;    /* data pointer (not NUL-terminated)    */
    size_t         len;     /* live length in bytes                 */
    size_t         cap;     /* allocated capacity in bytes          */
};
typedef struct lstr  lstr_t;

/* ================================================================== */
/*  Return codes                                                      */
/* ================================================================== */

#define LSTR_OK              0
#define LSTR_ERR_NOMEM      20  /* allocator returned NULL, or the  */
                                /* result is too large for size_t   */
#define LSTR_ERR_BADARG     21  /* NULL pointer where non-NULL req  */

/* ================================================================== */
/*  Macros                                                            */
/* ================================================================== */

#define lstr_len(s)    ((s)->len)
#define lstr_cap(s)    ((s)->cap)
#define lstr_data(s)   ((s)->data)
#define lstr_init(s)   do { (s)->data = NULL; (s)->len = 0; \
                            (s)->cap = 0; } while (0)

/* ================================================================== */
/*  Core operations (lstr#cor.c)                                      */
/* ================================================================== */

/* Ensure s has at least 'need' bytes of capacity. Grows by doubling
 * with a minimum of 16 bytes. On growth, existing content (up to
 * s->len bytes) is preserved. Returns LSTR_OK or LSTR_ERR_NOMEM.
 * The doubling ends at the largest power of two in size_t (2 GB on
 * MVS): a larger 'need' is LSTR_ERR_NOMEM, and the allocator is not
 * called. The same holds for every function that returns a string. */
int lstr_reserve(struct lstr_alloc *a, lstr_t *s, size_t need)
    asm("LSTRRESV");

/* Release the buffer of s. After lstr_free, s is reset to the
 * zero-initialized state and may be reused. */
void lstr_free(struct lstr_alloc *a, lstr_t *s)
    asm("LSTRFREE");

/* Copy a NUL-terminated C string into s, replacing previous content.
 * Returns LSTR_OK or LSTR_ERR_NOMEM. */
int lstr_set_cstr(struct lstr_alloc *a, lstr_t *s, const char *src)
    asm("LSTRSETC");

/* Copy from one lstr_t into another, replacing previous content. */
int lstr_copy(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRCOPY");

/* Append a NUL-terminated C string to s. */
int lstr_append_cstr(struct lstr_alloc *a, lstr_t *s, const char *src)
    asm("LSTRAPPC");

/* Append the contents of one lstr_t to another. */
int lstr_append(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRAPPD");

/* Translate s to upper / lower case in place, EBCDIC-aware via
 * <ctype.h> from libc370. Both are no-ops when len == 0. */
void lstr_upper(lstr_t *s)
    asm("LSTRUPPR");
void lstr_lower(lstr_t *s)
    asm("LSTRLOWR");

/* ================================================================== */
/*  Substring / Position (lstr#sub.c)                                 */
/*                                                                    */
/*  Position arguments are 1-based to match REXX conventions.         */
/*  The output `to` and the input string(s) must be distinct          */
/*  lstr_t instances; aliasing is not supported.                      */
/* ================================================================== */

/* Sentinel meaning "from start to end of string". */
#define LSTR_REST  ((size_t)-1)

int lstr_substr(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                size_t start, size_t len, char pad)
    asm("LSTRSUBS");
int lstr_left(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
              size_t len, char pad)
    asm("LSTRLEFT");
int lstr_right(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
               size_t len, char pad)
    asm("LSTRRGHT");
int lstr_center(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                size_t len, char pad)
    asm("LSTRCNTR");
int lstr_insert(struct lstr_alloc *a, lstr_t *to, const lstr_t *ins,
                const lstr_t *target, size_t pos, char pad)
    asm("LSTRINSR");
int lstr_overlay(struct lstr_alloc *a, lstr_t *to, const lstr_t *ins,
                 const lstr_t *target, size_t pos, char pad)
    asm("LSTROVLY");
int lstr_delstr(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                size_t start, size_t len)
    asm("LSTRDELS");

/* ================================================================== */
/*  Word operations (lstr#wrd.c)                                      */
/*                                                                    */
/*  Words are maximal runs of non-whitespace separated by one or      */
/*  more whitespace characters. Whitespace classification uses        */
/*  isspace() from <ctype.h>, so the rules are EBCDIC-correct on      */
/*  MVS via libc370. Word indices are 1-based.                        */
/* ================================================================== */

int lstr_word(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
              size_t n)
    asm("LSTRWORD");
size_t lstr_words(const lstr_t *s)
    asm("LSTRWRDS");
int lstr_subword(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                 size_t n, size_t count)
    asm("LSTRSUBW");
size_t lstr_wordindex(const lstr_t *s, size_t n)
    asm("LSTRWIDX");
size_t lstr_wordlength(const lstr_t *s, size_t n)
    asm("LSTRWLEN");
size_t lstr_wordpos(const lstr_t *phrase, const lstr_t *s, size_t start)
    asm("LSTRWPOS");
int lstr_delword(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                 size_t n, size_t count)
    asm("LSTRDELW");

/* ================================================================== */
/*  Search / Compare (lstr#srch.c)                                    */
/*                                                                    */
/*  Positions are 1-based. A return value of 0 means "not found".     */
/* ================================================================== */

/* Find the first occurrence of needle in haystack starting at the
 * 1-based position 'start'. Returns the 1-based position of the
 * match, or 0 if not found. An empty needle always returns 0. */
size_t lstr_pos(const lstr_t *needle, const lstr_t *haystack,
                size_t start)
    asm("LSTRPOS");

/* Alias for lstr_pos matching REXX INDEX semantics. */
size_t lstr_index(const lstr_t *needle, const lstr_t *haystack,
                  size_t start)
    asm("LSTRINDX");

/* Find the last occurrence of needle in haystack at or before the
 * 1-based position 'start'. If start is 0, search the whole string. */
size_t lstr_lastpos(const lstr_t *needle, const lstr_t *haystack,
                    size_t start)
    asm("LSTRLPOS");

/* Verify mode for lstr_verify. */
#define LSTR_VERIFY_NOMATCH   0   /* default: find first char NOT in ref   */
#define LSTR_VERIFY_MATCH     1   /* 'M': find first char that IS in ref   */

/* Find the 1-based position of the first character of 'from' (starting
 * at 'start') that is / is-not present in 'ref'. Returns 0 if every
 * character matches the criterion. */
size_t lstr_verify(const lstr_t *from, const lstr_t *ref, int mode,
                   size_t start)
    asm("LSTRVRFY");

/* REXX ABBREV semantics: returns non-zero (truthy) if 'info' is a
 * leading substring of 'long_str' and its length is at least 'min'.
 * If min == 0, min defaults to info->len (any non-empty prefix counts). */
int lstr_abbrev(const lstr_t *long_str, const lstr_t *info, size_t min)
    asm("LSTRABBR");

/* Compare two strings, padding the shorter one with 'pad'. Returns 0
 * if the (possibly padded) contents are equal, else the 1-based
 * position of the first differing byte. */
size_t lstr_compare(const lstr_t *s1, const lstr_t *s2, char pad)
    asm("LSTRCOMP");

/* ================================================================== */
/*  Transform (lstr#xlt.c)                                            */
/* ================================================================== */

/* Translate characters in `from` by mapping through (tablei, tableo).
 * For each byte b in from: look up b in tablei; if found at offset k
 * and k < tableo->len, replace with tableo->data[k]; otherwise
 * replace with pad. If tablei is NULL, a full 256-byte identity map
 * is assumed. If tableo is NULL, the default is REXX-style uppercase
 * (tolower -> toupper is applied when tableo and tablei are both
 * NULL). */
int lstr_translate(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                   const lstr_t *tableo, const lstr_t *tablei, char pad)
    asm("LSTRXLAT");

/* Strip mode options. */
#define LSTR_STRIP_BOTH     'B'
#define LSTR_STRIP_LEADING  'L'
#define LSTR_STRIP_TRAILING 'T'

/* Remove leading/trailing occurrences of `strip_char` from `from`.
 * option is LSTR_STRIP_BOTH / LSTR_STRIP_LEADING / LSTR_STRIP_TRAILING. */
int lstr_strip(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
               int option, char strip_char)
    asm("LSTRSTRP");

/* Normalise whitespace: strip leading/trailing whitespace and replace
 * each interior run of whitespace with exactly n copies of pad. */
int lstr_space(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
               size_t n, char pad)
    asm("LSTRSPAC");

/* Concatenate `from` with itself `n` times. */
int lstr_copies(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                size_t n)
    asm("LSTRCPYS");

/* Reverse the bytes of `from` into `to`. */
int lstr_reverse(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRREVS");

/* Replace every non-overlapping occurrence of `old_str` in `from`
 * with `new_str`. An empty old_str copies from unchanged. */
int lstr_changestr(struct lstr_alloc *a, lstr_t *to, const lstr_t *from,
                   const lstr_t *old_str, const lstr_t *new_str)
    asm("LSTRCHGS");

/* Count non-overlapping occurrences of `needle` in `haystack`. */
size_t lstr_countstr(const lstr_t *needle, const lstr_t *haystack)
    asm("LSTRCNTS");

/* ================================================================== */
/*  Base conversion (lstr#cvt.c)                                      */
/*                                                                    */
/*  C2X / X2C   character <-> hex digits                              */
/*  C2D / D2C   character <-> decimal digit string                    */
/*  D2X / X2D   decimal digit string <-> hex digits                   */
/*  B2X / X2B   binary bits <-> hex digits                            */
/*                                                                    */
/*  Numeric conversions (C2D/D2C/D2X/X2D) use 'long' as the           */
/*  intermediate integer and are bounded by sizeof(long). The         */
/*  rexx370 arithmetic engine (WP-20) will layer arbitrary-precision  */
/*  variants on top when needed.                                      */
/* ================================================================== */

int lstr_c2x(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRC2X");
int lstr_x2c(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRX2C");
int lstr_c2d(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRC2D");
int lstr_d2c(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRD2C");
int lstr_d2x(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRD2X");
int lstr_x2d(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRX2D");
int lstr_b2x(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRB2X");
int lstr_x2b(struct lstr_alloc *a, lstr_t *to, const lstr_t *from)
    asm("LSTRX2B");

/* ================================================================== */
/*  Output (lstr#fmt.c)                                               */
/*                                                                    */
/*  NOTE: the REXX FORMAT() built-in is deliberately                  */
/*  NOT part of lstring370. It depends on the NUMERIC DIGITS/FORM     */
/*  settings of the running REXX environment and belongs in the       */
/*  rexx370 arithmetic engine (WP-20), where the per-environment      */
/*  wkbi_digits / wkbi_form context is available.                     */
/* ================================================================== */

/* Write the contents of s to stream. Returns the number of bytes
 * written, or a negative value on error. */
int lstr_print(FILE *stream, const lstr_t *s)
    asm("LSTRPRNT");

#endif /* LSTR_H */
