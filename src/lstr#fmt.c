/* ------------------------------------------------------------------ */
/*  lstr#fmt.c - generic output                                       */
/*                                                                    */
/*  Currently contains only lstr_print(). The REXX FORMAT() built-in  */
/*  depends on the NUMERIC DIGITS / NUMERIC FORM settings of the      */
/*  running REXX environment and is therefore implemented in the      */
/*  rexx370 arithmetic engine (WP-20), not here.                      */
/*                                                                    */
/*  (c) 2026 mvslovers                                                */
/* ------------------------------------------------------------------ */

#include <stdio.h>

#include "lstr.h"

int lstr_print(FILE *stream, const lstr_t *s)
{
    size_t written;

    if (stream == NULL || s == NULL) return -1;
    if (s->len == 0) return 0;

    written = fwrite(s->data, 1, s->len, stream);
    if (written != s->len) return -1;
    return (int)written;
}
