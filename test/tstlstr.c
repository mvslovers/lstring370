/* ------------------------------------------------------------------ */
/*  tstlstr.c - lstring370 unit tests                                 */
/*                                                                    */
/*  Built and run by mbt: `mbt test` on the host, `mbt test --mvs`    */
/*  on MVS. [test.TSTLSTR] in mbt.toml links it with src/lstr#*.c.    */
/*                                                                    */
/*  (c) 2026 mvslovers                                                */
/* ------------------------------------------------------------------ */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "lstr.h"
#include "lstralloc.h"

static int tests_run    = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define CHECK(cond, msg) \
    do { \
        tests_run++; \
        if (cond) { \
            tests_passed++; \
            printf("  PASS: %s\n", msg); \
        } else { \
            tests_failed++; \
            printf("  FAIL: %s\n", msg); \
        } \
    } while (0)

/* ------------------------------------------------------------------ */
/*  Tracking allocator (lets us verify allocator injection actually   */
/*  goes through the consumer's callbacks instead of malloc/free)     */
/* ------------------------------------------------------------------ */

struct track_state {
    int alloc_calls;
    int dealloc_calls;
    size_t bytes_live;
};

static void *track_alloc(size_t size, void *ctx)
{
    struct track_state *st = (struct track_state *)ctx;
    void *p = malloc(size);
    if (p != NULL) {
        st->alloc_calls++;
        st->bytes_live += size;
    }
    return p;
}

static void track_dealloc(void *ptr, size_t size, void *ctx)
{
    struct track_state *st = (struct track_state *)ctx;
    if (ptr != NULL) {
        st->dealloc_calls++;
        st->bytes_live -= size;
        free(ptr);
    }
}

/* ------------------------------------------------------------------ */
/*  Tests                                                             */
/* ------------------------------------------------------------------ */

static int lstr_eq_cstr(const lstr_t *s, const char *cstr)
{
    size_t n = strlen(cstr);
    if (s->len != n) return 0;
    return memcmp(s->data, cstr, n) == 0;
}

static void test_default_alloc(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;
    int rc;

    printf("\n--- Test: default allocator end-to-end ---\n");

    lstr_init(&s);
    rc = lstr_set_cstr(a, &s, "hello");
    CHECK(rc == LSTR_OK, "lstr_set_cstr returns OK");
    CHECK(s.len == 5, "len == 5");
    CHECK(s.cap >= 5, "capacity >= 5");
    CHECK(lstr_eq_cstr(&s, "hello"), "content == 'hello'");

    rc = lstr_append_cstr(a, &s, " world");
    CHECK(rc == LSTR_OK, "lstr_append_cstr returns OK");
    CHECK(lstr_eq_cstr(&s, "hello world"), "content == 'hello world'");

    lstr_free(a, &s);
    CHECK(s.data == NULL && s.len == 0 && s.cap == 0,
          "lstr_free resets the struct");
}

static void test_growth(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;
    int  i;
    int  rc;

    printf("\n--- Test: capacity grows on append ---\n");

    lstr_init(&s);
    rc = lstr_set_cstr(a, &s, "");
    CHECK(rc == LSTR_OK, "lstr_set_cstr of empty returns OK");

    for (i = 0; i < 100; i++) {
        rc = lstr_append_cstr(a, &s, "ab");
        if (rc != LSTR_OK) break;
    }
    CHECK(i == 100, "100 lstr_append_cstr calls succeeded");
    CHECK(s.len == 200, "final len == 200");
    CHECK(s.cap >= 200, "capacity >= 200");

    /* Spot-check content */
    CHECK(s.data[0] == 'a' && s.data[1] == 'b' &&
          s.data[198] == 'a' && s.data[199] == 'b',
          "first and last bytes correct");

    lstr_free(a, &s);
}

static void test_strcpy_strcat(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t a_str;
    lstr_t b_str;
    int rc;

    printf("\n--- Test: lstr_copy / lstr_append ---\n");

    lstr_init(&a_str);
    lstr_init(&b_str);

    lstr_set_cstr(a, &a_str, "foo");
    lstr_set_cstr(a, &b_str, "bar");

    rc = lstr_append(a, &a_str, &b_str);
    CHECK(rc == LSTR_OK, "lstr_append returns OK");
    CHECK(lstr_eq_cstr(&a_str, "foobar"), "a == 'foobar'");
    CHECK(lstr_eq_cstr(&b_str, "bar"),    "b unchanged");

    rc = lstr_copy(a, &b_str, &a_str);
    CHECK(rc == LSTR_OK, "lstr_copy returns OK");
    CHECK(lstr_eq_cstr(&b_str, "foobar"), "b == 'foobar'");
    CHECK(lstr_eq_cstr(&a_str, "foobar"), "a unchanged");

    lstr_free(a, &a_str);
    lstr_free(a, &b_str);
}

static void test_case(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;

    printf("\n--- Test: lstr_upper / lstr_lower ---\n");

    lstr_init(&s);
    lstr_set_cstr(a, &s, "Hello, World!");

    lstr_upper(&s);
    CHECK(lstr_eq_cstr(&s, "HELLO, WORLD!"), "lstr_upper");

    lstr_lower(&s);
    CHECK(lstr_eq_cstr(&s, "hello, world!"), "lstr_lower");

    lstr_free(a, &s);
}

