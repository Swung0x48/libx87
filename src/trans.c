/* trans.c -- Intel x87 constants and 128-bit Q2.126 fixed-point transcendentals
 * (fsin, fcos, fptan, fpatan, f2xm1, fyl2x, exp, and MSVC CRT asin/acos).
 */
#include "ext80_internal.h"

/* ── x87 constants (rounded by RC, independent of PC, never set INEXACT) ── */

x87_float80_t x87_ln2(x87_ctx_t ctx)
{
    const uint64_t sig = UINT64_C(0xb17217f7d1cf79ac) -
                         (uint64_t)(ctx.round == X87_ROUND_DOWN || ctx.round == X87_ROUND_TO_ZERO);
    return x87_from_bits(0x3ffeu, sig);
}

x87_float80_t x87_log2e(x87_ctx_t ctx)
{
    const uint64_t sig = UINT64_C(0xb8aa3b295c17f0bc) -
                         (uint64_t)(ctx.round == X87_ROUND_DOWN || ctx.round == X87_ROUND_TO_ZERO);
    return x87_from_bits(0x3fffu, sig);
}

x87_float80_t x87_pi(x87_ctx_t ctx)
{
    const uint64_t sig = UINT64_C(0xc90fdaa22168c235) -
                         (uint64_t)(ctx.round == X87_ROUND_DOWN || ctx.round == X87_ROUND_TO_ZERO);
    return x87_from_bits(0x4000u, sig);
}

x87_float80_t x87_l2t(x87_ctx_t ctx)
{
    const uint64_t sig = UINT64_C(0xd49a784bcd1b8afe) +
                         (uint64_t)(ctx.round == X87_ROUND_UP);
    return x87_from_bits(0x4000u, sig);
}

x87_float80_t x87_lg2(x87_ctx_t ctx)
{
    const uint64_t sig = UINT64_C(0x9a209a84fbcff799) -
                         (uint64_t)(ctx.round == X87_ROUND_DOWN || ctx.round == X87_ROUND_TO_ZERO);
    return x87_from_bits(0x3ffdu, sig);
}

/* ── Exact Q2.126 fixed-point tables ────────────────────────────────────── */

static const x87_u128_t Q126_ONE     = U128_INIT(0x4000000000000000, 0x0000000000000000);
static const x87_u128_t Q126_TWO     = U128_INIT(0x8000000000000000, 0x0000000000000000);
static const x87_u128_t Q126_PI_HALF = U128_INIT(0x6487ed5110b4611a, 0x62633145c06e0e69);
static const x87_u128_t Q126_PI      = U128_INIT(0xc90fdaa22168c234, 0xc4c6628b80dc1cd1);
static const x87_u128_t Q126_LN2     = U128_INIT(0x2c5c85fdf473de6a, 0xf278ece600fcbdac);
static const x87_u128_t Q126_LOG2E   = U128_INIT(0x5c551d94ae0bf85d, 0xdf43ff68348e9f44);

static const x87_u128_t Q126_INV_FACT[23] = {
    U128_INIT(0x4000000000000000, 0x0000000000000000), /* 1/0! */
    U128_INIT(0x4000000000000000, 0x0000000000000000), /* 1/1! */
    U128_INIT(0x2000000000000000, 0x0000000000000000), /* 1/2! */
    U128_INIT(0x0aaaaaaaaaaaaaaa, 0xaaaaaaaaaaaaaaab), /* 1/3! */
    U128_INIT(0x02aaaaaaaaaaaaaa, 0xaaaaaaaaaaaaaaab), /* 1/4! */
    U128_INIT(0x0088888888888888, 0x8888888888888889), /* 1/5! */
    U128_INIT(0x0016c16c16c16c16, 0xc16c16c16c16c16c), /* 1/6! */
    U128_INIT(0x0003403403403403, 0x4034034034034034), /* 1/7! */
    U128_INIT(0x0000680680680680, 0x6806806806806807), /* 1/8! */
    U128_INIT(0x00000b8ef1d2ab63, 0x99c7d560e4472801), /* 1/9! */
    U128_INIT(0x00000127e4fb7789, 0xf5c72ef016d3ea66), /* 1/10! */
    U128_INIT(0x0000001ae64567f5, 0x44e38fe747e4b838), /* 1/11! */
    U128_INIT(0x000000023ddb1dff, 0x1b12f6a89b530f5a), /* 1/12! */
    U128_INIT(0x000000002c248c27, 0x50da12f9470663a4), /* 1/13! */
    U128_INIT(0x0000000003272e95, 0x180f93a4175be28c), /* 1/14! */
    U128_INIT(0x000000000035cfe7, 0xce67703e23b0cad6), /* 1/15! */
    U128_INIT(0x0000000000035cfe, 0x7ce67703e23b0cad), /* 1/16! */
    U128_INIT(0x00000000000032a5, 0x8ee0615a94d64c0a), /* 1/17! */
    U128_INIT(0x00000000000002d0, 0x4f0c772fb2ef7601), /* 1/18! */
    U128_INIT(0x0000000000000025, 0xe9368d0282ae4994), /* 1/19! */
    U128_INIT(0x0000000000000001, 0xe542ba402022507b), /* 1/20! */
    U128_INIT(0x0000000000000000, 0x171b8ef6dcf5718c), /* 1/21! */
    U128_INIT(0x0000000000000000, 0x010ce396db7f8529)  /* 1/22! */
};

static const x87_u128_t Q126_ATAN_TAB[17] = {
    U128_INIT(0x0000000000000000, 0x0000000000000000), /* atan( 0/16) */
    U128_INIT(0x03feab76e59fbd38, 0xdb2c9e4b7038b835), /* atan( 1/16) */
    U128_INIT(0x07f56ea6ab0bdb71, 0x9644bcc4f9f44478), /* atan( 2/16) */
    U128_INIT(0x0bdcbda5e72d8113, 0x47b0b4f881c9c748), /* atan( 3/16) */
    U128_INIT(0x0fadbafc96406eb1, 0x56dc79ef5f7a217e), /* atan( 4/16) */
    U128_INIT(0x1362773707ebcbcd, 0x38b576931a4f5e65), /* atan( 5/16) */
    U128_INIT(0x16f61941e4def08e, 0x715464245b9fc890), /* atan( 6/16) */
    U128_INIT(0x1a64eec3cc23fcb6, 0xc84f92bd2003ce27), /* atan( 7/16) */
    U128_INIT(0x1dac670561bb4f68, 0xadfc88bd978751a0), /* atan( 8/16) */
    U128_INIT(0x20cafd29b6619f8a, 0x92da8272d8694570), /* atan( 9/16) */
    U128_INIT(0x23c01757bdfd67e6, 0xd720d78599710dd2), /* atan(10/16) */
    U128_INIT(0x268be0399c6f7688, 0x1089be388813fcef), /* atan(11/16) */
    U128_INIT(0x292f1f464d3dc249, 0x066a1fca915f6b28), /* atan(12/16) */
    U128_INIT(0x2bab130e2d363020, 0x051c978bcf9481c3), /* atan(13/16) */
    U128_INIT(0x2e014f8af08c679c, 0xf2cb69548429110f), /* atan(14/16) */
    U128_INIT(0x3033a16e2b149990, 0x227758b11ba4be89), /* atan(15/16) */
    U128_INIT(0x3243f6a8885a308d, 0x313198a2e0370734)  /* atan(16/16) = pi/4 */
};

