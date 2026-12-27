# lstring370

**Reentrant, length-prefixed string library for MVS 3.8j with a pluggable allocator.**

`lstring370` provides string operations on length-prefixed,
auto-growing buffers. It has no global state and no fixed allocator: the
caller passes its `alloc`/`dealloc` callbacks in a `struct lstr_alloc`
and so decides where the storage comes from. REKX/370 (rekx370), for
example, routes it through its own `irxstor` service; another program can
use `malloc` or a pool of its own.

The API is in two headers, `lstr.h` and `lstralloc.h`. Functions and the
string type `lstr_t` use the prefix `lstr_`, constants `LSTR_`.

## Design goals

- **Reentrant.** No `static` mutable state, no `extern` mutables, no
  global error callback. The allocator is a parameter, not a global.
- **Embeddable.** Each consumer chooses its own allocator. The default
  allocator (`malloc`/`free` from `<stdlib.h>`) is provided for
  convenience and tests.
- **Memory-conscious.** Length-prefixed buffers, explicit capacity
  growth, no surprise reallocation. Targets MVS 3.8j (24-bit AMODE).
- **EBCDIC-safe.** Character classification via `<ctype.h>` from
  `libc370`. No hardcoded ASCII values in the logic.
- **Plain strings.** A `lstr_t` is a data pointer, a length and a
  capacity. A consumer that wants to cache a type or a number keeps it in
  a structure of its own.

## Project layout

```
include/
  lstr.h           lstr_t record, macros, function prototypes
  lstralloc.h      pluggable allocator interface
src/
  lstr#cor.c       core: lstr_reserve, lstr_set_cstr, lstr_copy,
                   lstr_append_cstr, lstr_append, lstr_free,
                   lstr_upper, lstr_lower, lstr_default_alloc
  lstr#sub.c       substr, left, right, center, insert, overlay, delstr
  lstr#wrd.c       word operations
  lstr#srch.c      search / compare
  lstr#xlt.c       translate, strip, space, copies, reverse,
                   changestr, countstr
  lstr#cvt.c       base conversion (c2x, x2c, ...)
  lstr#fmt.c       output (lstr_print)
test/
  tstlstr.c        unit tests (mbt test)
mbt.toml           mbt 3 build configuration
CHANGELOG.md       changes per version
```

## Build

The library builds entirely on the host with the cc370 toolchain and
[mbt 3](https://github.com/mvslovers/mbt), the `mbt` program installed on
your `PATH`. MVS is not touched at build time.

```sh
mbt build          # cc370 compile + ar370 archive -> build/lstring370.a
mbt test           # build and run the unit tests on the host
mbt package        # release tarball (lib + headers) in dist/
mbt clean          # remove build/ and dist/
mbt doctor         # verify the cc370 toolchain
```

`[toolchain]` in `mbt.toml` pins the mbt, cc370 and libc370 versions a
release is built with.

A project built with mbt names `mvslovers/lstring370` under
`[dependencies]` in its configuration; `mbt deps` then stages the archive
`lstring370.a` and the public headers.

## Status

The names described here come with version 1.0.0. The pre-release
`v1.0.0-dev` has different ones; [CHANGELOG.md](CHANGELOG.md) maps old to
new. Open work is listed in the
[issues](https://github.com/mvslovers/lstring370/issues).

## Provenance

The string handling is modelled on the `lstring` interface of BREXX by
Vasilis N. Vlachoudis. The implementation is independent: no BREXX source
code is part of this library.

## License

MIT License, Copyright (c) 2026 Mike Großmann. See [LICENSE](LICENSE).
