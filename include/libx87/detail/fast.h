/* libx87/detail/fast.h -- Inline integer fast paths for 64-bit nearest-even
 * x87 extended-precision arithmetic on normal and zero operands.
 *
 * Included by <libx87/x87.h> after x87_float80_t is defined.
 * Each helper returns true if it handled the operation exactly (setting
 * *inexact_out when non-NULL and a non-zero remainder was rounded), or false
 * for any operand/result outside the normal/zero domain so the caller falls
 * back to the general implementation.
 */
#ifndef LIBX87_DETAIL_FAST_H
#define LIBX87_DETAIL_FAST_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

typedef struct x87_fast_u128 {
    uint64_t hi;
    uint64_t lo;
} x87_fast_u128_t;

static inline x87_fast_u128_t x87_fast_u128_make(uint64_t hi, uint64_t lo)
{
    x87_fast_u128_t r;
    r.hi = hi;
    r.lo = lo;
    return r;
}

static inline x87_fast_u128_t x87_fast_mul64(uint64_t a, uint64_t b)
{
#if defined(_MSC_VER) && defined(_M_X64)
    x87_fast_u128_t r;
    r.lo = _umul128(a, b, &r.hi);
    return r;
#elif defined(__SIZEOF_INT128__) && (defined(__x86_64__) || defined(__aarch64__))
    __extension__ typedef unsigned __int128 x87_u128_native;
    const x87_u128_native p = (x87_u128_native)a * (x87_u128_native)b;
    return x87_fast_u128_make((uint64_t)(p >> 64), (uint64_t)p);
#else
    const uint64_t a_lo = (uint32_t)a, a_hi = a >> 32;
    const uint64_t b_lo = (uint32_t)b, b_hi = b >> 32;
    const uint64_t ll = a_lo * b_lo, lh = a_lo * b_hi, hl = a_hi * b_lo, hh = a_hi * b_hi;
    const uint64_t mid = (ll >> 32) + (uint32_t)lh + (uint32_t)hl;
    return x87_fast_u128_make(hh + (lh >> 32) + (hl >> 32) + (mid >> 32),
                              (mid << 32) | (uint32_t)ll);
#endif
}

static inline int x87_fast_clz64(uint64_t v) /* v != 0 */
{
#if defined(_MSC_VER) && defined(_M_X64)
    unsigned long idx;
    _BitScanReverse64(&idx, v);
    return 63 - (int)idx;
#elif defined(_MSC_VER)
    unsigned long idx;
    if (_BitScanReverse(&idx, (unsigned long)(v >> 32))) return 31 - (int)idx;
    _BitScanReverse(&idx, (unsigned long)v);
    return 63 - (int)idx;
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_clzll(v);
#else
    int n = 0;
    while ((v & (UINT64_C(1) << 63)) == 0u) {
        v <<= 1;
        ++n;
    }
    return n;
#endif
}

/* (hi:lo) / divisor where (divisor >> 63) == 1 and hi < divisor.
 * Exact 64-bit quotient and remainder under all host FP rounding modes. */
static inline uint64_t x87_fast_div128(uint64_t hi, uint64_t lo, uint64_t divisor,
                                       uint64_t *rem_out)
{
#if defined(_MSC_VER) && !defined(__clang__) && defined(_M_X64) && _MSC_VER >= 1920
    return _udiv128(hi, lo, divisor, rem_out);
#elif (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    uint64_t q, r;
    __asm__("divq %4" : "=a"(q), "=d"(r) : "a"(lo), "d"(hi), "rm"(divisor));
    *rem_out = r;
    return q;
#else
    /* Two 64/32 steps with 32-bit digits (Knuth Algorithm D). */
    const uint64_t base = UINT64_C(1) << 32;
    const uint64_t d1 = divisor >> 32;
    const uint64_t d0 = divisor & UINT64_C(0xffffffff);
    const uint64_t n1 = lo >> 32;
    const uint64_t n0 = lo & UINT64_C(0xffffffff);
    uint64_t q1 = hi / d1;
    uint64_t rhat = hi - q1 * d1;
    while (q1 >= base || q1 * d0 > (rhat << 32) + n1) {
        --q1;
        rhat += d1;
        if (rhat >= base) break;
    }
    const uint64_t partial = (hi << 32) + n1 - q1 * divisor;
    uint64_t q0 = partial / d1;
    rhat = partial - q0 * d1;
    while (q0 >= base || q0 * d0 > (rhat << 32) + n0) {
        --q0;
        rhat += d1;
        if (rhat >= base) break;
    }
    *rem_out = (partial << 32) + n0 - q0 * divisor;
    return (q1 << 32) | q0;
#endif
}