static const x87_u128_t Q126_LOG2_TAB[17] = {
    U128_INIT(0x0000000000000000, 0x0000000000000000), /* log2(16/16) */
    U128_INIT(0x0598fdbeb244c59f, 0x3314e0985115d6b1), /* log2(17/16) */
    U128_INIT(0x0ae00d1cfdeb43cf, 0xd00589050345d6e9), /* log2(18/16) */
    U128_INIT(0x0fde0b5c81340511, 0xd46ccc53c2779af9), /* log2(19/16) */
    U128_INIT(0x149a784bcd1b8afe, 0x492bf6ff4dafdb4d), /* log2(20/16) */
    U128_INIT(0x191bba891f1708b4, 0xb2b5056b869c5586), /* log2(21/16) */
    U128_INIT(0x1d6753e032ea0efe, 0x3ebe1990555535b0), /* log2(22/16) */
    U128_INIT(0x21820a01ac754cb1, 0x04aea536c4bbc2aa), /* log2(23/16) */
    U128_INIT(0x2570068e7ef5a1e7, 0xe802c48281a2eb74), /* log2(24/16) */
    U128_INIT(0x2934f0979a3715fc, 0x9257edfe9b5fb69a), /* log2(25/16) */
    U128_INIT(0x2cd4011c8f11979a, 0x5db68721ca60d448), /* log2(26/16) */
    U128_INIT(0x305013ab7ce0e5b7, 0xb8084d8784e8c25d), /* log2(27/16) */
    U128_INIT(0x33abb3faa02166cc, 0xcab240e904f96a12), /* log2(28/16) */
    U128_INIT(0x36e9291eaa65b496, 0x96e2866c718dd9c8), /* log2(29/16) */
    U128_INIT(0x3a0a7eda4c112ce6, 0x312ebb81cf52c6c1), /* log2(30/16) */
    U128_INIT(0x3d118d66c4d4e554, 0x43478fe03ef1c515), /* log2(31/16) */
    U128_INIT(0x4000000000000000, 0x0000000000000000)  /* log2(32/16) */
};

static const x87_u128_t Q126_INV_ODD[11] = {
    U128_INIT(0x4000000000000000, 0x0000000000000000), /* 1/1 */
    U128_INIT(0x1555555555555555, 0x5555555555555555), /* 1/3 */
    U128_INIT(0x0ccccccccccccccc, 0xcccccccccccccccd), /* 1/5 */
    U128_INIT(0x0924924924924924, 0x9249249249249249), /* 1/7 */
    U128_INIT(0x071c71c71c71c71c, 0x71c71c71c71c71c7), /* 1/9 */
    U128_INIT(0x05d1745d1745d174, 0x5d1745d1745d1746), /* 1/11 */
    U128_INIT(0x04ec4ec4ec4ec4ec, 0x4ec4ec4ec4ec4ec5), /* 1/13 */
    U128_INIT(0x0444444444444444, 0x4444444444444444), /* 1/15 */
    U128_INIT(0x03c3c3c3c3c3c3c3, 0xc3c3c3c3c3c3c3c4), /* 1/17 */
    U128_INIT(0x035e50d79435e50d, 0x79435e50d79435e5), /* 1/19 */
    U128_INIT(0x030c30c30c30c30c, 0x30c30c30c30c30c3)  /* 1/21 */
};

/* ── Q2.126 arithmetic helpers ──────────────────────────────────────────── */

static inline x87_u128_t q126_mul(x87_u128_t a, x87_u128_t b)
{
#if defined(__SIZEOF_INT128__)
    __extension__ typedef unsigned __int128 nu128;
    const nu128 ll = (nu128)a.lo * (nu128)b.lo;
    const nu128 lh = (nu128)a.lo * (nu128)b.hi;
    const nu128 hl = (nu128)a.hi * (nu128)b.lo;
    const nu128 hh = (nu128)a.hi * (nu128)b.hi;

    const nu128 mid = (ll >> 64) + (uint64_t)lh + (uint64_t)hl;
    const nu128 hi = hh + (lh >> 64) + (hl >> 64) + (mid >> 64);
    const uint64_t w1 = (uint64_t)mid;
    const uint64_t w2 = (uint64_t)hi;
    const uint64_t w3 = (uint64_t)(hi >> 64);
    const nu128 res = (((nu128)((w3 << 2) | (w2 >> 62)) << 64) |
                       ((w2 << 2) | (w1 >> 62))) + ((w1 >> 61) & 1u);
    return u128_make((uint64_t)(res >> 64), (uint64_t)res);
#else
    const x87_u128_t ll = u128_mul64(a.lo, b.lo);
    const x87_u128_t lh = u128_mul64(a.lo, b.hi);
    const x87_u128_t hl = u128_mul64(a.hi, b.lo);
    const x87_u128_t hh = u128_mul64(a.hi, b.hi);

    uint64_t w1 = ll.hi;
    uint64_t c1 = 0u;
    w1 += lh.lo; c1 += (w1 < lh.lo);
    w1 += hl.lo; c1 += (w1 < hl.lo);

    uint64_t w2 = hh.lo;
    uint64_t c2 = 0u;
    w2 += lh.hi; c2 += (w2 < lh.hi);
    w2 += hl.hi; c2 += (w2 < hl.hi);
    w2 += c1;    c2 += (w2 < c1);

    const uint64_t w3 = hh.hi + c2;
    const uint64_t r_hi = (w3 << 2) | (w2 >> 62);
    const uint64_t r_lo = (w2 << 2) | (w1 >> 62);
    const uint64_t rnd = (w1 >> 61) & 1u;
    return u128_add(u128_make(r_hi, r_lo), u128_make(0u, rnd));
#endif
}