static void test_injected_allocator(void)
{
    struct track_state st;
    struct lstr_alloc  alloc;
    lstr_t s;

    printf("\n--- Test: injected allocator routes through callbacks ---\n");

    st.alloc_calls   = 0;
    st.dealloc_calls = 0;
    st.bytes_live    = 0;

    alloc.alloc   = track_alloc;
    alloc.dealloc = track_dealloc;
    alloc.ctx     = &st;

    lstr_init(&s);
    lstr_set_cstr(&alloc, &s, "tracked");

    CHECK(st.alloc_calls == 1, "1 alloc call after first lstr_set_cstr");
    CHECK(st.dealloc_calls == 0, "0 dealloc calls yet");
    CHECK(st.bytes_live > 0, "live bytes accounted");

    /* Force a regrow by appending a long string. */
    lstr_append_cstr(&alloc, &s,
                     " and a much longer suffix to force a regrow");

    CHECK(st.alloc_calls >= 2, ">=2 allocs after regrow");
    CHECK(st.dealloc_calls >= 1, ">=1 dealloc from old buffer");

    lstr_free(&alloc, &s);

    CHECK(st.bytes_live == 0,
          "all bytes deallocated after lstr_free (no leaks)");
    CHECK(st.alloc_calls == st.dealloc_calls,
          "alloc count matches dealloc count");
}

/* ------------------------------------------------------------------ */
/*  lstr#sub.c tests                                                  */
/* ------------------------------------------------------------------ */

static void test_substr(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_substr ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "Hello, World");

    lstr_substr(a, &t, &s, 1, 5, ' ');
    CHECK(lstr_eq_cstr(&t, "Hello"), "lstr_substr(1,5) = 'Hello'");

    lstr_substr(a, &t, &s, 8, 5, ' ');
    CHECK(lstr_eq_cstr(&t, "World"), "lstr_substr(8,5) = 'World'");

    lstr_substr(a, &t, &s, 8, LSTR_REST, ' ');
    CHECK(lstr_eq_cstr(&t, "World"), "lstr_substr(8,REST) = 'World'");

    lstr_substr(a, &t, &s, 10, 5, '*');
    CHECK(lstr_eq_cstr(&t, "rld**"), "lstr_substr(10,5) pads past end");

    lstr_substr(a, &t, &s, 20, 3, '.');
    CHECK(lstr_eq_cstr(&t, "..."), "lstr_substr past end is all pad");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_left_right_center(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_left / lstr_right / lstr_center ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "abc");

    lstr_left(a, &t, &s, 5, '.');
    CHECK(lstr_eq_cstr(&t, "abc.."), "lstr_left pad");
    lstr_left(a, &t, &s, 2, '.');
    CHECK(lstr_eq_cstr(&t, "ab"),    "lstr_left truncate");

    lstr_right(a, &t, &s, 5, '.');
    CHECK(lstr_eq_cstr(&t, "..abc"), "lstr_right pad");
    lstr_right(a, &t, &s, 2, '.');
    CHECK(lstr_eq_cstr(&t, "bc"),    "lstr_right truncate");

    lstr_center(a, &t, &s, 7, '.');
    CHECK(lstr_eq_cstr(&t, "..abc.."), "lstr_center pad even");
    lstr_center(a, &t, &s, 6, '.');
    CHECK(lstr_eq_cstr(&t, ".abc.."),  "lstr_center pad uneven");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_insert_overlay(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t ins, tgt, t;

    printf("\n--- Test: lstr_insert / lstr_overlay ---\n");

    lstr_init(&ins); lstr_init(&tgt); lstr_init(&t);
    lstr_set_cstr(a, &tgt, "abcdef");
    lstr_set_cstr(a, &ins, "XYZ");

    lstr_insert(a, &t, &ins, &tgt, 0, ' ');
    CHECK(lstr_eq_cstr(&t, "XYZabcdef"), "lstr_insert at 0 (start)");

    lstr_insert(a, &t, &ins, &tgt, 3, ' ');
    CHECK(lstr_eq_cstr(&t, "abcXYZdef"), "lstr_insert after pos 3");

    lstr_insert(a, &t, &ins, &tgt, 6, ' ');
    CHECK(lstr_eq_cstr(&t, "abcdefXYZ"), "lstr_insert after pos 6 (end)");

    lstr_insert(a, &t, &ins, &tgt, 9, '.');
    CHECK(lstr_eq_cstr(&t, "abcdef...XYZ"),
          "lstr_insert past end pads target");

    lstr_overlay(a, &t, &ins, &tgt, 2, ' ');
    CHECK(lstr_eq_cstr(&t, "aXYZef"), "lstr_overlay at pos 2");

    lstr_overlay(a, &t, &ins, &tgt, 5, ' ');
    CHECK(lstr_eq_cstr(&t, "abcdXYZ"), "lstr_overlay extends past end");

    lstr_overlay(a, &t, &ins, &tgt, 9, '.');
    CHECK(lstr_eq_cstr(&t, "abcdef..XYZ"),
          "lstr_overlay past end pads gap");

    lstr_free(a, &ins); lstr_free(a, &tgt); lstr_free(a, &t);
}

static void test_delstr(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_delstr ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "abcdefghij");

    lstr_delstr(a, &t, &s, 4, 3);
    CHECK(lstr_eq_cstr(&t, "abcghij"), "lstr_delstr(4,3)");

    lstr_delstr(a, &t, &s, 1, 5);
    CHECK(lstr_eq_cstr(&t, "fghij"),   "lstr_delstr from start");

    lstr_delstr(a, &t, &s, 6, LSTR_REST);
    CHECK(lstr_eq_cstr(&t, "abcde"),   "lstr_delstr to end");

    lstr_delstr(a, &t, &s, 20, 5);
    CHECK(lstr_eq_cstr(&t, "abcdefghij"),
          "lstr_delstr past end leaves string unchanged");

    /* start - 1 + len wraps here; the result still fits. */
    lstr_set_cstr(a, &s, "abcdef");
    CHECK(lstr_delstr(a, &t, &s, 3, (size_t)-2) == LSTR_OK &&
          lstr_eq_cstr(&t, "ab"),
          "lstr_delstr with a length just below LSTR_REST");

    lstr_free(a, &s); lstr_free(a, &t);
}