static inline x87_fast_u128_t x87_fast_shr_jam(x87_fast_u128_t v, int count)
{
    if (count == 0) return v;
    if (count < 64) {
        return x87_fast_u128_make(
            v.hi >> count,
            (v.lo >> count) | (v.hi << (64 - count)) |
            (uint64_t)((v.lo << (64 - count)) != 0u));
    }
    if (count == 64) {
        return x87_fast_u128_make(0u, v.hi | (uint64_t)(v.lo != 0u));
    }
    if (count < 128) {
        return x87_fast_u128_make(
            0u,
            (v.hi >> (count - 64)) |
            (uint64_t)(((v.hi << (128 - count)) | v.lo) != 0u));
    }
    return x87_fast_u128_make(0u, (uint64_t)((v.hi | v.lo) != 0u));
}

static inline bool x87_fast_is_normal(x87_float80_t v)
{
    return (unsigned)((v.se & 0x7fffu) - 1u) < 0x7ffeu && (v.sig >> 63) != 0u;
}

static inline bool x87_fast_is_zero(x87_float80_t v)
{
    return (v.se & 0x7fffu) == 0u && v.sig == 0u;
}

static inline bool x87_fast_is_simple(x87_float80_t v)
{
    return x87_fast_is_normal(v) || x87_fast_is_zero(v);
}

static inline bool x87_fast_round_pack(unsigned sign, int exp, uint64_t sig, uint64_t rest,
                                       x87_float80_t *out, bool *inexact_out)
{
    if (exp <= 0) return false;
    const uint64_t half = UINT64_C(1) << 63;
    const uint64_t up = (uint64_t)(rest > half) | ((uint64_t)(rest == half) & sig);
    sig += up;
    const uint64_t carry = (uint64_t)(sig == 0u) & up;
    sig |= carry << 63;
    exp += (int)carry;
    if (exp >= 0x7fff) return false;
    out->sig = sig;
    out->se = (uint16_t)((unsigned)exp | (sign << 15));
    if (inexact_out && rest != 0u) *inexact_out = true;
    return true;
}

static inline bool x87_fast_load_f32(float v, x87_float80_t *out)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof(bits));
    if ((bits & 0x7fffffffu) == 0u) {
        out->sig = 0u;
        out->se = (uint16_t)((bits >> 31) << 15);
        return true;
    }
    const uint32_t exp = (bits >> 23) & 0xffu;
    if (exp - 1u >= 0xfeu) return false;
    out->sig = (uint64_t)((bits & 0x7fffffu) | 0x800000u) << 40;
    out->se = (uint16_t)((exp - 127u + 0x3fffu) | ((bits >> 31) << 15));
    return true;
}

static inline bool x87_fast_load_f64(double v, x87_float80_t *out)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    if ((bits << 1) == 0u) {
        out->sig = 0u;
        out->se = (uint16_t)((bits >> 63) << 15);
        return true;
    }
    const uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffu);
    if (exp - 1u >= 0x7feu) return false;
    out->sig = ((bits & UINT64_C(0xfffffffffffff)) | (UINT64_C(1) << 52)) << 11;
    out->se = (uint16_t)((exp - 1023u + 0x3fffu) | (uint32_t)((bits >> 63) << 15));
    return true;
}

static inline bool x87_fast_narrow(x87_float80_t v, int bits, int bias, int maximum,
                                   uint64_t *mantissa_out, int *exp_out, bool *inexact_out)
{
    if (!x87_fast_is_normal(v)) return false;
    int biased = (int)(v.se & 0x7fffu) - 0x3fff + bias;
    if (biased <= 0) return false;
    uint64_t kept = v.sig >> (64 - bits);
    const uint64_t rest = v.sig << bits;
    const uint64_t half = UINT64_C(1) << 63;
    kept += (uint64_t)(rest > half) | ((uint64_t)(rest == half) & kept);
    if (kept >> bits) {
        kept >>= 1;
        ++biased;
    }
    if (biased >= maximum) return false;
    *mantissa_out = kept;
    *exp_out = biased;
    if (inexact_out && rest != 0u) *inexact_out = true;
    return true;
}