static inline x87_u128_t q126_mul_small(x87_u128_t a, x87_u128_t b)
{
    const x87_u128_t p_hi = u128_mul64(a.hi, b.hi);
    const x87_u128_t p_lo = u128_mul64(a.hi, b.lo);
    const x87_u128_t sum = u128_add(p_hi, u128_make(0u, p_lo.hi));
    return u128_shl(sum, 2);
}

static void q126_normalize(x87_u128_t v, int *exp_out, uint64_t *hi_out, uint64_t *lo_out)
{
    int shift;
    uint64_t hi, lo;
    if (v.hi != 0u) {
        shift = x87_clz64(v.hi);
        if (shift > 0) {
            hi = (v.hi << shift) | (v.lo >> (64 - shift));
            lo = v.lo << shift;
        } else {
            hi = v.hi;
            lo = v.lo;
        }
    } else {
        const int lz = x87_clz64(v.lo);
        shift = 64 + lz;
        hi = v.lo << lz;
        lo = 0u;
    }
    *exp_out = 0x3fff + 1 - shift;
    *hi_out = hi;
    *lo_out = lo;
}

static x87_float80_t q126_to_ext80_f(x87_ctx_t ctx, uint32_t sign, x87_u128_t v, unsigned *flags)
{
    if (v.hi == 0u && v.lo == 0u) {
        return x87_from_bits((uint16_t)(sign << 15), 0u);
    }
    int exp;
    uint64_t hi, lo;
    q126_normalize(v, &exp, &hi, &lo);
    const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
    return x87_round_pack_f(full_ctx, sign, exp, hi, lo, flags);
}

static x87_u128_t ext80_mag_to_q126(int exp_unb, uint64_t sig)
{
    const int shift = 1 - exp_unb;
    if (shift <= 0) return u128_shl(u128_make(sig, 0u), -shift);
    if (shift < 64) return u128_make(sig >> shift, sig << (64 - shift));
    if (shift < 128) return u128_make(0u, sig >> (shift - 64));
    return u128_make(0u, 0u);
}

/* Reciprocal 1 / b in Q2.126 for b in [1.0, 2.0] (Newton-Raphson, ~125-bit accurate). */
static x87_u128_t q126_recip_1_2(x87_u128_t b)
{
    const double bd = (double)b.hi * (1.0 / 4611686018427387904.0);
    const double rd = 1.0 / bd;
    const uint64_t r0_hi = (uint64_t)(rd * 4611686018427387904.0);
    x87_u128_t r = u128_make(r0_hi, 0u);
    for (int i = 0; i < 2; ++i) {
        const x87_u128_t br = q126_mul(b, r);
        const x87_u128_t two_minus_br = u128_sub(Q126_TWO, br);
        r = q126_mul(r, two_minus_br);
    }
    return r;
}

/* ── Shared 66-bit Intel Pentium pi/2 range reduction ───────────────────── */

static uint64_t x87_reduce_pi_half(int e_unb, uint64_t sig, x87_u128_t *r_out, bool *r_neg_out)
{
    if (e_unb < -1 || (e_unb == -1 && sig < UINT64_C(0xc90fdaa22168c234))) {
        *r_out = ext80_mag_to_q126(e_unb, sig);
        *r_neg_out = false;
        return 0u;
    }

    const x87_u128_t P = U128_C(0x0000000000000003, 0x243f6a8885a308d3);
    const uint64_t P_top = UINT64_C(0xc90fdaa22168c234);
    const x87_u128_t X = u128_shl(u128_make(0u, sig), e_unb + 2);
    const uint64_t x2_hi = X.hi >> 2;
    const uint64_t x2_lo = (X.lo >> 2) | (X.hi << 62);
    uint64_t rem_tmp;
    uint64_t q = (x2_hi < P_top) ? u128_div64(x2_hi, x2_lo, P_top, &rem_tmp) : UINT64_MAX;
    x87_u128_t prod = u128_mul64(q, P.lo);
    prod.hi += q * 3u;
    while (u128_lt(X, prod)) {
        --q;
        prod = u128_sub(prod, P);
    }
    x87_u128_t rem = u128_sub(X, prod);
    while (u128_le(P, rem)) {
        ++q;
        rem = u128_sub(rem, P);
    }
    bool r_neg = false;
    const x87_u128_t half_P = U128_C(0x0000000000000001, 0x921fb54442d18469);
    if (u128_lt(half_P, rem)) {
        ++q;
        rem = u128_sub(P, rem);
        r_neg = true;
    }
    *r_out = u128_shl(rem, 61);
    *r_neg_out = r_neg;
    return q;
}

static x87_u128_t q126_eval_sin(x87_u128_t r, x87_u128_t r2, x87_u128_t r4)
{
    x87_u128_t acc = u128_sub(Q126_INV_FACT[19], q126_mul_small(r2, Q126_INV_FACT[21]));
    acc = u128_add(u128_sub(Q126_INV_FACT[15], q126_mul_small(r2, Q126_INV_FACT[17])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[11], q126_mul_small(r2, Q126_INV_FACT[13])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[7], q126_mul_small(r2, Q126_INV_FACT[9])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[3], q126_mul(r2, Q126_INV_FACT[5])),
                   q126_mul(r4, acc));
    return q126_mul(r, u128_sub(Q126_INV_FACT[1], q126_mul(r2, acc)));
}

static x87_u128_t q126_eval_cos(x87_u128_t r2, x87_u128_t r4)
{
    x87_u128_t acc = u128_sub(Q126_INV_FACT[20], q126_mul_small(r2, Q126_INV_FACT[22]));
    acc = u128_add(u128_sub(Q126_INV_FACT[16], q126_mul_small(r2, Q126_INV_FACT[18])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[12], q126_mul_small(r2, Q126_INV_FACT[14])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[8], q126_mul_small(r2, Q126_INV_FACT[10])),
                   q126_mul_small(r4, acc));
    acc = u128_add(u128_sub(Q126_INV_FACT[4], q126_mul(r2, Q126_INV_FACT[6])),
                   q126_mul(r4, acc));
    const x87_u128_t head = u128_sub(Q126_ONE, q126_mul(r2, Q126_INV_FACT[2]));
    return u128_add(head, q126_mul(r4, acc));
}

/* ── fsin / fcos ────────────────────────────────────────────────────────── */

