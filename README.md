# libx87 (C)

Self-contained, zero-dependency pure-C17 IEEE-754 80-bit extended-precision
arithmetic and Intel x87 transcendental engine, plus certified hardware
binary64/double-double fast paths.

Values use an explicit 64-bit significand and 16-bit sign/exponent
(`x87_float80_t`), completely independent of host `long double`. Serialize with
`x87_to_bytes`/`x87_from_bytes` for the 10-byte little-endian x87 memory format;
struct tail padding is never serialized.

> **Branch note:** This `c` branch is a clean-room, MIT-licensed pure-C
> implementation with zero third-party dependencies. For the original C++11
> wrapper over Bochs SoftFloat3e, see the `main` branch.

## Features

- **Exact 80-bit IEEE-754 extended arithmetic**: all 3 x87 precision controls
  (24-, 53-, and 64-bit significands) and all 4 rounding modes (nearest-even,
  down, up, toward zero), including subnormals, pseudo-denormals, signed zeros,
  infinities, QNaN/SNaN payload propagation, and x87 unsupported encodings.
- **Intel x87 transcendentals (128-bit Q2.126 fixed-point)**: `fsin`, `fcos`,
  `fptan` (with Intel Pentium 66-bit $\pi/2$ range reduction and $|x| \ge 2^{63}$
  C2 out-of-range reporting), `fpatan` (`atan2`), `f2xm1`, `fyl2x`, `frndint`,
  `fscale`, `exp`, MSVC CRT `asin`/`acos`, and rounding-aware constants
  (`ln2`, `log2e`, `pi`, `l2t`, `lg2`).
- **Two layered C APIs** in `<libx87/x87.h>` (C99/C11/C17 & C++ compatible):
  - **Stateless fast-value API (`x87_ctx_t`)**: passed by value with zero side
    effects, inline 64-bit RN normal/zero fast paths, and C11/C17 `_Generic`
    register helpers (`x87_load`, `x87_store`, `x87_load3`).
  - **Stateful context API (`x87_state_t`)**: owns precision, rounding,
    accumulated 6-bit IEEE-754/x87 exception flags (`INVALID`, `DENORMAL`,
    `DIVBYZERO`, `OVERFLOW`, `UNDERFLOW`, `INEXACT`), quiet vs. signaling
    comparisons, and optional 32-bit x86 hardware x87 execution.
- **Certified hardware fast paths** in `<libx87/cert.h>`: rigorous
  double-double error bounds (scalar + ARM64 NEON + SSE2 rounding check) that
  accept a hardware binary64/binary32 result only when the entire error interval
  lies strictly clear of rounding midpoints, guaranteeing 0-ULP identity with
  the 80-bit engine.
- **Single-rounding binary32 helpers**: `x87_add_float` and `x87_multiply_float`.

## Quick Start

### Stateless API (C11/C17)

```c
#include <libx87/x87.h>

x87_ctx_t ctx = x87_ctx_default(); /* 64-bit precision, nearest-even */
x87_float80_t q = x87_div(ctx, x87_load(1), x87_load(3));
double result;
x87_store(ctx, &result, q);
```

### Stateful API (with Exception Flags)

```c
#include <libx87/x87.h>

x87_state_t st;
x87_state_init(&st, X87_PREC_64, X87_ROUND_NEAREST);
x87_float80_t q = x87_state_div(&st, x87_state_load_i32(&st, 1),
                                     x87_state_load_i32(&st, 3));
double result = x87_state_store_f64(&st, q);
unsigned exc = x87_state_get_exceptions(&st); /* X87_EXC_INEXACT */
```

## Build, Test & Install

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DLIBX87_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix /your/prefix
```

Consume via `add_subdirectory`, `FetchContent`, `find_package(libx87 CONFIG REQUIRED)`,
or `pkg-config libx87`, and link against `libx87::x87`.

When using `<libx87/cert.h>`, compile the consumer translation unit with unfused
IEEE-754 arithmetic (`-ffp-contract=off -fno-fast-math` on GCC/Clang,
`/fp:strict` on MSVC; avoid `-frounding-math` on LLVM).

## License

MIT — see [LICENSE](LICENSE).