static inline bool x87_fast_store_f32(x87_float80_t v, float *out, bool *inexact_out)
{
    if (x87_fast_is_zero(v)) {
        const uint32_t bits = (uint32_t)(v.se >> 15) << 31;
        memcpy(out, &bits, sizeof(bits));
        return true;
    }
    uint64_t mantissa;
    int exp;
    bool rounded = false;
    if (!x87_fast_narrow(v, 24, 127, 0xff, &mantissa, &exp, &rounded)) return false;
    const uint32_t bits = ((uint32_t)(v.se >> 15) << 31) |
                          ((uint32_t)exp << 23) |
                          (uint32_t)(mantissa & 0x7fffffu);
    memcpy(out, &bits, sizeof(bits));
    if (inexact_out && rounded) *inexact_out = true;
    return true;
}

static inline bool x87_fast_store_f64(x87_float80_t v, double *out, bool *inexact_out)
{
    if (x87_fast_is_zero(v)) {
        const uint64_t bits = (uint64_t)(v.se >> 15) << 63;
        memcpy(out, &bits, sizeof(bits));
        return true;
    }
    uint64_t mantissa;
    int exp;
    bool rounded = false;
    if (!x87_fast_narrow(v, 53, 1023, 0x7ff, &mantissa, &exp, &rounded)) return false;
    const uint64_t bits = ((uint64_t)(v.se >> 15) << 63) |
                          ((uint64_t)exp << 52) |
                          (mantissa & UINT64_C(0xfffffffffffff));
    memcpy(out, &bits, sizeof(bits));
    if (inexact_out && rounded) *inexact_out = true;
    return true;
}