static x87_float80_t x87_sincos_f(x87_ctx_t ctx, x87_float80_t a, bool is_cos,
                                  bool *out_of_range, unsigned *flags)
{
    if (out_of_range) *out_of_range = false;
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(a)) return x87_quiet_nan_f(a, flags);
    if (x87_is_inf(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_zero(a)) {
        return is_cos ? x87_from_bits(0x3fffu, X87_IBIT) : a;
    }

    const uint32_t x_sign = (uint32_t)(a.se >> 15);
    int exp_n;
    uint64_t sig;
    x87_norm_finite_f(a, &exp_n, &sig, flags);
    const int e_unb = exp_n - 0x3fff;

    if (e_unb >= 63) {
        if (out_of_range) *out_of_range = true;
        return a;
    }

    x87_raise(flags, X87_EXC_INEXACT);

    if (e_unb < -33) {
        const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
        if (is_cos) {
            return x87_round_pack_f(full_ctx, 0u, 0x3ffeu, UINT64_MAX, UINT64_MAX, flags);
        }
        uint64_t s = sig - 1u;
        int e = exp_n;
        if ((s & X87_IBIT) == 0u) {
            s = UINT64_MAX;
            --e;
        }
        return x87_round_pack_f(full_ctx, x_sign, e, s, UINT64_MAX, flags);
    }

    x87_u128_t r;
    bool r_neg = false;
    const uint64_t q = x87_reduce_pi_half(e_unb, sig, &r, &r_neg);

    const uint32_t quad = (uint32_t)(q & 3u);
    const bool eval_cos = is_cos ? ((quad & 1u) == 0u) : ((quad & 1u) != 0u);
    uint32_t out_sign;
    if (!is_cos) {
        if (quad == 0u) out_sign = x_sign ^ (uint32_t)r_neg;
        else if (quad == 1u) out_sign = x_sign;
        else if (quad == 2u) out_sign = x_sign ^ (uint32_t)r_neg ^ 1u;
        else out_sign = x_sign ^ 1u;
    } else {
        if (quad == 0u) out_sign = 0u;
        else if (quad == 1u) out_sign = (uint32_t)r_neg ^ 1u;
        else if (quad == 2u) out_sign = 1u;
        else out_sign = (uint32_t)r_neg;
    }

    if (r.hi == 0u && r.lo == 0u) {
        if (eval_cos) return x87_from_bits((uint16_t)((out_sign << 15) | 0x3fffu), X87_IBIT);
        return x87_from_bits((uint16_t)(out_sign << 15), 0u);
    }

    const x87_u128_t r2 = q126_mul(r, r);
    const x87_u128_t r4 = q126_mul(r2, r2);
    const x87_u128_t val = eval_cos ? q126_eval_cos(r2, r4) : q126_eval_sin(r, r2, r4);
    return q126_to_ext80_f(ctx, out_sign, val, flags);
}

x87_float80_t x87_sin_f(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range, unsigned *flags)
{
    return x87_sincos_f(ctx, a, false, out_of_range, flags);
}

x87_float80_t x87_cos_f(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range, unsigned *flags)
{
    return x87_sincos_f(ctx, a, true, out_of_range, flags);
}

/* ── fptan ──────────────────────────────────────────────────────────────── */

x87_float80_t x87_tan_f(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range, unsigned *flags)
{
    if (out_of_range) *out_of_range = false;
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(a)) return x87_quiet_nan_f(a, flags);
    if (x87_is_inf(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_zero(a)) return a;

    const uint32_t x_sign = (uint32_t)(a.se >> 15);
    int exp_n;
    uint64_t sig;
    x87_norm_finite_f(a, &exp_n, &sig, flags);
    const int e_unb = exp_n - 0x3fff;

    if (e_unb >= 63) {
        if (out_of_range) *out_of_range = true;
        return a;
    }

    x87_raise(flags, X87_EXC_INEXACT);

    if (exp_n <= 0) {
        /* True subnormal: tan(x) ~= x, result subnormal. */
        const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
        x87_raise(flags, X87_EXC_UNDERFLOW);
        return x87_round_pack_f(full_ctx, x_sign, exp_n, sig, 1u, flags);
    }
    if (e_unb < -33) {
        /* |tan(x)| is strictly slightly greater than |x|. */
        const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
        return x87_round_pack_f(full_ctx, x_sign, exp_n, sig, 1u, flags);
    }

    x87_u128_t r;
    bool r_neg = false;
    const uint64_t q = x87_reduce_pi_half(e_unb, sig, &r, &r_neg);
    const uint32_t odd_quad = (uint32_t)(q & 1u);
    const uint32_t out_sign = x_sign ^ (uint32_t)r_neg ^ odd_quad;

    if (r.hi == 0u && r.lo == 0u) {
        if (odd_quad) {
            x87_raise(flags, X87_EXC_DIVBYZERO);
            return x87_from_bits((uint16_t)((out_sign << 15) | 0x7fffu), X87_IBIT);
        }
        return x87_from_bits((uint16_t)(out_sign << 15), 0u);
    }

    const x87_u128_t r2 = q126_mul(r, r);
    const x87_u128_t r4 = q126_mul(r2, r2);
    const x87_u128_t s_val = q126_eval_sin(r, r2, r4);
    const x87_u128_t c_val = q126_eval_cos(r2, r4);

    /* Normalize numerator and denominator to [1, 2) in Q2.126 and divide. */
    int num_e, den_e;
    uint64_t num_hi, num_lo, den_hi, den_lo;
    if (odd_quad) {
        q126_normalize(c_val, &num_e, &num_hi, &num_lo);
        q126_normalize(s_val, &den_e, &den_hi, &den_lo);
    } else {
        q126_normalize(s_val, &num_e, &num_hi, &num_lo);
        q126_normalize(c_val, &den_e, &den_hi, &den_lo);
    }
    const x87_u128_t q_num = u128_make(num_hi >> 1, (num_hi << 63) | (num_lo >> 1));
    const x87_u128_t q_den = u128_make(den_hi >> 1, (den_hi << 63) | (den_lo >> 1));
    const x87_u128_t quot = q126_mul(q_num, q126_recip_1_2(q_den));

    int q_e;
    uint64_t q_hi, q_lo;
    q126_normalize(quot, &q_e, &q_hi, &q_lo);
    const int final_exp = (num_e - den_e) + q_e;
    const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
    return x87_round_pack_f(full_ctx, out_sign, final_exp, q_hi, q_lo, flags);
}

/* ── fpatan ─────────────────────────────────────────────────────────────── */

