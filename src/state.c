/* state.c -- Stateful x87_state_t (accumulated exception flags, optional x86-32
 * hardware execution, Win32 ST0 returns) and hardware control-word helpers.
 */
#include "ext80_internal.h"

#include <assert.h>
#include <fenv.h>

/* ── Hardware x87 control-word utilities ────────────────────────────────── */

static uint16_t x87_soft_cw_from_fenv(void)
{
    unsigned rounding = 0u;
    switch (fegetround()) {
#ifdef FE_DOWNWARD
    case FE_DOWNWARD: rounding = 1u; break;
#endif
#ifdef FE_UPWARD
    case FE_UPWARD: rounding = 2u; break;
#endif
#ifdef FE_TOWARDZERO
    case FE_TOWARDZERO: rounding = 3u; break;
#endif
    default: break;
    }
    return (uint16_t)((rounding << 10) | 0x037fu);
}

uint16_t x87_hw_read_cw(void)
{
#if defined(_MSC_VER) && defined(_M_IX86)
    uint16_t cw;
    __asm fnstcw cw
    return cw;
#elif defined(__i386__)
    uint16_t cw;
    __asm__ __volatile__("fnstcw %0" : "=m"(cw));
    return cw;
#else
    return x87_soft_cw_from_fenv();
#endif
}

static void x87_hw_set_precision(uint16_t cw, uint16_t precision)
{
    if ((cw & 0x0300u) == precision) return;
#if defined(_MSC_VER) && defined(_M_IX86)
    const uint16_t selected = (uint16_t)((cw & 0xfcffu) | precision);
    __asm fldcw selected
#elif defined(__i386__)
    const uint16_t selected = (uint16_t)((cw & 0xfcffu) | precision);
    __asm__ __volatile__("fldcw %0" : : "m"(selected));
#else
    (void)precision;
#endif
}

uint16_t x87_hw_enter_extended(void)
{
    const uint16_t cw = x87_hw_read_cw();
    x87_hw_set_precision(cw, 0x0300u);
    return (uint16_t)(cw & 0x0300u);
}

void x87_hw_leave_extended(uint16_t saved_precision)
{
    x87_hw_set_precision(x87_hw_read_cw(), saved_precision);
}

/* ── x87_state_t lifecycle & flags ──────────────────────────────────────── */

void x87_state_init(x87_state_t *st, x87_prec_t prec, x87_round_t round)
{
    x87_state_init_native(st, prec, round, false, false);
}

void x87_state_init_native(x87_state_t *st, x87_prec_t prec, x87_round_t round,
                           bool native_arithmetic, bool native_transcendental)
{
    assert(prec == X87_PREC_24 || prec == X87_PREC_53 || prec == X87_PREC_64);
    assert(round >= X87_ROUND_NEAREST && round <= X87_ROUND_TO_ZERO);
    st->ctx = x87_ctx_make(prec, round);
    st->flags = 0u;
    st->fast_inexact = false;
    st->native_arithmetic = native_arithmetic;
    st->native_transcendental = native_transcendental;
}

void x87_state_set_precision(x87_state_t *st, x87_prec_t prec)
{
    assert(prec == X87_PREC_24 || prec == X87_PREC_53 || prec == X87_PREC_64);
    st->ctx = x87_ctx_make(prec, (x87_round_t)st->ctx.round);
}

void x87_state_set_rounding(x87_state_t *st, x87_round_t round)
{
    assert(round >= X87_ROUND_NEAREST && round <= X87_ROUND_TO_ZERO);
    st->ctx = x87_ctx_make((x87_prec_t)st->ctx.prec, round);
}

unsigned x87_state_get_exceptions(const x87_state_t *st)
{
    return (st->flags & 0x3fu) | (st->fast_inexact ? (unsigned)X87_EXC_INEXACT : 0u);
}

void x87_state_clear_exceptions(x87_state_t *st)
{
    st->flags = 0u;
    st->fast_inexact = false;
}

void x87_state_raise_exceptions(x87_state_t *st, unsigned flags)
{
    st->flags |= (flags & 0x3fu);
}

/* ── Conversions & Win32 ST0 transport ──────────────────────────────────── */

x87_float80_t x87_state_load_f32_slow(x87_state_t *st, float v)
{
    return x87_from_f32_f(v, &st->flags);
}

x87_float80_t x87_state_load_f64_slow(x87_state_t *st, double v)
{
    return x87_from_f64_f(v, &st->flags);
}

x87_float80_t x87_state_load_i32(x87_state_t *st, int32_t v)
{
    (void)st;
    return x87_from_i32(v);
}

float x87_state_store_f32_slow(x87_state_t *st, x87_float80_t a)
{
    return x87_to_f32_f(st->ctx, a, &st->flags);
}

double x87_state_store_f64_slow(x87_state_t *st, x87_float80_t a)
{
    return x87_to_f64_f(st->ctx, a, &st->flags);
}