/* ------------------------------------------------------------------ */
/*  lstr#wrd.c tests                                                  */
/* ------------------------------------------------------------------ */

static void test_words(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_words / lstr_word ---\n");

    lstr_init(&s); lstr_init(&t);

    lstr_set_cstr(a, &s, "  the quick   brown fox  ");
    CHECK(lstr_words(&s) == 4,
          "lstr_words counts 4 words ignoring whitespace");

    lstr_word(a, &t, &s, 1);
    CHECK(lstr_eq_cstr(&t, "the"),   "lstr_word(1)='the'");
    lstr_word(a, &t, &s, 3);
    CHECK(lstr_eq_cstr(&t, "brown"), "lstr_word(3)='brown'");
    lstr_word(a, &t, &s, 4);
    CHECK(lstr_eq_cstr(&t, "fox"),   "lstr_word(4)='fox'");
    lstr_word(a, &t, &s, 5);
    CHECK(t.len == 0, "lstr_word(5)=''");

    lstr_set_cstr(a, &s, "");
    CHECK(lstr_words(&s) == 0, "lstr_words('')==0");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_subword(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_subword ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "the quick brown fox jumps");

    lstr_subword(a, &t, &s, 2, 2);
    CHECK(lstr_eq_cstr(&t, "quick brown"), "lstr_subword(2,2)");

    lstr_subword(a, &t, &s, 3, LSTR_REST);
    CHECK(lstr_eq_cstr(&t, "brown fox jumps"),
          "lstr_subword(3,REST)");

    lstr_subword(a, &t, &s, 1, 1);
    CHECK(lstr_eq_cstr(&t, "the"), "lstr_subword(1,1)");

    lstr_subword(a, &t, &s, 10, 5);
    CHECK(t.len == 0, "lstr_subword past end is empty");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_word_index_length(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;

    printf("\n--- Test: lstr_wordindex / lstr_wordlength ---\n");

    lstr_init(&s);
    lstr_set_cstr(a, &s, "  ab  cdef gh");

    CHECK(lstr_wordindex(&s, 1) == 3, "lstr_wordindex(1)==3");
    CHECK(lstr_wordindex(&s, 2) == 7, "lstr_wordindex(2)==7");
    CHECK(lstr_wordindex(&s, 3) == 12, "lstr_wordindex(3)==12");
    CHECK(lstr_wordindex(&s, 4) == 0, "lstr_wordindex(4)==0 (none)");

    CHECK(lstr_wordlength(&s, 1) == 2, "lstr_wordlength(1)==2");
    CHECK(lstr_wordlength(&s, 2) == 4, "lstr_wordlength(2)==4");
    CHECK(lstr_wordlength(&s, 4) == 0, "lstr_wordlength(4)==0");

    lstr_free(a, &s);
}

static void test_wordpos(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t p, s;

    printf("\n--- Test: lstr_wordpos ---\n");

    lstr_init(&p); lstr_init(&s);
    lstr_set_cstr(a, &s, "now is the time for all good men");

    lstr_set_cstr(a, &p, "the time");
    CHECK(lstr_wordpos(&p, &s, 1) == 3, "lstr_wordpos('the time')==3");

    lstr_set_cstr(a, &p, "all good");
    CHECK(lstr_wordpos(&p, &s, 1) == 6, "lstr_wordpos('all good')==6");

    lstr_set_cstr(a, &p, "no match");
    CHECK(lstr_wordpos(&p, &s, 1) == 0, "lstr_wordpos('no match')==0");

    lstr_set_cstr(a, &p, "the time");
    CHECK(lstr_wordpos(&p, &s, 4) == 0, "lstr_wordpos with start past hit");

    lstr_free(a, &p); lstr_free(a, &s);
}

static void test_delword(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_delword ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "the quick brown fox");

    lstr_delword(a, &t, &s, 2, 1);
    CHECK(lstr_eq_cstr(&t, "the brown fox"),
          "lstr_delword(2,1) drops 'quick'");

    lstr_delword(a, &t, &s, 2, 2);
    CHECK(lstr_eq_cstr(&t, "the fox"),
          "lstr_delword(2,2) drops 'quick brown'");

    lstr_delword(a, &t, &s, 2, LSTR_REST);
    CHECK(lstr_eq_cstr(&t, "the"),
          "lstr_delword(2,REST) drops to end and trims trailing blanks");

    lstr_free(a, &s); lstr_free(a, &t);
}

/* ------------------------------------------------------------------ */
/*  lstr#srch.c tests                                                 */
/* ------------------------------------------------------------------ */

static void test_pos_lastpos(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t needle, hay;

    printf("\n--- Test: lstr_pos / lstr_lastpos ---\n");

    lstr_init(&needle); lstr_init(&hay);
    lstr_set_cstr(a, &hay, "abracadabra");

    lstr_set_cstr(a, &needle, "bra");
    CHECK(lstr_pos(&needle, &hay, 1) == 2, "lstr_pos('bra')==2");
    CHECK(lstr_pos(&needle, &hay, 3) == 9, "lstr_pos('bra', start=3)==9");
    CHECK(lstr_lastpos(&needle, &hay, 0) == 9, "lstr_lastpos('bra')==9");
    CHECK(lstr_lastpos(&needle, &hay, 8) == 2,
          "lstr_lastpos('bra', start=8)==2");

    lstr_set_cstr(a, &needle, "xyz");
    CHECK(lstr_pos(&needle, &hay, 1) == 0, "lstr_pos('xyz')==0 (miss)");
    CHECK(lstr_lastpos(&needle, &hay, 0) == 0, "lstr_lastpos('xyz')==0");

    lstr_set_cstr(a, &needle, "");
    CHECK(lstr_pos(&needle, &hay, 1) == 0, "lstr_pos('')==0 by convention");

    lstr_free(a, &needle); lstr_free(a, &hay);
}

