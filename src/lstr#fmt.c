/* ------------------------------------------------------------------ */
/*  lstr#fmt.c - generic output                                       */
/*                                                                    */
/*  Currently contains only lstr_print(). The REXX FORMAT() built-in  */
/*  is not here: its result depends on the NUMERIC DIGITS / NUMERIC   */
/*  FORM settings of the caller, which the library does not know.     */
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