#if defined(_MSC_VER) && defined(_M_IX86)
static __declspec(naked) double __cdecl x87_st0_return_f64(const uint8_t *bytes)
{
    __asm {
        mov eax, [esp+4]
        fld tbyte ptr [eax]
        ret
    }
}

static __declspec(naked) float __cdecl x87_st0_return_f32(const uint8_t *bytes)
{
    __asm {
        mov eax, [esp+4]
        fld tbyte ptr [eax]
        ret
    }
}
#endif

float x87_state_return_f32(x87_state_t *st, x87_float80_t a)
{
#if defined(_MSC_VER) && defined(_M_IX86)
    (void)st;
    uint8_t bytes[10];
    x87_to_bytes(a, bytes);
    return x87_st0_return_f32(bytes);
#else
    return x87_state_store_f32(st, a);
#endif
}

double x87_state_return_f64(x87_state_t *st, x87_float80_t a)
{
#if defined(_MSC_VER) && defined(_M_IX86)
    (void)st;
    uint8_t bytes[10];
    x87_to_bytes(a, bytes);
    return x87_st0_return_f64(bytes);
#else
    return x87_state_store_f64(st, a);
#endif
}

/* ── Core arithmetic & transcendentals ──────────────────────────────────── */

x87_float80_t x87_state_add_slow(x87_state_t *st, x87_float80_t a, x87_float80_t b, unsigned neg_b)
{
    return x87_add_f(st->ctx, a, b, neg_b, &st->flags);
}

x87_float80_t x87_state_mul_slow(x87_state_t *st, x87_float80_t a, x87_float80_t b)
{
    return x87_mul_f(st->ctx, a, b, &st->flags);
}

x87_float80_t x87_state_div_slow(x87_state_t *st, x87_float80_t a, x87_float80_t b)
{
    return x87_div_f(st->ctx, a, b, &st->flags);
}

x87_float80_t x87_state_sqrt(x87_state_t *st, x87_float80_t a)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_arithmetic && x87_state_use_native(st)) return x87_native_sqrt(a);
#endif
    return x87_sqrt_f(st->ctx, a, &st->flags);
}

x87_rel_t x87_state_compare(x87_state_t *st, x87_float80_t a, x87_float80_t b, bool quiet)
{
    return x87_compare_f(a, b, quiet, &st->flags);
}

x87_float80_t x87_state_round_int(x87_state_t *st, x87_float80_t a)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_arithmetic && x87_state_use_native(st)) return x87_native_round_int(a);
#endif
    return x87_round_int_f(st->ctx, a, &st->flags);
}

x87_float80_t x87_state_scale(x87_state_t *st, x87_float80_t a, x87_float80_t exp_val)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_arithmetic && x87_state_use_native(st)) return x87_native_scale(a, exp_val);
#endif
    return x87_scale_f(st->ctx, a, exp_val, &st->flags);
}

x87_float80_t x87_state_ln2(const x87_state_t *st)   { return x87_ln2(st->ctx); }
x87_float80_t x87_state_log2e(const x87_state_t *st) { return x87_log2e(st->ctx); }
x87_float80_t x87_state_pi(const x87_state_t *st)    { return x87_pi(st->ctx); }
x87_float80_t x87_state_l2t(const x87_state_t *st)   { return x87_l2t(st->ctx); }
x87_float80_t x87_state_lg2(const x87_state_t *st)   { return x87_lg2(st->ctx); }

x87_float80_t x87_state_sin(x87_state_t *st, x87_float80_t a, bool *out_of_range)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_transcendental && x87_state_use_native(st)) {
        const unsigned exponent = a.se & 0x7fffu;
        if (out_of_range) {
            *out_of_range = exponent >= (0x3fffu + 63u) && exponent < 0x7fffu && (a.sig >> 63) != 0u;
        }
        return x87_native_sin(a);
    }
#endif
    return x87_sin_f(st->ctx, a, out_of_range, &st->flags);
}

x87_float80_t x87_state_cos(x87_state_t *st, x87_float80_t a, bool *out_of_range)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_transcendental && x87_state_use_native(st)) {
        const unsigned exponent = a.se & 0x7fffu;
        if (out_of_range) {
            *out_of_range = exponent >= (0x3fffu + 63u) && exponent < 0x7fffu && (a.sig >> 63) != 0u;
        }
        return x87_native_cos(a);
    }
#endif
    return x87_cos_f(st->ctx, a, out_of_range, &st->flags);
}

x87_float80_t x87_state_tan(x87_state_t *st, x87_float80_t a, bool *out_of_range)
{
    return x87_tan_f(st->ctx, a, out_of_range, &st->flags);
}

x87_float80_t x87_state_atan2(x87_state_t *st, x87_float80_t y, x87_float80_t x)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_transcendental && x87_state_use_native(st)) return x87_native_atan2(y, x);
#endif
    return x87_atan2_f(st->ctx, y, x, &st->flags);
}