static void test_verify(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t from, ref;

    printf("\n--- Test: lstr_verify ---\n");

    lstr_init(&from); lstr_init(&ref);
    lstr_set_cstr(a, &from, "12.34");
    lstr_set_cstr(a, &ref,  "0123456789");

    CHECK(lstr_verify(&from, &ref, LSTR_VERIFY_NOMATCH, 1) == 3,
          "lstr_verify(NOMATCH) finds '.' at pos 3");
    CHECK(lstr_verify(&from, &ref, LSTR_VERIFY_MATCH, 1) == 1,
          "lstr_verify(MATCH) finds digit at pos 1");

    lstr_set_cstr(a, &from, "12345");
    CHECK(lstr_verify(&from, &ref, LSTR_VERIFY_NOMATCH, 1) == 0,
          "lstr_verify(NOMATCH) all digits returns 0");

    lstr_free(a, &from); lstr_free(a, &ref);
}

static void test_abbrev_compare(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t l, info, s1, s2;

    printf("\n--- Test: lstr_abbrev / lstr_compare ---\n");

    lstr_init(&l); lstr_init(&info);
    lstr_init(&s1); lstr_init(&s2);

    lstr_set_cstr(a, &l, "PRINT");
    lstr_set_cstr(a, &info, "PR");
    CHECK(lstr_abbrev(&l, &info, 0) != 0, "'PR' is an abbrev of 'PRINT'");
    CHECK(lstr_abbrev(&l, &info, 3) == 0, "'PR' needs length>=3 -> no");

    lstr_set_cstr(a, &info, "PRO");
    CHECK(lstr_abbrev(&l, &info, 0) == 0, "'PRO' is not an abbrev of 'PRINT'");

    lstr_set_cstr(a, &s1, "abc  ");
    lstr_set_cstr(a, &s2, "abc");
    CHECK(lstr_compare(&s1, &s2, ' ') == 0,
          "lstr_compare equal with pad=' '");

    lstr_set_cstr(a, &s2, "abcd");
    CHECK(lstr_compare(&s1, &s2, ' ') == 4,
          "lstr_compare finds difference at pos 4");

    lstr_free(a, &l);  lstr_free(a, &info);
    lstr_free(a, &s1); lstr_free(a, &s2);
}

/* ------------------------------------------------------------------ */
/*  lstr#xlt.c tests                                                  */
/* ------------------------------------------------------------------ */

static void test_translate(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t from, tableo, tablei, t;

    printf("\n--- Test: lstr_translate ---\n");

    lstr_init(&from); lstr_init(&tableo); lstr_init(&tablei); lstr_init(&t);
    lstr_set_cstr(a, &from, "Hello, World!");

    /* default = uppercase */
    lstr_translate(a, &t, &from, NULL, NULL, ' ');
    CHECK(lstr_eq_cstr(&t, "HELLO, WORLD!"), "lstr_translate default = upper");

    /* ROT-13-ish: swap a<->A using tableo/tablei */
    lstr_set_cstr(a, &from, "abc");
    lstr_set_cstr(a, &tableo, "XYZ");
    lstr_set_cstr(a, &tablei, "abc");
    lstr_translate(a, &t, &from, &tableo, &tablei, '?');
    CHECK(lstr_eq_cstr(&t, "XYZ"), "lstr_translate table mapping");

    /* char not in tablei is passed through */
    lstr_set_cstr(a, &from, "abcd");
    lstr_translate(a, &t, &from, &tableo, &tablei, '?');
    CHECK(lstr_eq_cstr(&t, "XYZd"), "lstr_translate passes through unmapped");

    lstr_free(a, &from);   lstr_free(a, &tableo);
    lstr_free(a, &tablei); lstr_free(a, &t);
}