x87_float80_t x87_atan2_f(x87_ctx_t ctx, x87_float80_t y, x87_float80_t x, unsigned *flags)
{
    if (x87_is_unsupported(y) || x87_is_unsupported(x)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(y) || x87_is_nan(x)) return x87_propagate_nan_f(y, x, flags);

    const uint32_t sy = (uint32_t)(y.se >> 15);
    const uint32_t sx = (uint32_t)(x.se >> 15);
    const bool yz = x87_is_zero(y);
    const bool xz = x87_is_zero(x);
    const bool yi = x87_is_inf(y);
    const bool xi = x87_is_inf(x);

    if (yz) {
        if (!xz && !xi && x87_is_denormal(x)) x87_raise(flags, X87_EXC_DENORMAL);
        if (sx) {
            x87_raise(flags, X87_EXC_INEXACT);
            return q126_to_ext80_f(ctx, sy, Q126_PI, flags);
        }
        return x87_from_bits((uint16_t)(sy << 15), 0u);
    }
    if (xz) {
        if (!yi && x87_is_denormal(y)) x87_raise(flags, X87_EXC_DENORMAL);
        x87_raise(flags, X87_EXC_INEXACT);
        return q126_to_ext80_f(ctx, sy, Q126_PI_HALF, flags);
    }
    if (yi && xi) {
        x87_raise(flags, X87_EXC_INEXACT);
        const x87_u128_t q = sx ? u128_sub(Q126_PI, Q126_ATAN_TAB[16]) : Q126_ATAN_TAB[16];
        return q126_to_ext80_f(ctx, sy, q, flags);
    }
    if (yi) {
        if (x87_is_denormal(x)) x87_raise(flags, X87_EXC_DENORMAL);
        x87_raise(flags, X87_EXC_INEXACT);
        return q126_to_ext80_f(ctx, sy, Q126_PI_HALF, flags);
    }
    if (xi) {
        if (x87_is_denormal(y)) x87_raise(flags, X87_EXC_DENORMAL);
        if (sx) {
            x87_raise(flags, X87_EXC_INEXACT);
            return q126_to_ext80_f(ctx, sy, Q126_PI, flags);
        }
        return x87_from_bits((uint16_t)(sy << 15), 0u);
    }

    int ey, ex;
    uint64_t my, mx;
    x87_norm_finite_f(y, &ey, &my, flags);
    x87_norm_finite_f(x, &ex, &mx, flags);

    const bool swap = (ey > ex) || (ey == ex && my > mx);
    const int e_num = swap ? ex : ey;
    const uint64_t m_num = swap ? mx : my;
    const int e_den = swap ? ey : ex;
    const uint64_t m_den = swap ? my : mx;
    const int e_diff = e_num - e_den;

    x87_raise(flags, X87_EXC_INEXACT);

    if (e_diff < -40 && !swap && !sx) {
        const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
        return x87_div_f(full_ctx, y, x, flags);
    }

    x87_u128_t t;
    if (e_diff < -126) {
        t = u128_make(0u, 0u);
    } else {
        const x87_u128_t q_num = u128_make(m_num >> 1, m_num << 63);
        const x87_u128_t q_den = u128_make(m_den >> 1, m_den << 63);
        const x87_u128_t inv_den = q126_recip_1_2(q_den);
        const x87_u128_t ratio = q126_mul(q_num, inv_den);
        t = u128_shr_jam(ratio, -e_diff);
    }

    const int k = (int)((t.hi + (UINT64_C(1) << 57)) >> 58);
    const x87_u128_t c = u128_make((uint64_t)k << 58, 0u);
    const bool diff_neg = u128_lt(t, c);
    const x87_u128_t diff = diff_neg ? u128_sub(c, t) : u128_sub(t, c);
    const x87_u128_t denom = u128_add(Q126_ONE, q126_mul(c, t));
    const x87_u128_t u = q126_mul(diff, q126_recip_1_2(denom));
    const x87_u128_t u2 = q126_mul(u, u);

    x87_u128_t acc = Q126_INV_ODD[10];
    for (int i = 9; i >= 0; --i) {
        acc = u128_sub(Q126_INV_ODD[i], q126_mul(u2, acc));
    }
    const x87_u128_t atan_u = q126_mul(u, acc);
    x87_u128_t res = diff_neg ? u128_sub(Q126_ATAN_TAB[k], atan_u)
                              : u128_add(Q126_ATAN_TAB[k], atan_u);
    if (swap) res = u128_sub(Q126_PI_HALF, res);
    if (sx) res = u128_sub(Q126_PI, res);
    return q126_to_ext80_f(ctx, sy, res, flags);
}

/* ── MSVC CRT x87 asin / acos ───────────────────────────────────────────── */

enum x87_unit_domain_e { UNIT_INSIDE, UNIT_PLUS_ONE, UNIT_MINUS_ONE, UNIT_NAN, UNIT_OUTSIDE };

static enum x87_unit_domain_e classify_unit_domain(x87_ctx_t rt, x87_float80_t a, unsigned *flags)
{
    const double rounded = x87_to_f64_f(rt, a, flags);
    uint64_t bits;
    memcpy(&bits, &rounded, sizeof(bits));
    const uint32_t exp = (uint32_t)((bits >> 52) & 0x7ffu);
    const uint64_t frac = bits & UINT64_C(0xfffffffffffff);
    if (exp < 0x3ffu) return UNIT_INSIDE;
    if (exp == 0x3ffu && frac == 0u) return (bits >> 63) ? UNIT_MINUS_ONE : UNIT_PLUS_ONE;
    if (exp == 0x7ffu && frac != 0u) return UNIT_NAN;
    return UNIT_OUTSIDE;
}

static x87_float80_t x87_unit_root(x87_ctx_t rt, x87_float80_t a, unsigned *flags)
{
    const x87_float80_t one = x87_from_bits(0x3fffu, X87_IBIT);
    return x87_sqrt_f(rt,
                      x87_mul_f(rt, x87_add_f(rt, one, a, 0u, flags),
                                x87_add_f(rt, one, a, 1u, flags), flags),
                      flags);
}

static x87_float80_t x87_crt_finish(x87_ctx_t caller, x87_ctx_t rt, x87_float80_t res, unsigned *flags)
{
    if (caller.prec != X87_PREC_53 || caller.round != X87_ROUND_NEAREST) {
        return x87_from_f64_f(x87_to_f64_f(rt, res, flags), flags);
    }
    return res;
}

x87_float80_t x87_asin_f(x87_ctx_t ctx, x87_float80_t a, unsigned *flags)
{
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    const x87_ctx_t rt = x87_ctx_make((x87_prec_t)ctx.prec, X87_ROUND_NEAREST);
    unsigned rt_flags = 0u;
    x87_float80_t res;
    switch (classify_unit_domain(rt, a, &rt_flags)) {
    case UNIT_INSIDE:
        res = x87_atan2_f(rt, a, x87_unit_root(rt, a, &rt_flags), &rt_flags);
        break;
    case UNIT_PLUS_ONE:
        res = x87_from_bits(0x3fffu, UINT64_C(0xc90fdaa22168c235));
        break;
    case UNIT_MINUS_ONE:
        res = x87_from_bits(0xbfffu, UINT64_C(0xc90fdaa22168c235));
        break;
    case UNIT_NAN:
        x87_raise(flags, rt_flags);
        return x87_quiet_nan_f(a, flags);
    default:
        x87_raise(flags, X87_EXC_INVALID | rt_flags);
        return x87_default_nan();
    }
    res = x87_crt_finish(ctx, rt, res, &rt_flags);
    x87_raise(flags, rt_flags);
    return res;
}