x87_float80_t x87_state_asin(x87_state_t *st, x87_float80_t a)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_arithmetic || st->native_transcendental) {
        x87_state_t rt;
        x87_state_init_native(&rt, (x87_prec_t)st->ctx.prec, X87_ROUND_NEAREST,
                              st->native_arithmetic, st->native_transcendental);
        const double rounded = x87_state_store_f64(&rt, a);
        uint64_t bits;
        memcpy(&bits, &rounded, sizeof(bits));
        const uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffu);
        const uint64_t frac = bits & UINT64_C(0xfffffffffffff);
        x87_float80_t res;
        if (exp < 0x3ffu) {
            const x87_float80_t one = x87_state_load_f64(&rt, 1.0);
            const x87_float80_t root = x87_state_sqrt(&rt,
                x87_state_mul(&rt, x87_state_add(&rt, one, a), x87_state_sub(&rt, one, a)));
            res = x87_state_atan2(&rt, a, root);
        } else if (exp == 0x3ffu && frac == 0u) {
            res = x87_from_bits((bits >> 63) ? 0xbfffu : 0x3fffu, UINT64_C(0xc90fdaa22168c235));
        } else if (exp == 0x7ffu && frac != 0u) {
            x87_state_raise_exceptions(st, x87_state_get_exceptions(&rt));
            return x87_quiet_nan_f(a, &st->flags);
        } else {
            x87_state_raise_exceptions(st, X87_EXC_INVALID | x87_state_get_exceptions(&rt));
            return x87_default_nan();
        }
        if (st->ctx.prec != X87_PREC_53 || st->ctx.round != X87_ROUND_NEAREST) {
            res = x87_state_load_f64(&rt, x87_state_store_f64(&rt, res));
        }
        x87_state_raise_exceptions(st, x87_state_get_exceptions(&rt));
        return res;
    }
#endif
    return x87_asin_f(st->ctx, a, &st->flags);
}

x87_float80_t x87_state_acos(x87_state_t *st, x87_float80_t a)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_arithmetic || st->native_transcendental) {
        x87_state_t rt;
        x87_state_init_native(&rt, (x87_prec_t)st->ctx.prec, X87_ROUND_NEAREST,
                              st->native_arithmetic, st->native_transcendental);
        const double rounded = x87_state_store_f64(&rt, a);
        uint64_t bits;
        memcpy(&bits, &rounded, sizeof(bits));
        const uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffu);
        const uint64_t frac = bits & UINT64_C(0xfffffffffffff);
        x87_float80_t res;
        if (exp < 0x3ffu) {
            const x87_float80_t one = x87_state_load_f64(&rt, 1.0);
            const x87_float80_t root = x87_state_sqrt(&rt,
                x87_state_mul(&rt, x87_state_add(&rt, one, a), x87_state_sub(&rt, one, a)));
            res = x87_state_atan2(&rt, root, a);
        } else if (exp == 0x3ffu && frac == 0u) {
            res = (bits >> 63) ? x87_from_bits(0x4000u, UINT64_C(0xc90fdaa22168c235))
                               : x87_from_bits(0u, 0u);
        } else if (exp == 0x7ffu && frac != 0u) {
            x87_state_raise_exceptions(st, x87_state_get_exceptions(&rt));
            return x87_quiet_nan_f(a, &st->flags);
        } else {
            x87_state_raise_exceptions(st, X87_EXC_INVALID | x87_state_get_exceptions(&rt));
            return x87_default_nan();
        }
        if (st->ctx.prec != X87_PREC_53 || st->ctx.round != X87_ROUND_NEAREST) {
            res = x87_state_load_f64(&rt, x87_state_store_f64(&rt, res));
        }
        x87_state_raise_exceptions(st, x87_state_get_exceptions(&rt));
        return res;
    }
#endif
    return x87_acos_f(st->ctx, a, &st->flags);
}

x87_float80_t x87_state_f2xm1(x87_state_t *st, x87_float80_t a)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_transcendental && x87_state_use_native(st)) return x87_native_f2xm1(a);
#endif
    return x87_f2xm1_f(st->ctx, a, &st->flags);
}

x87_float80_t x87_state_fyl2x(x87_state_t *st, x87_float80_t x, x87_float80_t y)
{
#if defined(_M_IX86) || defined(__i386__)
    if (st->native_transcendental && x87_state_use_native(st)) return x87_native_fyl2x(x, y);
#endif
    return x87_fyl2x_f(st->ctx, x, y, &st->flags);
}

x87_float80_t x87_state_exp(x87_state_t *st, x87_float80_t a)
{
    const x87_float80_t t = x87_state_mul(st, a, x87_state_log2e(st));
    const x87_float80_t k = x87_state_round_int(st, t);
    const x87_float80_t frac = x87_state_sub(st, t, k);
    const x87_float80_t one = x87_state_load_f64(st, 1.0);
    const x87_float80_t y = x87_state_add(st, x87_state_f2xm1(st, frac), one);
    return x87_state_scale(st, y, k);
}