static void test_strip_space(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_strip / lstr_space ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "   hello   ");

    lstr_strip(a, &t, &s, LSTR_STRIP_BOTH, ' ');
    CHECK(lstr_eq_cstr(&t, "hello"), "lstr_strip BOTH");
    lstr_strip(a, &t, &s, LSTR_STRIP_LEADING, ' ');
    CHECK(lstr_eq_cstr(&t, "hello   "), "lstr_strip LEADING");
    lstr_strip(a, &t, &s, LSTR_STRIP_TRAILING, ' ');
    CHECK(lstr_eq_cstr(&t, "   hello"), "lstr_strip TRAILING");

    lstr_set_cstr(a, &s, "  the   quick brown    fox  ");
    lstr_space(a, &t, &s, 1, ' ');
    CHECK(lstr_eq_cstr(&t, "the quick brown fox"),
          "lstr_space n=1 normalises whitespace");
    lstr_space(a, &t, &s, 2, ' ');
    CHECK(lstr_eq_cstr(&t, "the  quick  brown  fox"),
          "lstr_space n=2 double spacing");
    lstr_space(a, &t, &s, 0, '-');
    CHECK(lstr_eq_cstr(&t, "thequickbrownfox"),
          "lstr_space n=0 joins words");

    /* One word has no separator, so n does not matter, however large. */
    lstr_set_cstr(a, &s, "abcdef");
    CHECK(lstr_space(a, &t, &s, (size_t)-1 / 5 + 1, ' ') == LSTR_OK &&
          lstr_eq_cstr(&t, "abcdef"),
          "lstr_space: one word with a large n");
    lstr_set_cstr(a, &s, "  abcdef  ");
    CHECK(lstr_space(a, &t, &s, (size_t)-1, ' ') == LSTR_OK &&
          lstr_eq_cstr(&t, "abcdef"),
          "lstr_space: one word with n = SIZE_MAX");
    lstr_set_cstr(a, &s, "   ");
    CHECK(lstr_space(a, &t, &s, (size_t)-1, ' ') == LSTR_OK && t.len == 0,
          "lstr_space: no word with n = SIZE_MAX");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_copies_reverse(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_copies / lstr_reverse ---\n");

    lstr_init(&s); lstr_init(&t);
    lstr_set_cstr(a, &s, "ab");

    lstr_copies(a, &t, &s, 3);
    CHECK(lstr_eq_cstr(&t, "ababab"), "lstr_copies(3)");

    lstr_copies(a, &t, &s, 0);
    CHECK(t.len == 0, "lstr_copies(0) is empty");

    lstr_set_cstr(a, &s, "abcdef");
    lstr_reverse(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "fedcba"), "lstr_reverse");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_changestr_countstr(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, old_str, new_str, t;

    printf("\n--- Test: lstr_changestr / lstr_countstr ---\n");

    lstr_init(&s);       lstr_init(&old_str);
    lstr_init(&new_str); lstr_init(&t);

    lstr_set_cstr(a, &s, "banana bandana");
    lstr_set_cstr(a, &old_str, "an");
    CHECK(lstr_countstr(&old_str, &s) == 4,
          "lstr_countstr('an' in 'banana bandana')==4");

    lstr_set_cstr(a, &new_str, "AN");
    lstr_changestr(a, &t, &s, &old_str, &new_str);
    CHECK(lstr_eq_cstr(&t, "bANANa bANdANa"), "lstr_changestr 'an'->'AN'");

    /* Grow: replace short with long */
    lstr_set_cstr(a, &new_str, "XYZW");
    lstr_changestr(a, &t, &s, &old_str, &new_str);
    CHECK(lstr_eq_cstr(&t, "bXYZWXYZWa bXYZWdXYZWa"),
          "lstr_changestr growth");

    /* Shrink: replace with empty */
    lstr_set_cstr(a, &new_str, "");
    lstr_changestr(a, &t, &s, &old_str, &new_str);
    CHECK(lstr_eq_cstr(&t, "ba bda"),
          "lstr_changestr shrink (delete pattern)");

    /* No match */
    lstr_set_cstr(a, &old_str, "zz");
    lstr_changestr(a, &t, &s, &old_str, &new_str);
    CHECK(lstr_eq_cstr(&t, "banana bandana"),
          "lstr_changestr no match = copy");

    lstr_free(a, &s);       lstr_free(a, &old_str);
    lstr_free(a, &new_str); lstr_free(a, &t);
}

/* ------------------------------------------------------------------ */
/*  lstr#cvt.c tests                                                  */
/* ------------------------------------------------------------------ */

static void test_c2x_x2c(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_c2x / lstr_x2c ---\n");

    lstr_init(&s); lstr_init(&t);

    /* Build a byte sequence without embedding non-portable literals. */
    {
        unsigned char data[3];
        data[0] = 0x00;
        data[1] = 0x7F;
        data[2] = 0xA5;
        lstr_reserve(a, &s, 3);
        memcpy(s.data, data, 3);
        s.len = 3;
    }

    lstr_c2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "007FA5"), "lstr_c2x produces hex digits");

    /* Round-trip: back through lstr_x2c */
    {
        lstr_t rt;
        lstr_init(&rt);
        lstr_x2c(a, &rt, &t);
        CHECK(rt.len == 3 &&
              rt.data[0] == 0x00 &&
              rt.data[1] == 0x7F &&
              rt.data[2] == 0xA5,
              "lstr_x2c round-trips");
        lstr_free(a, &rt);
    }

    /* lstr_x2c with blanks and odd-digit error */
    {
        lstr_t hex;
        lstr_t out;
        lstr_init(&hex); lstr_init(&out);
        lstr_set_cstr(a, &hex, "01 02 03");
        lstr_x2c(a, &out, &hex);
        CHECK(out.len == 3 && out.data[0] == 1 &&
              out.data[1] == 2 && out.data[2] == 3,
              "lstr_x2c accepts blanks between bytes");

        lstr_set_cstr(a, &hex, "ABC");   /* odd number of hex digits */
        CHECK(lstr_x2c(a, &out, &hex) == LSTR_ERR_BADARG,
              "lstr_x2c rejects odd hex digit count");

        lstr_free(a, &hex); lstr_free(a, &out);
    }

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_c2d_d2c(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_c2d / lstr_d2c ---\n");

    lstr_init(&s); lstr_init(&t);

    {
        unsigned char data[2];
        data[0] = 0x01;
        data[1] = 0x00;
        lstr_reserve(a, &s, 2);
        memcpy(s.data, data, 2);
        s.len = 2;
    }
    lstr_c2d(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "256"), "lstr_c2d(01 00) = 256");

    lstr_set_cstr(a, &s, "65");
    lstr_d2c(a, &t, &s);
    CHECK(t.len == 1 && t.data[0] == 65, "lstr_d2c('65') = 1 byte 0x41");

    lstr_set_cstr(a, &s, "256");
    lstr_d2c(a, &t, &s);
    CHECK(t.len == 2 && t.data[0] == 1 && t.data[1] == 0,
          "lstr_d2c('256') = 2 bytes 01 00");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_d2x_x2d(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_d2x / lstr_x2d ---\n");

    lstr_init(&s); lstr_init(&t);

    lstr_set_cstr(a, &s, "255");
    lstr_d2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "FF"), "lstr_d2x(255)=FF");
    lstr_set_cstr(a, &s, "65535");
    lstr_d2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "FFFF"), "lstr_d2x(65535)=FFFF");

    lstr_set_cstr(a, &s, "DEAD");
    lstr_x2d(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "57005"), "lstr_x2d(DEAD)=57005");

    lstr_free(a, &s); lstr_free(a, &t);
}