x87_float80_t x87_acos_f(x87_ctx_t ctx, x87_float80_t a, unsigned *flags)
{
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    const x87_ctx_t rt = x87_ctx_make((x87_prec_t)ctx.prec, X87_ROUND_NEAREST);
    unsigned rt_flags = 0u;
    x87_float80_t res;
    switch (classify_unit_domain(rt, a, &rt_flags)) {
    case UNIT_INSIDE:
        res = x87_atan2_f(rt, x87_unit_root(rt, a, &rt_flags), a, &rt_flags);
        break;
    case UNIT_PLUS_ONE:
        res = x87_from_bits(0u, 0u);
        break;
    case UNIT_MINUS_ONE:
        res = x87_from_bits(0x4000u, UINT64_C(0xc90fdaa22168c235));
        break;
    case UNIT_NAN:
        x87_raise(flags, rt_flags);
        return x87_quiet_nan_f(a, flags);
    default:
        x87_raise(flags, X87_EXC_INVALID | rt_flags);
        return x87_default_nan();
    }
    res = x87_crt_finish(ctx, rt, res, &rt_flags);
    x87_raise(flags, rt_flags);
    return res;
}

/* ── f2xm1 ──────────────────────────────────────────────────────────────── */

x87_float80_t x87_f2xm1_f(x87_ctx_t ctx, x87_float80_t a, unsigned *flags)
{
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(a)) return x87_quiet_nan_f(a, flags);
    if (x87_is_zero(a)) return a;
    const uint32_t sign = (uint32_t)(a.se >> 15);
    if (x87_is_inf(a)) {
        return sign ? x87_from_bits(0xbfffu, X87_IBIT) : a;
    }

    int exp_n;
    uint64_t sig;
    x87_norm_finite_f(a, &exp_n, &sig, flags);
    const int e_unb = exp_n - 0x3fff;

    if (e_unb == 0 && sig == X87_IBIT) {
        return sign ? x87_from_bits(0xbffeu, X87_IBIT)
                    : x87_from_bits(0x3fffu, X87_IBIT);
    }

    x87_raise(flags, X87_EXC_INEXACT);

    if (e_unb < -65) {
        const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
        return x87_mul_f(full_ctx, a, x87_ln2(full_ctx), flags);
    }

    const x87_u128_t ax = ext80_mag_to_q126(e_unb, sig);
    const x87_u128_t u = q126_mul(ax, Q126_LN2);
    const x87_u128_t u2 = q126_mul(u, u);
    x87_u128_t acc;
    if (sign == 0u) {
        acc = u128_add(Q126_INV_FACT[19], q126_mul_small(u, Q126_INV_FACT[20]));
        for (int n = 17; n >= 9; n -= 2) {
            const x87_u128_t pair = u128_add(Q126_INV_FACT[n], q126_mul_small(u, Q126_INV_FACT[n + 1]));
            acc = u128_add(pair, q126_mul_small(u2, acc));
        }
        for (int n = 7; n >= 1; n -= 2) {
            const x87_u128_t pair = u128_add(Q126_INV_FACT[n], q126_mul(u, Q126_INV_FACT[n + 1]));
            acc = u128_add(pair, q126_mul(u2, acc));
        }
    } else {
        acc = u128_sub(Q126_INV_FACT[19], q126_mul_small(u, Q126_INV_FACT[20]));
        for (int n = 17; n >= 9; n -= 2) {
            const x87_u128_t pair = u128_sub(Q126_INV_FACT[n], q126_mul_small(u, Q126_INV_FACT[n + 1]));
            acc = u128_add(pair, q126_mul_small(u2, acc));
        }
        for (int n = 7; n >= 1; n -= 2) {
            const x87_u128_t pair = u128_sub(Q126_INV_FACT[n], q126_mul(u, Q126_INV_FACT[n + 1]));
            acc = u128_add(pair, q126_mul(u2, acc));
        }
    }
    const x87_u128_t mag = q126_mul(u, acc);
    return q126_to_ext80_f(ctx, sign, mag, flags);
}

/* ── fyl2x: y * log2(x) ─────────────────────────────────────────────────── */

/* Multiply normalized 128-bit (z_hi:z_lo, bit 127 = 1) by normalized 64-bit
 * y_sig (bit 63 = 1), returning normalized (sig, rest) and exponent carry 0/1. */
static int mul_norm128_by_norm64(uint64_t z_hi, uint64_t z_lo, uint64_t y_sig,
                                 uint64_t *sig_out, uint64_t *rest_out)
{
    const x87_u128_t p_hi = u128_mul64(z_hi, y_sig);
    const x87_u128_t p_lo = u128_mul64(z_lo, y_sig);
    const uint64_t mid_lo = p_hi.lo + p_lo.hi;
    const uint64_t carry_mid = (uint64_t)(mid_lo < p_hi.lo);
    const uint64_t top = p_hi.hi + carry_mid;
    const uint64_t sticky = (uint64_t)(p_lo.lo != 0u);
    if ((top & X87_IBIT) != 0u) {
        *sig_out = top;
        *rest_out = mid_lo | sticky;
        return 1;
    }
    *sig_out = (top << 1) | (mid_lo >> 63);
    *rest_out = (mid_lo << 1) | sticky;
    return 0;
}

