/* test_ext80.c -- Core 80-bit extended-precision arithmetic, precision/rounding
 * modes, conversions, 10-byte serialization, and special encodings.
 */
#include <libx87/x87.h>

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool eq80(x87_float80_t a, x87_float80_t b)
{
    return a.se == b.se && a.sig == b.sig;
}

static int check_layout_and_bytes(void)
{
    int failures = 0;
    if (offsetof(x87_float80_t, sig) != 0u || offsetof(x87_float80_t, se) != 8u) {
        fprintf(stderr, "FAIL: unexpected x87_float80_t layout\n");
        return 1;
    }

    const x87_ctx_t ctx = x87_ctx_default();
    const x87_float80_t one = x87_load(1);
    const x87_float80_t inc = x87_from_bits(0x3fc0u, UINT64_C(0x8000000000000000));
    const x87_float80_t live_sum = x87_add(ctx, one, inc);
    failures += live_sum.sig != UINT64_C(0x8000000000000001);
    failures += x87_to_f64(ctx, live_sum) != 1.0;
    failures += !eq80(x87_sub(ctx, live_sum, one), inc);

    uint8_t bytes[10];
    x87_to_bytes(live_sum, bytes);
    failures += (bytes[0] != 1u || bytes[7] != 0x80u || bytes[8] != 0xffu || bytes[9] != 0x3fu);
    failures += !eq80(x87_from_bytes(bytes), live_sum);
    return failures;
}

static int check_precision_and_rounding(void)
{
    int failures = 0;
    const x87_prec_t precs[3] = { X87_PREC_24, X87_PREC_53, X87_PREC_64 };
    const x87_round_t rounds[4] = {
        X87_ROUND_NEAREST, X87_ROUND_DOWN, X87_ROUND_UP, X87_ROUND_TO_ZERO
    };
    const x87_float80_t one = x87_from_i32(1);
    const x87_float80_t two = x87_from_i32(2);
    const x87_float80_t three = x87_from_i32(3);
    const x87_float80_t four = x87_from_i32(4);

    for (int pi = 0; pi < 3; ++pi) {
        const unsigned bits = (unsigned)precs[pi];
        const x87_ctx_t ctx_rn = x87_ctx_make(precs[pi], X87_ROUND_NEAREST);
        const x87_ctx_t ctx_rd = x87_ctx_make(precs[pi], X87_ROUND_DOWN);
        const x87_ctx_t ctx_ru = x87_ctx_make(precs[pi], X87_ROUND_UP);
        const x87_ctx_t ctx_rz = x87_ctx_make(precs[pi], X87_ROUND_TO_ZERO);

        x87_float80_t inc = one;
        inc.se = (uint16_t)(inc.se - (uint16_t)(bits + 1u));
        x87_float80_t next = one;
        next.sig += UINT64_C(1) << (64u - bits);

        failures += !eq80(x87_add(ctx_rn, one, inc), one);
        failures += !eq80(x87_add(ctx_ru, one, inc), next);
        failures += !eq80(x87_add(ctx_rd, one, inc), one);
        failures += !eq80(x87_add(ctx_rz, one, inc), one);

        const x87_float80_t third = x87_div(ctx_rn, one, three);
        const uint64_t expected_sig = (bits == 24u) ? UINT64_C(0xaaaaab0000000000)
                                    : (bits == 53u) ? UINT64_C(0xaaaaaaaaaaaaa800)
                                    : UINT64_C(0xaaaaaaaaaaaaaaab);
        failures += (third.se != 0x3ffdu || third.sig != expected_sig);

        for (int ri = 0; ri < 4; ++ri) {
            const x87_ctx_t c = x87_ctx_make(precs[pi], rounds[ri]);
            failures += !eq80(x87_add(c, one, one), two);
            failures += !eq80(x87_sub(c, two, one), one);
            failures += !eq80(x87_mul(c, two, two), four);
            failures += !eq80(x87_div(c, four, two), two);
            failures += !eq80(x87_sqrt(c, four), two);
            const double d_s2 = x87_to_f64(c, x87_sqrt(c, two));
            failures += !(d_s2 > 1.41421 && d_s2 < 1.41422);
        }

        const x87_float80_t t_rd = x87_div(ctx_rd, one, three);
        const x87_float80_t t_ru = x87_div(ctx_ru, one, three);
        failures += (x87_compare(t_rd, t_ru) != X87_LESS);
    }
    return failures;
}