static inline bool x87_fast_add(x87_float80_t a, x87_float80_t b, unsigned neg_b,
                                x87_float80_t *out, bool *inexact_out)
{
    const uint16_t a_se = a.se;
    const uint16_t b_se = (uint16_t)(b.se ^ (neg_b << 15));
    if (!x87_fast_is_normal(a) || !x87_fast_is_normal(b)) {
        if (!x87_fast_is_simple(a) || !x87_fast_is_simple(b)) return false;
        if (x87_fast_is_zero(b)) {
            if (x87_fast_is_zero(a)) {
                out->sig = 0u;
                out->se = (uint16_t)(a_se & b_se & 0x8000u);
            } else {
                *out = a;
            }
        } else {
            out->sig = b.sig;
            out->se = b_se;
        }
        return true;
    }

    const int a_exp = (int)(a_se & 0x7fffu);
    const int b_exp = (int)(b_se & 0x7fffu);
    const uint64_t a_sig = a.sig;
    const uint64_t b_sig = b.sig;
    const uint64_t swap = 0u - (uint64_t)((a_exp < b_exp) | ((a_exp == b_exp) & (a_sig < b_sig)));
    const uint64_t big_sig = (a_sig & ~swap) | (b_sig & swap);
    const uint64_t lesser_sig = (b_sig & ~swap) | (a_sig & swap);
    const int big_exp = (int)(((uint64_t)(unsigned)a_exp & ~swap) | ((uint64_t)(unsigned)b_exp & swap));
    const int lesser_exp = (int)(((uint64_t)(unsigned)b_exp & ~swap) | ((uint64_t)(unsigned)a_exp & swap));
    const unsigned sign = (unsigned)((((uint64_t)a_se & ~swap) | ((uint64_t)b_se & swap)) >> 15) & 1u;
    const int gap = big_exp - lesser_exp;

#if defined(__SIZEOF_INT128__) && (defined(__x86_64__) || defined(__aarch64__))
    __extension__ typedef unsigned __int128 x87_u128_native;
    if (((a_se ^ b_se) & 0x8000u) == 0u) {
        x87_u128_native aligned;
        if (gap < 64) {
            aligned = ((x87_u128_native)lesser_sig << 63) >> gap;
        } else if (gap < 127) {
            const int s = gap - 63;
            aligned = (x87_u128_native)(lesser_sig >> s) |
                      (x87_u128_native)((lesser_sig << (64 - s)) != 0u);
        } else {
            aligned = (x87_u128_native)1u;
        }
        const x87_u128_native sum = ((x87_u128_native)big_sig << 63) + aligned;
        const uint64_t hi = (uint64_t)(sum >> 64);
        const uint64_t lo = (uint64_t)sum;
        const uint64_t carry = hi >> 63;
        const uint64_t keep = carry - 1u;
        const uint64_t sig = (hi & ~keep) | (((hi << 1) | (lo >> 63)) & keep);
        const uint64_t rest = (lo & ~keep) | ((lo << 1) & keep);
        return x87_fast_round_pack(sign, big_exp + (int)carry, sig, rest, out, inexact_out);
    }

    if (gap == 0 && big_sig == lesser_sig) {
        out->sig = 0u;
        out->se = 0u;
        return true;
    }

    x87_u128_native aligned;
    if (gap < 64) {
        aligned = ((x87_u128_native)lesser_sig << 64) >> gap;
    } else if (gap < 128) {
        const int s = gap - 64;
        aligned = (x87_u128_native)(lesser_sig >> s) |
                  (x87_u128_native)(s > 0 && (lesser_sig << (64 - s)) != 0u);
    } else {
        aligned = (x87_u128_native)1u;
    }
    const x87_u128_native diff = ((x87_u128_native)big_sig << 64) - aligned;
    const uint64_t d_hi = (uint64_t)(diff >> 64);
    const uint64_t d_lo = (uint64_t)diff;
    const int shift = d_hi ? x87_fast_clz64(d_hi) : 64 + x87_fast_clz64(d_lo);
    const x87_u128_native norm = diff << shift;
    return x87_fast_round_pack(sign, big_exp - shift, (uint64_t)(norm >> 64), (uint64_t)norm,
                               out, inexact_out);
#else
    if (((a_se ^ b_se) & 0x8000u) == 0u) {
        x87_fast_u128_t aligned;
        if (gap < 64) {
            const uint64_t lo_in = lesser_sig << 63;
            const uint64_t hi_in = lesser_sig >> 1;
            aligned.hi = hi_in >> gap;
            aligned.lo = (lo_in >> gap) | ((hi_in << 1) << (63 - gap)) |
                         (uint64_t)(((lo_in << 1) << (63 - gap)) != 0u);
        } else {
            aligned = x87_fast_shr_jam(x87_fast_u128_make(lesser_sig >> 1, lesser_sig << 63), gap);
        }
        const uint64_t lo = (big_sig << 63) + aligned.lo;
        const uint64_t hi = (big_sig >> 1) + aligned.hi + (uint64_t)(lo < (big_sig << 63));
        const uint64_t carry = hi >> 63;
        const uint64_t keep = carry - 1u;
        const uint64_t sig = (hi & ~keep) | (((hi << 1) | (lo >> 63)) & keep);
        const uint64_t rest = (lo & ~keep) | ((lo << 1) & keep);
        return x87_fast_round_pack(sign, big_exp + (int)carry, sig, rest, out, inexact_out);
    }

    if (gap == 0 && big_sig == lesser_sig) {
        out->sig = 0u;
        out->se = 0u;
        return true;
    }

    x87_fast_u128_t aligned;
    if (gap < 64) {
        aligned.hi = lesser_sig >> gap;
        aligned.lo = (lesser_sig << 1) << (63 - gap);
    } else {
        aligned = x87_fast_shr_jam(x87_fast_u128_make(lesser_sig, 0u), gap);
    }
    uint64_t lo = 0u - aligned.lo;
    uint64_t hi = big_sig - aligned.hi - (uint64_t)(aligned.lo != 0u);
    const int shift = hi ? x87_fast_clz64(hi) : 64 + x87_fast_clz64(lo);
    if (shift >= 64) {
        hi = lo << (shift - 64);
        lo = 0u;
    } else if (shift > 0) {
        hi = (hi << shift) | (lo >> (64 - shift));
        lo <<= shift;
    }
    return x87_fast_round_pack(sign, big_exp - shift, hi, lo, out, inexact_out);
#endif
}

static inline bool x87_fast_mul(x87_float80_t a, x87_float80_t b,
                                x87_float80_t *out, bool *inexact_out)
{
    const unsigned sign = (unsigned)((a.se ^ b.se) >> 15);
    if (!x87_fast_is_normal(a) || !x87_fast_is_normal(b)) {
        if (!x87_fast_is_simple(a) || !x87_fast_is_simple(b)) return false;
        out->sig = 0u;
        out->se = (uint16_t)(sign << 15);
        return true;
    }
    const int exp = (int)(a.se & 0x7fffu) + (int)(b.se & 0x7fffu) - 0x3fff;
    const x87_fast_u128_t p = x87_fast_mul64(a.sig, b.sig);
    const uint64_t carry = p.hi >> 63;
    const uint64_t keep = carry - 1u;
    const uint64_t sig = (p.hi & ~keep) | (((p.hi << 1) | (p.lo >> 63)) & keep);
    const uint64_t rest = (p.lo & ~keep) | ((p.lo << 1) & keep);
    return x87_fast_round_pack(sign, exp + (int)carry, sig, rest, out, inexact_out);
}