x87_float80_t x87_fyl2x_f(x87_ctx_t ctx, x87_float80_t x, x87_float80_t y, unsigned *flags)
{
    if (x87_is_unsupported(x) || x87_is_unsupported(y)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(x) || x87_is_nan(y)) {
        return x87_propagate_nan_f(x, y, flags);
    }

    const uint32_t sx = (uint32_t)(x.se >> 15);
    const uint32_t sy = (uint32_t)(y.se >> 15);
    const uint32_t neg_sy = sy ^ 1u;
    const bool x_zero = x87_is_zero(x);
    const bool y_zero = x87_is_zero(y);
    const bool x_inf = x87_is_inf(x);
    const bool y_inf = x87_is_inf(y);

    if (x_inf) {
        if (sx) {
            x87_raise(flags, X87_EXC_INVALID);
            return x87_default_nan();
        }
        if (y_zero) {
            x87_raise(flags, X87_EXC_INVALID);
            return x87_default_nan();
        }
        if (!y_inf && x87_is_denormal(y)) x87_raise(flags, X87_EXC_DENORMAL);
        return x87_from_bits((uint16_t)((sy << 15) | 0x7fffu), X87_IBIT);
    }
    if (y_inf) {
        if (sx && !x_zero) {
            x87_raise(flags, X87_EXC_INVALID);
            return x87_default_nan();
        }
        if (x87_is_denormal(x)) x87_raise(flags, X87_EXC_DENORMAL);
        if ((x.se & 0x7fffu) == 0x3fffu && x.sig == X87_IBIT) {
            x87_raise(flags, X87_EXC_INVALID);
            return x87_default_nan();
        }
        const uint32_t inf_sign = ((x.se & 0x7fffu) < 0x3fffu) ? neg_sy : sy;
        return x87_from_bits((uint16_t)((inf_sign << 15) | 0x7fffu), X87_IBIT);
    }
    if (x_zero) {
        if (y_zero) {
            x87_raise(flags, X87_EXC_INVALID);
            return x87_default_nan();
        }
        x87_raise(flags, X87_EXC_DIVBYZERO);
        return x87_from_bits((uint16_t)((neg_sy << 15) | 0x7fffu), X87_IBIT);
    }
    if (sx) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }

    int ex, ey;
    uint64_t mx, my;
    x87_norm_finite_f(x, &ex, &mx, flags);

    if (y_zero) {
        const uint32_t z_sign = (ex < 0x3fff) ? neg_sy : sy;
        return x87_from_bits((uint16_t)(z_sign << 15), 0u);
    }

    x87_norm_finite_f(y, &ey, &my, flags);

    if (ex == 0x3fff && mx == X87_IBIT) {
        return x87_from_bits((uint16_t)(sy << 15), 0u);
    }

    x87_raise(flags, X87_EXC_INEXACT);

    const int n_exp = ex - 0x3fff;
    uint32_t log_sign = 0u;
    int log_exp_biased = 0;
    uint64_t log_hi = 0u, log_lo = 0u;

    /* Near x == 1 (15/16 < x < 17/16): avoid catastrophic cancellation by
     * computing (x - 1) / (x + 1) with normalized exponent tracking. */
    const bool near_one_hi = (n_exp == 0 && (mx - X87_IBIT) < (UINT64_C(1) << 59));
    const bool near_one_lo = (n_exp == -1 && mx > UINT64_C(0xf000000000000000));
    if (near_one_hi || near_one_lo) {
        uint64_t d_raw;
        int d_exp_unb;
        x87_u128_t sum_q126;
        int sum_exp_adj;
        if (near_one_hi) {
            log_sign = 0u;
            d_raw = mx - X87_IBIT; /* represents d_raw * 2^-63 */
            const int lz = x87_clz64(d_raw);
            d_raw <<= lz;
            d_exp_unb = -lz;
            /* x + 1 in [2, 2.0625); divide by 2 so it lies in [1, 1.03125) in Q2.126. */
            const uint64_t x_plus_1_half = (UINT64_C(1) << 62) | ((mx - X87_IBIT) >> 2);
            sum_q126 = u128_make(x_plus_1_half, (mx - X87_IBIT) << 62);
            sum_exp_adj = -1;
        } else {
            log_sign = 1u;
            /* 1 - x = (2^64 - mx) * 2^-64 */
            d_raw = (uint64_t)(0u - mx);
            const int lz = x87_clz64(d_raw);
            d_raw <<= lz;
            d_exp_unb = -1 - lz;
            /* x + 1 in (1.9375, 2.0) in Q2.126: 1 + mx * 2^-64 = (2^62 + mx>>2) : (mx<<62). */
            sum_q126 = u128_make((UINT64_C(1) << 62) + (mx >> 2), mx << 62);
            sum_exp_adj = 0;
        }
        /* u = |x - 1| / (x + 1) = (d_raw * 2^d_exp_unb) / (sum_q126 * 2^(-sum_exp_adj))
         *   = (d_q126 * recip(sum_q126)) * 2^(d_exp_unb + sum_exp_adj). */
        const x87_u128_t d_q126 = u128_make(d_raw >> 1, d_raw << 63); /* in [1, 2) */
        const x87_u128_t u_scaled = q126_mul(d_q126, q126_recip_1_2(sum_q126)); /* in [0.5, 2) */
        const int u_shift = -(d_exp_unb + sum_exp_adj); /* >= 4 */

        /* Series: 1 + u^2/3 + u^4/5 + ... where u = u_scaled * 2^(-u_shift). */
        x87_u128_t series = Q126_ONE;
        if (u_shift < 64) {
            const x87_u128_t u_sq_raw = q126_mul(u_scaled, u_scaled);
            const x87_u128_t u2 = u128_shr_jam(u_sq_raw, 2 * u_shift);
            if (u2.hi != 0u || u2.lo != 0u) {
                x87_u128_t acc = Q126_INV_ODD[10];
                for (int i = 9; i >= 0; --i) {
                    acc = u128_add(Q126_INV_ODD[i], q126_mul(u2, acc));
                }
                series = acc;
            }
        }
        /* log2(x) = 2 * log2(e) * u_scaled * series * 2^(-u_shift). */
        const x87_u128_t p1 = q126_mul(u_scaled, series);
        const x87_u128_t p2 = q126_mul(p1, Q126_LOG2E);
        int p2_exp;
        q126_normalize(p2, &p2_exp, &log_hi, &log_lo);
        log_exp_biased = p2_exp + 1 - u_shift; /* +1 for factor of 2 */
    } else {
        /* General path: x = 2^n_exp * m, m in [1, 2). */
        const x87_u128_t m = u128_make(mx >> 1, mx << 63); /* [1, 2) in Q2.126 */
        /* k = round((m - 1) * 16) in [0..16], c = 1 + k/16. */
        const uint64_t m_frac = m.hi - Q126_ONE.hi;
        const int k = (int)((m_frac + (UINT64_C(1) << 57)) >> 58);
        const x87_u128_t c = u128_make(Q126_ONE.hi + ((uint64_t)k << 58), 0u);
        const bool m_lt_c = u128_lt(m, c);
        const x87_u128_t diff = m_lt_c ? u128_sub(c, m) : u128_sub(m, c);
        /* m + c in [2, 4), shift right by 1 into [1, 2) for q126_recip_1_2:
         * u = (m - c) / (m + c) = (diff / 2) / ((m + c) / 2). */
        const x87_u128_t sum_mc = u128_add(m, c);
        const x87_u128_t half_sum = u128_make(sum_mc.hi >> 1, (sum_mc.lo >> 1) | (sum_mc.hi << 63));
        const x87_u128_t half_diff = u128_make(diff.hi >> 1, (diff.lo >> 1) | (diff.hi << 63));
        const x87_u128_t u = q126_mul(half_diff, q126_recip_1_2(half_sum)); /* <= 1/64 */
        const x87_u128_t u2 = q126_mul(u, u);

        x87_u128_t acc = Q126_INV_ODD[10];
        for (int i = 9; i >= 0; --i) {
            acc = u128_add(Q126_INV_ODD[i], q126_mul(u2, acc));
        }
        /* delta_log2 = 2 * LOG2E * u * acc. */
        const x87_u128_t delta_half = q126_mul(q126_mul(u, acc), Q126_LOG2E);
        const x87_u128_t delta = u128_shl(delta_half, 1);

        /* log2(m) in [0, 1] in Q2.126. */
        const x87_u128_t log2_m = m_lt_c ? u128_sub(Q126_LOG2_TAB[k], delta)
                                         : u128_add(Q126_LOG2_TAB[k], delta);

        /* Combine signed integer n_exp + log2_m (log2_m >= 0, < 1). */
        uint64_t int_part;
        x87_u128_t frac_q126;
        if (n_exp >= 0) {
            log_sign = 0u;
            int_part = (uint64_t)n_exp + (log2_m.hi >> 62);
            frac_q126 = u128_make(log2_m.hi & (Q126_ONE.hi - 1u), log2_m.lo);
        } else {
            log_sign = 1u;
            /* |n_exp + log2_m| = (-n_exp) - log2_m. */
            const uint64_t abs_n = (uint64_t)(-n_exp);
            if (log2_m.hi == 0u && log2_m.lo == 0u) {
                int_part = abs_n;
                frac_q126 = u128_make(0u, 0u);
            } else if (u128_le(Q126_ONE, log2_m)) {
                int_part = abs_n - 1u;
                frac_q126 = u128_make(0u, 0u);
            } else {
                int_part = abs_n - 1u;
                frac_q126 = u128_sub(Q126_ONE, log2_m);
            }
        }

        if (int_part == 0u) {
            q126_normalize(frac_q126, &log_exp_biased, &log_hi, &log_lo);
        } else {
            /* int_part >= 1, frac_q126 in [0, 1) with fractional bits at bit 125..0. */
            const int lz = x87_clz64(int_part);
            const int int_bits = 64 - lz; /* >= 1 */
            /* Value = int_part + frac_q126 / 2^126.
             * Place MSB of int_part at bit 63 of log_hi: shift int_part left by lz,
             * and shift frac_q126 (whose bit 125 is 2^-1) into the remaining bits! */
            log_exp_biased = 0x3fff + (int_bits - 1);
            /* frac_q126 bits 125..0 correspond to weight 2^-1..2^-126.
             * In log_hi, bit (64 - int_bits - 1) has weight 2^-1 -> shift frac left by 2 so
             * bit 127 is 2^-1, then shift right by int_bits. */
            const x87_u128_t f_aligned = u128_shl(frac_q126, 2);
            const x87_u128_t f_shifted = u128_shr_jam(f_aligned, int_bits);
            log_hi = (int_part << lz) | f_shifted.hi;
            log_lo = f_shifted.lo;
        }
    }

    uint64_t prod_sig, prod_rest;
    const int carry = mul_norm128_by_norm64(log_hi, log_lo, my, &prod_sig, &prod_rest);
    const int final_exp = log_exp_biased + ey - 0x3fff + carry;
    const uint32_t final_sign = log_sign ^ sy;
    const x87_ctx_t full_ctx = x87_ctx_make(X87_PREC_64, (x87_round_t)ctx.round);
    return x87_round_pack_f(full_ctx, final_sign, final_exp, prod_sig, prod_rest, flags);
}