static int check_conversions_and_generic(void)
{
    int failures = 0;
    const x87_ctx_t ctx = x87_ctx_default();

    /* Random round-trip for all non-NaN f32 and f64 values */
    uint64_t s = UINT64_C(0x23865a73a429bc17);
    for (unsigned i = 0; i < 8192u; ++i) {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;

        const uint32_t f32_bits = (uint32_t)s;
        if ((f32_bits & 0x7f800000u) != 0x7f800000u) {
            float fv, out_fv;
            memcpy(&fv, &f32_bits, sizeof(fv));
            x87_store(ctx, &out_fv, x87_load(fv));
            uint32_t out_bits;
            memcpy(&out_bits, &out_fv, sizeof(out_bits));
            failures += (out_bits != f32_bits);
        }

        if ((s & UINT64_C(0x7ff0000000000000)) != UINT64_C(0x7ff0000000000000)) {
            double dv, out_dv;
            memcpy(&dv, &s, sizeof(dv));
            x87_store(ctx, &out_dv, x87_load(dv));
            uint64_t out_bits;
            memcpy(&out_bits, &out_dv, sizeof(out_bits));
            failures += (out_bits != s);
        }
    }

    /* Integer conversions (i32, i64, u32, u64) */
    failures += !eq80(x87_load((int32_t)0), x87_from_bits(0u, 0u));
    failures += !eq80(x87_load((int32_t)INT32_MIN), x87_from_bits(0xc01eu, UINT64_C(0x8000000000000000)));
    failures += !eq80(x87_load((int64_t)INT64_MIN), x87_from_bits(0xc03eu, UINT64_C(0x8000000000000000)));
    failures += !eq80(x87_load((uint64_t)UINT64_MAX), x87_from_bits(0x403eu, UINT64_MAX));
    failures += !eq80(x87_load((uint32_t)UINT32_MAX), x87_from_bits(0x401eu, UINT64_C(0xffffffff00000000)));

    /* x87_load3 */
    const float v3[3] = { 1.0f, -2.5f, 3.25f };
    const x87_vec3_t r3 = x87_load3(v3);
    failures += (x87_to_f32(ctx, r3.k[0]) != 1.0f);
    failures += (x87_to_f32(ctx, r3.k[1]) != -2.5f);
    failures += (x87_to_f32(ctx, r3.k[2]) != 3.25f);

    /* round_int & scale */
    failures += !eq80(x87_round_int(ctx, x87_load(1.5)), x87_load(2));
    failures += !eq80(x87_round_int(ctx, x87_load(-1.5)), x87_load(-2));
    failures += !eq80(x87_scale(ctx, x87_load(1), x87_load(3)), x87_load(8));
    failures += !eq80(x87_scale(ctx, x87_load(8), x87_load(-3)), x87_load(1));

    /* x87_ctx_from_cw */
    const x87_ctx_t cw24 = x87_ctx_from_cw(0x007fu);
    const x87_ctx_t cw53 = x87_ctx_from_cw(0x067fu);
    const x87_ctx_t cw64 = x87_ctx_from_cw(0x037fu);
    failures += (cw24.prec != X87_PREC_24 || cw24.round != X87_ROUND_NEAREST);
    failures += (cw53.prec != X87_PREC_53 || cw53.round != X87_ROUND_DOWN);
    failures += (cw64.prec != X87_PREC_64 || cw64.round != X87_ROUND_NEAREST || !cw64.fast_64rn);

    return failures;
}

static int check_specials_and_unsupported(void)
{
    int failures = 0;
    const x87_ctx_t ctx = x87_ctx_default();
    const x87_float80_t zero = x87_from_i32(0);
    const x87_float80_t one = x87_from_i32(1);
    const x87_float80_t inf = x87_div(ctx, one, zero);
    failures += (inf.se != 0x7fffu || inf.sig != UINT64_C(0x8000000000000000));

    const x87_float80_t nan = x87_div(ctx, zero, zero);
    failures += (x87_compare(nan, one) != X87_UNORDERED);
    failures += (x87_compare(one, x87_from_i32(2)) != X87_LESS);
    failures += (x87_compare(x87_from_i32(2), one) != X87_GREATER);
    failures += (x87_compare(one, one) != X87_EQUAL);
    failures += (x87_compare(zero, x87_neg(zero)) != X87_EQUAL);

    /* Unsupported unnormal encoding: exp != 0, bit 63 == 0 -> default NaN */
    const x87_float80_t unnormal = x87_from_bits(0x3fffu, UINT64_C(0x4000000000000000));
    const x87_float80_t dnan = x87_from_bits(0xffffu, UINT64_C(0xc000000000000000));
    failures += !eq80(x87_add(ctx, unnormal, one), dnan);
    failures += !eq80(x87_mul(ctx, unnormal, one), dnan);
    failures += !eq80(x87_div(ctx, unnormal, one), dnan);
    failures += !eq80(x87_sqrt(ctx, unnormal), dnan);
    failures += (x87_compare(unnormal, one) != X87_UNORDERED);
    failures += !isnan(x87_to_f64(ctx, unnormal));
    failures += !isnan(x87_to_f32(ctx, unnormal));

    return failures;
}

int main(void)
{
    int failures = 0;
    failures += check_layout_and_bytes();
    failures += check_precision_and_rounding();
    failures += check_conversions_and_generic();
    failures += check_specials_and_unsupported();
    if (failures != 0) {
        fprintf(stderr, "test_ext80: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_ext80: OK\n");
    return 0;
}