static inline bool x87_fast_div(x87_float80_t a, x87_float80_t b,
                                x87_float80_t *out, bool *inexact_out)
{
    const unsigned sign = (unsigned)((a.se ^ b.se) >> 15);
    if (!x87_fast_is_normal(b)) return false;
    if (!x87_fast_is_normal(a)) {
        if (!x87_fast_is_zero(a)) return false;
        out->sig = 0u;
        out->se = (uint16_t)(sign << 15);
        return true;
    }
    int exp = (int)(a.se & 0x7fffu) - (int)(b.se & 0x7fffu) + 0x3fff;
    uint64_t hi, lo;
    if (a.sig >= b.sig) {
        hi = a.sig >> 1;
        lo = a.sig << 63;
    } else {
        hi = a.sig;
        lo = 0u;
        --exp;
    }
    uint64_t rem;
    const uint64_t q = x87_fast_div128(hi, lo, b.sig, &rem);
    const uint64_t half = UINT64_C(1) << 63;
    const uint64_t rest = (rem == 0u) ? 0u
                        : (rem > b.sig - rem) ? (half | 1u)
                        : (rem == b.sig - rem) ? half : 1u;
    return x87_fast_round_pack(sign, exp, q, rest, out, inexact_out);
}

static inline bool x87_fast_sqrt(x87_float80_t a, x87_float80_t *out, bool *inexact_out)
{
#if defined(__SIZEOF_INT128__) && (defined(__x86_64__) || defined(__aarch64__))
    if ((a.se & 0x8000u) != 0u || !x87_fast_is_normal(a)) return false;
    __extension__ typedef unsigned __int128 x87_u128_native;
    const int e_unb = (int)a.se - 0x3fff;
    x87_u128_native N;
    int res_exp;
    if ((e_unb & 1) == 0) {
        N = (x87_u128_native)a.sig << 63;
        res_exp = (e_unb >> 1) + 0x3fff;
    } else {
        N = (x87_u128_native)a.sig << 64;
        res_exp = ((e_unb - 1) >> 1) + 0x3fff;
    }
    const double approx = sqrt((double)(uint64_t)(N >> 64)) * 4294967296.0;
    const double inv_2q = 0.5 / approx;
    const uint64_t ibit = UINT64_C(1) << 63;
    uint64_t q = (approx >= 18446744073709551616.0) ? UINT64_MAX
               : (approx < 9223372036854775808.0) ? ibit
               : (uint64_t)approx;

    x87_u128_native q2 = (x87_u128_native)q * (x87_u128_native)q;
    if (q2 < N) {
        const x87_u128_native diff = N - q2;
        const double diff_d = (double)(uint64_t)(diff >> 64) * 18446744073709551616.0 + (double)(uint64_t)diff;
        const uint64_t delta = (uint64_t)(diff_d * inv_2q);
        q = (delta > UINT64_MAX - q) ? UINT64_MAX : (q + delta);
    } else if (N < q2) {
        const x87_u128_native diff = q2 - N;
        const double diff_d = (double)(uint64_t)(diff >> 64) * 18446744073709551616.0 + (double)(uint64_t)diff;
        const uint64_t delta = (uint64_t)(diff_d * inv_2q);
        q = (delta >= q - ibit) ? ibit : (q - delta);
    }

    q2 = (x87_u128_native)q * (x87_u128_native)q;
    while (N < q2) {
        q2 -= ((x87_u128_native)q << 1) - 1u;
        --q;
    }
    x87_u128_native rem = N - q2;
    while (q < UINT64_MAX) {
        const x87_u128_native step = ((x87_u128_native)q << 1) | 1u;
        if (step <= rem) {
            rem -= step;
            ++q;
        } else {
            break;
        }
    }
    if (rem != 0u) {
        if (inexact_out) *inexact_out = true;
        if (rem > (x87_u128_native)q) {
            ++q;
            if (q == 0u) {
                q = ibit;
                ++res_exp;
            }
        }
    }
    out->sig = q;
    out->se = (uint16_t)res_exp;
    return true;
#else
    (void)a;
    (void)out;
    (void)inexact_out;
    return false;
#endif
}

#endif /* LIBX87_DETAIL_FAST_H */