static void test_b2x_x2b(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s, t;

    printf("\n--- Test: lstr_b2x / lstr_x2b ---\n");

    lstr_init(&s); lstr_init(&t);

    lstr_set_cstr(a, &s, "1111 0000");
    lstr_b2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "F0"), "lstr_b2x('1111 0000')=F0");

    lstr_set_cstr(a, &s, "11001010");
    lstr_b2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "CA"), "lstr_b2x('11001010')=CA");

    /* Odd bit count (not multiple of 4) is left-padded with zeros */
    lstr_set_cstr(a, &s, "110");
    lstr_b2x(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "6"), "lstr_b2x('110')=6 (left-padded)");

    lstr_set_cstr(a, &s, "F0");
    lstr_x2b(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "11110000"), "lstr_x2b(F0)=11110000");

    lstr_set_cstr(a, &s, "CA FE");
    lstr_x2b(a, &t, &s);
    CHECK(lstr_eq_cstr(&t, "1100101011111110"),
          "lstr_x2b(CA FE)=11001010 11111110");

    lstr_free(a, &s); lstr_free(a, &t);
}

/* ------------------------------------------------------------------ */
/*  lstr#fmt.c tests                                                  */
/* ------------------------------------------------------------------ */

static void test_lprint(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;
    FILE *fp;
    char  buf[64];
    size_t got;
    int    rc;

    printf("\n--- Test: lstr_print ---\n");

    lstr_init(&s);
    lstr_set_cstr(a, &s, "hello world");

    fp = tmpfile();
    if (fp == NULL) {
        CHECK(0, "temporary file available");
        lstr_free(a, &s);
        return;
    }

    rc = lstr_print(fp, &s);
    CHECK(rc == 11, "lstr_print returns bytes-written");

    rewind(fp);
    got = fread(buf, 1, sizeof(buf), fp);
    CHECK(got == 11 && memcmp(buf, "hello world", 11) == 0,
          "lstr_print wrote exactly the lstr_t bytes (no NUL, no extras)");
    if (got != 11)
        printf("  INFO: read back %lu bytes, ferror=%d, feof=%d\n",
               (unsigned long)got, ferror(fp), feof(fp));

    fclose(fp);
    lstr_free(a, &s);
}

static void test_bad_args(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    lstr_t s;

    printf("\n--- Test: NULL / bad-arg handling ---\n");

    lstr_init(&s);
    CHECK(lstr_reserve(NULL, &s, 10) == LSTR_ERR_BADARG,
          "lstr_reserve(NULL alloc)");
    CHECK(lstr_reserve(a, NULL, 10) == LSTR_ERR_BADARG,
          "lstr_reserve(NULL str)");
    CHECK(lstr_set_cstr(a, &s, NULL) == LSTR_ERR_BADARG,
          "lstr_set_cstr(NULL src)");
    CHECK(lstr_set_cstr(a, NULL, "x") == LSTR_ERR_BADARG,
          "lstr_set_cstr(NULL str)");
    CHECK(lstr_copy(a, &s, NULL) == LSTR_ERR_BADARG, "lstr_copy(NULL from)");

    /* lstr_free on zero-init is a no-op */
    lstr_free(a, &s);
    CHECK(s.data == NULL, "lstr_free on zero-init is safe");
}

/* ------------------------------------------------------------------ */
/*  Sizes that do not fit, and an allocator that fails                */
/* ------------------------------------------------------------------ */

/* Written relative to size_t, so that host and MVS check the same:
 * OVER_CAP is the first size above the largest power of two, on MVS
 * 0x80000001. */
#define SIZE_HUGE   ((size_t)-1)
#define OVER_CAP    (SIZE_HUGE / 2 + 2)

/* The target of a call that must fail, as it was before the call. */
struct kept {
    unsigned char *data;
    size_t         cap;
    int            allocs;
};

static void keep(const lstr_t *t, const struct track_state *st,
                 struct kept *k)
{
    k->data   = t->data;
    k->cap    = t->cap;
    k->allocs = st->alloc_calls;
}

static int is_kept(const lstr_t *t, const struct track_state *st,
                   const struct kept *k)
{
    return t->data == k->data && t->cap == k->cap &&
           lstr_eq_cstr(t, "keep") && st->alloc_calls == k->allocs;
}

/* The call returns LSTR_ERR_NOMEM, does not reach the allocator and
 * leaves the target t alone. */
#define CHECK_TOO_BIG(call, msg) \
    CHECK((call) == LSTR_ERR_NOMEM && is_kept(&t, &st, &k), msg)

