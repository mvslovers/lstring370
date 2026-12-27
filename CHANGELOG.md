# Changelog

All notable changes to lstring370 are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/).

## [1.0.0] - 2026-12-27

First release of lstring370, a reentrant string library with a pluggable
allocator for MVS 3.8j. Before it there was only the pre-release
`v1.0.0-dev`.

**If you use `v1.0.0-dev`, your source code has to change.** The library
now has its own names instead of those of the BREXX `lstring` interface.
Rename them as listed below and recompile: the external names changed too,
so object code compiled for the pre-release does not link against 1.0.0.
There is no compatibility header.

### Changed

- The header `lstring.h` is now `lstr.h`. `lstralloc.h` keeps its name.
- Types, functions and macros use the prefix `lstr_`, constants `LSTR_`.
- Every public function has an external name of its own that begins with
  `LSTR`.
- There is no pointer type for strings. Write `lstr_t *`. A string that a
  function only reads is declared `const lstr_t *`.

### Removed

- The `type` field of the string record and its constant `LSTRING_TY`. The
  record has three fields: `data`, `len` and `cap`. A program that needs a
  type tag keeps it in a structure of its own.

### Fixed

Each of these was also present in `v1.0.0-dev`.

- A result that does not fit is rejected with `LSTR_ERR_NOMEM`, and the
  target string stays as it was. The limit is the largest power of two in
  `size_t`, 2 GB on MVS. Before, `lstr_reserve` did not return for a
  larger size, and with it every function that sizes its result that way,
  such as `lstr_right` with `LSTR_REST` as the length.
- A size whose sum or product exceeded `size_t` wrapped around to a small
  value, so that `lstr_copies`, `lstr_insert`, `lstr_overlay` and
  `lstr_space` could write outside the target buffer for a large count or
  position. The same arithmetic is now checked in `lstr_changestr`,
  `lstr_c2x`, `lstr_x2b`, `lstr_append` and `lstr_append_cstr`.
- `lstr_delstr` returned a wrong result for a length just below
  `LSTR_REST`.

### Not changed

- The behaviour of the functions for results that fit, apart from
  `lstr_delstr` above. `lstr_space` now asks for the size of its result
  and no longer for an upper bound, so it allocates less, and nothing at
  all for a result of length 0 in a new string.
- The allocator interface `struct lstr_alloc`, which stays the first
  argument of every function that takes it.
- `LSTR_OK`, `LSTR_ERR_NOMEM`, `LSTR_ERR_BADARG` and `LSTR_REST`.

### Old and new names

Types and fields:

| `v1.0.0-dev` | 1.0.0 |
|---|---|
| `lstring.h` | `lstr.h` |
| `struct Lstr_st` | `struct lstr` |
| `Lstr` | `lstr_t` |
| `PLstr` | `lstr_t *` |
| `const PLstr` | `const lstr_t *` |
| `pstr` | `data` |
| `len` | `len` |
| `maxlen` | `cap` |
| `type` | removed |

Macros and constants:

| `v1.0.0-dev` | 1.0.0 |
|---|---|
| `Lzeroinit` | `lstr_init` |
| `Lpstr` | `lstr_data` |
| `Llen` | `lstr_len` |
| `Lmaxlen` | `lstr_cap` |
| `LSTRING_TY` | removed |
| `LVERIFY_NOMATCH` | `LSTR_VERIFY_NOMATCH` |
| `LVERIFY_MATCH` | `LSTR_VERIFY_MATCH` |
| `LSTRIP_BOTH` | `LSTR_STRIP_BOTH` |
| `LSTRIP_LEADING` | `LSTR_STRIP_LEADING` |
| `LSTRIP_TRAILING` | `LSTR_STRIP_TRAILING` |

Functions:

| `v1.0.0-dev` | 1.0.0 | External name |
|---|---|---|
| `Lfx` | `lstr_reserve` | `LSTRRESV` |
| `Lfree` | `lstr_free` | `LSTRFREE` |
| `Lscpy` | `lstr_set_cstr` | `LSTRSETC` |
| `Lstrcpy` | `lstr_copy` | `LSTRCOPY` |
| `Lcat` | `lstr_append_cstr` | `LSTRAPPC` |
| `Lstrcat` | `lstr_append` | `LSTRAPPD` |
| `Lupper` | `lstr_upper` | `LSTRUPPR` |
| `Llower` | `lstr_lower` | `LSTRLOWR` |
| `Lsubstr` | `lstr_substr` | `LSTRSUBS` |
| `Lleft` | `lstr_left` | `LSTRLEFT` |
| `Lright` | `lstr_right` | `LSTRRGHT` |
| `Lcenter` | `lstr_center` | `LSTRCNTR` |
| `Linsert` | `lstr_insert` | `LSTRINSR` |
| `Loverlay` | `lstr_overlay` | `LSTROVLY` |
| `Ldelstr` | `lstr_delstr` | `LSTRDELS` |
| `Lword` | `lstr_word` | `LSTRWORD` |
| `Lwords` | `lstr_words` | `LSTRWRDS` |
| `Lsubword` | `lstr_subword` | `LSTRSUBW` |
| `Lwordindex` | `lstr_wordindex` | `LSTRWIDX` |
| `Lwordlength` | `lstr_wordlength` | `LSTRWLEN` |
| `Lwordpos` | `lstr_wordpos` | `LSTRWPOS` |
| `Ldelword` | `lstr_delword` | `LSTRDELW` |
| `Lpos` | `lstr_pos` | `LSTRPOS` |
| `Lindex` | `lstr_index` | `LSTRINDX` |
| `Llastpos` | `lstr_lastpos` | `LSTRLPOS` |
| `Lverify` | `lstr_verify` | `LSTRVRFY` |
| `Labbrev` | `lstr_abbrev` | `LSTRABBR` |
| `Lcompare` | `lstr_compare` | `LSTRCOMP` |
| `Ltranslate` | `lstr_translate` | `LSTRXLAT` |
| `Lstrip` | `lstr_strip` | `LSTRSTRP` |
| `Lspace` | `lstr_space` | `LSTRSPAC` |
| `Lcopies` | `lstr_copies` | `LSTRCPYS` |
| `Lreverse` | `lstr_reverse` | `LSTRREVS` |
| `Lchangestr` | `lstr_changestr` | `LSTRCHGS` |
| `Lcountstr` | `lstr_countstr` | `LSTRCNTS` |
| `Lc2x` | `lstr_c2x` | `LSTRC2X` |
| `Lx2c` | `lstr_x2c` | `LSTRX2C` |
| `Lc2d` | `lstr_c2d` | `LSTRC2D` |
| `Ld2c` | `lstr_d2c` | `LSTRD2C` |
| `Ld2x` | `lstr_d2x` | `LSTRD2X` |
| `Lx2d` | `lstr_x2d` | `LSTRX2D` |
| `Lb2x` | `lstr_b2x` | `LSTRB2X` |
| `Lx2b` | `lstr_x2b` | `LSTRX2B` |
| `Lprint` | `lstr_print` | `LSTRPRNT` |
| `lstr_default_alloc` | `lstr_default_alloc` | `LSTRDFLT` |