/* ── exp ────────────────────────────────────────────────────────────────── */

x87_float80_t x87_exp_f(x87_ctx_t ctx, x87_float80_t a, unsigned *flags)
{
    if (x87_is_unsupported(a)) {
        x87_raise(flags, X87_EXC_INVALID);
        return x87_default_nan();
    }
    if (x87_is_nan(a)) return x87_quiet_nan_f(a, flags);
    if (x87_is_inf(a)) {
        return (a.se & 0x8000u) ? x87_from_bits(0u, 0u) : a;
    }
    const x87_float80_t t = x87_mul_f(ctx, a, x87_log2e(ctx), flags);
    const x87_float80_t k = x87_round_int_f(ctx, t, flags);
    const x87_float80_t frac = x87_add_f(ctx, t, k, 1u, flags);
    const x87_float80_t one = x87_from_bits(0x3fffu, X87_IBIT);
    const x87_float80_t y = x87_add_f(ctx, x87_f2xm1_f(ctx, frac, flags), one, 0u, flags);
    return x87_scale_f(ctx, y, k, flags);
}

/* ── Public stateless wrappers ──────────────────────────────────────────── */

x87_float80_t x87_sin_ex(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range)
{
    return x87_sin_f(ctx, a, out_of_range, NULL);
}

x87_float80_t x87_cos_ex(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range)
{
    return x87_cos_f(ctx, a, out_of_range, NULL);
}

x87_float80_t x87_tan_ex(x87_ctx_t ctx, x87_float80_t a, bool *out_of_range)
{
    return x87_tan_f(ctx, a, out_of_range, NULL);
}

x87_float80_t x87_sin(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_sin_f(ctx, a, NULL, NULL);
}

x87_float80_t x87_cos(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_cos_f(ctx, a, NULL, NULL);
}

x87_float80_t x87_tan(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_tan_f(ctx, a, NULL, NULL);
}

x87_float80_t x87_atan2(x87_ctx_t ctx, x87_float80_t y, x87_float80_t x)
{
    return x87_atan2_f(ctx, y, x, NULL);
}

x87_float80_t x87_asin(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_asin_f(ctx, a, NULL);
}

x87_float80_t x87_acos(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_acos_f(ctx, a, NULL);
}

x87_float80_t x87_f2xm1(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_f2xm1_f(ctx, a, NULL);
}

x87_float80_t x87_fyl2x(x87_ctx_t ctx, x87_float80_t x, x87_float80_t y)
{
    return x87_fyl2x_f(ctx, x, y, NULL);
}

x87_float80_t x87_exp(x87_ctx_t ctx, x87_float80_t a)
{
    return x87_exp_f(ctx, a, NULL);
}