static void test_size_overflow(void)
{
    struct track_state st;
    struct lstr_alloc  alloc;
    struct kept        k;
    lstr_t ab, abc, xy, words, t;

    printf("\n--- Test: sizes that do not fit in size_t ---\n");

    st.alloc_calls   = 0;
    st.dealloc_calls = 0;
    st.bytes_live    = 0;

    /* This allocator succeeds: a size that wrapped around to a small
     * value must not pass as a failed allocation. */
    alloc.alloc   = track_alloc;
    alloc.dealloc = track_dealloc;
    alloc.ctx     = &st;

    lstr_init(&ab);    lstr_init(&abc); lstr_init(&xy);
    lstr_init(&words); lstr_init(&t);
    lstr_set_cstr(&alloc, &ab, "ab");
    lstr_set_cstr(&alloc, &abc, "abc");
    lstr_set_cstr(&alloc, &xy, "xy");
    lstr_set_cstr(&alloc, &words, "a b c");
    lstr_set_cstr(&alloc, &t, "keep");
    keep(&t, &st, &k);

    CHECK_TOO_BIG(lstr_reserve(&alloc, &t, OVER_CAP),
                  "lstr_reserve above the largest power of two");
    CHECK_TOO_BIG(lstr_reserve(&alloc, &t, SIZE_HUGE),
                  "lstr_reserve of SIZE_MAX");
    CHECK_TOO_BIG(lstr_right(&alloc, &t, &ab, LSTR_REST, ' '),
                  "lstr_right with LSTR_REST as length");
    CHECK_TOO_BIG(lstr_copies(&alloc, &t, &ab, SIZE_HUGE / 2 + 9),
                  "lstr_copies: length times count wraps");
    CHECK_TOO_BIG(lstr_insert(&alloc, &t, &xy, &abc, SIZE_HUGE, ' '),
                  "lstr_insert: position plus length wraps");
    CHECK_TOO_BIG(lstr_overlay(&alloc, &t, &xy, &abc, SIZE_HUGE, ' '),
                  "lstr_overlay: position plus length wraps");
    CHECK_TOO_BIG(lstr_space(&alloc, &t, &words, OVER_CAP, ' '),
                  "lstr_space: separators times n wraps");

    lstr_free(&alloc, &ab);    lstr_free(&alloc, &abc);
    lstr_free(&alloc, &xy);    lstr_free(&alloc, &words);
    lstr_free(&alloc, &t);
}

/* These overflows need strings longer than a test can allocate, so
 * the records claim a length their buffers do not have. The call has
 * to be rejected before it looks at the data. */
static void test_length_overflow(void)
{
    struct track_state st;
    struct lstr_alloc  alloc;
    char   buf[] = "....keep";
    char   two[] = "aa";
    char   one[] = "a";
    lstr_t t, from, old_str, new_str;

    printf("\n--- Test: string lengths whose sum or product wraps ---\n");

    st.alloc_calls   = 0;
    st.dealloc_calls = 0;
    st.bytes_live    = 0;

    alloc.alloc   = track_alloc;
    alloc.dealloc = track_dealloc;
    alloc.ctx     = &st;

    t.data = (unsigned char *)buf + 4;
    t.len  = SIZE_HUGE - 1;
    t.cap  = SIZE_HUGE - 1;
    from.data = (unsigned char *)two;
    from.len  = 2;
    from.cap  = 2;

    CHECK(lstr_append(&alloc, &t, &from) == LSTR_ERR_NOMEM &&
          t.len == SIZE_HUGE - 1 && t.cap == SIZE_HUGE - 1 &&
          memcmp(buf, "....keep", 8) == 0,
          "lstr_append: the two lengths wrap");
    CHECK(lstr_append_cstr(&alloc, &t, "aa") == LSTR_ERR_NOMEM &&
          t.len == SIZE_HUGE - 1 && t.cap == SIZE_HUGE - 1 &&
          memcmp(buf, "....keep", 8) == 0,
          "lstr_append_cstr: the two lengths wrap");

    lstr_init(&t);
    from.len = OVER_CAP;
    CHECK(lstr_c2x(&alloc, &t, &from) == LSTR_ERR_NOMEM &&
          t.data == NULL && t.len == 0 && t.cap == 0 &&
          st.alloc_calls == 0,
          "lstr_c2x: twice the length wraps");

    from.len     = 2;
    old_str.data = (unsigned char *)one;
    old_str.len  = 1;
    old_str.cap  = 1;
    new_str.data = (unsigned char *)one;
    new_str.len  = SIZE_HUGE / 2 + 1;
    new_str.cap  = new_str.len;
    CHECK(lstr_changestr(&alloc, &t, &from, &old_str, &new_str)
              == LSTR_ERR_NOMEM &&
          t.data == NULL && t.len == 0 && t.cap == 0 &&
          st.alloc_calls == 0,
          "lstr_changestr: matches times new length wraps");
}

/* An allocator that never has memory. */
struct fail_state {
    int    alloc_calls;
    int    dealloc_calls;
    size_t last_size;
};

static void *fail_alloc(size_t size, void *ctx)
{
    struct fail_state *st = (struct fail_state *)ctx;
    st->alloc_calls++;
    st->last_size = size;
    return NULL;
}

static void fail_dealloc(void *ptr, size_t size, void *ctx)
{
    struct fail_state *st = (struct fail_state *)ctx;
    (void)ptr;
    (void)size;
    st->dealloc_calls++;
}

/* The target has room for one byte, so every result below needs the
 * allocator. */
#define CHECK_NOMEM(call, msg) \
    CHECK((call) == LSTR_ERR_NOMEM && t.data == &room && t.len == 1 && \
          t.cap == 1 && room == 'k', msg)

static void test_alloc_failure(void)
{
    struct lstr_alloc *a = lstr_default_alloc();
    struct fail_state  st;
    struct lstr_alloc  alloc;
    unsigned char      room = 'k';
    lstr_t s, num, hex, bits, old_str, new_str, t;

    printf("\n--- Test: the allocator returns NULL ---\n");

    st.alloc_calls   = 0;
    st.dealloc_calls = 0;
    st.last_size     = 0;

    alloc.alloc   = fail_alloc;
    alloc.dealloc = fail_dealloc;
    alloc.ctx     = &st;

    t.data = &room;
    t.len  = 1;
    t.cap  = 1;

    lstr_init(&s);       lstr_init(&num);     lstr_init(&hex);
    lstr_init(&bits);    lstr_init(&old_str); lstr_init(&new_str);
    lstr_set_cstr(a, &s, "one two three");
    lstr_set_cstr(a, &num, "65535");
    lstr_set_cstr(a, &hex, "C1C2");
    lstr_set_cstr(a, &bits, "11000001");
    lstr_set_cstr(a, &old_str, "o");
    lstr_set_cstr(a, &new_str, "00");

    /* The largest capacity is still asked for, one byte more is not. */
    CHECK_NOMEM(lstr_reserve(&alloc, &t, SIZE_HUGE / 2 + 1),
                "lstr_reserve of the largest power of two");
    CHECK(st.alloc_calls == 1 && st.last_size == SIZE_HUGE / 2 + 1,
          "  asks the allocator for that size");
    CHECK_NOMEM(lstr_reserve(&alloc, &t, OVER_CAP),
                "lstr_reserve of one byte more");
    CHECK(st.alloc_calls == 1, "  does not call the allocator");

    CHECK_NOMEM(lstr_reserve(&alloc, &t, 2), "lstr_reserve");
    CHECK_NOMEM(lstr_set_cstr(&alloc, &t, "abc"), "lstr_set_cstr");
    CHECK_NOMEM(lstr_copy(&alloc, &t, &s), "lstr_copy");
    CHECK_NOMEM(lstr_append_cstr(&alloc, &t, "abc"), "lstr_append_cstr");
    CHECK_NOMEM(lstr_append(&alloc, &t, &s), "lstr_append");
    CHECK_NOMEM(lstr_substr(&alloc, &t, &s, 1, 5, ' '), "lstr_substr");
    CHECK_NOMEM(lstr_left(&alloc, &t, &s, 5, ' '), "lstr_left");
    CHECK_NOMEM(lstr_right(&alloc, &t, &s, 5, ' '), "lstr_right");
    CHECK_NOMEM(lstr_center(&alloc, &t, &s, 5, ' '), "lstr_center");
    CHECK_NOMEM(lstr_insert(&alloc, &t, &s, &s, 1, ' '), "lstr_insert");
    CHECK_NOMEM(lstr_overlay(&alloc, &t, &s, &s, 1, ' '), "lstr_overlay");
    CHECK_NOMEM(lstr_delstr(&alloc, &t, &s, 3, 2), "lstr_delstr");
    CHECK_NOMEM(lstr_word(&alloc, &t, &s, 2), "lstr_word");
    CHECK_NOMEM(lstr_subword(&alloc, &t, &s, 2, 1), "lstr_subword");
    CHECK_NOMEM(lstr_delword(&alloc, &t, &s, 2, 1), "lstr_delword");
    CHECK_NOMEM(lstr_translate(&alloc, &t, &s, NULL, NULL, ' '),
                "lstr_translate");
    CHECK_NOMEM(lstr_strip(&alloc, &t, &s, LSTR_STRIP_BOTH, ' '),
                "lstr_strip");
    CHECK_NOMEM(lstr_space(&alloc, &t, &s, 1, ' '), "lstr_space");
    CHECK_NOMEM(lstr_copies(&alloc, &t, &s, 2), "lstr_copies");
    CHECK_NOMEM(lstr_reverse(&alloc, &t, &s), "lstr_reverse");
    CHECK_NOMEM(lstr_changestr(&alloc, &t, &s, &old_str, &new_str),
                "lstr_changestr");
    CHECK_NOMEM(lstr_c2x(&alloc, &t, &s), "lstr_c2x");
    CHECK_NOMEM(lstr_x2c(&alloc, &t, &hex), "lstr_x2c");
    CHECK_NOMEM(lstr_c2d(&alloc, &t, &old_str), "lstr_c2d");
    CHECK_NOMEM(lstr_d2c(&alloc, &t, &num), "lstr_d2c");
    CHECK_NOMEM(lstr_d2x(&alloc, &t, &num), "lstr_d2x");
    CHECK_NOMEM(lstr_x2d(&alloc, &t, &hex), "lstr_x2d");
    CHECK_NOMEM(lstr_b2x(&alloc, &t, &bits), "lstr_b2x");
    CHECK_NOMEM(lstr_x2b(&alloc, &t, &hex), "lstr_x2b");

    CHECK(st.dealloc_calls == 0, "no buffer was released");

    lstr_free(a, &s);       lstr_free(a, &num);     lstr_free(a, &hex);
    lstr_free(a, &bits);    lstr_free(a, &old_str); lstr_free(a, &new_str);
}

/* ------------------------------------------------------------------ */
/*  Main                                                              */
/* ------------------------------------------------------------------ */

int main(void)
{
    printf("=== lstring370 core tests ===\n");

    test_default_alloc();
    test_growth();
    test_strcpy_strcat();
    test_case();
    test_injected_allocator();
    test_substr();
    test_left_right_center();
    test_insert_overlay();
    test_delstr();
    test_words();
    test_subword();
    test_word_index_length();
    test_wordpos();
    test_delword();
    test_pos_lastpos();
    test_verify();
    test_abbrev_compare();
    test_translate();
    test_strip_space();
    test_copies_reverse();
    test_changestr_countstr();
    test_c2x_x2c();
    test_c2d_d2c();
    test_d2x_x2d();
    test_b2x_x2b();
    test_lprint();
    test_bad_args();
    test_alloc_failure();
    test_size_overflow();
    test_length_overflow();

    printf("\n=== Results: %d/%d passed",
           tests_passed, tests_run);
    if (tests_failed > 0) printf(", %d FAILED", tests_failed);
    printf(" ===\n");

    return tests_failed > 0 ? 1 : 0;
}
