/* test_transcendentals.c -- Verification of Intel x87 transcendentals
 * (fsin, fcos, fptan, fpatan, f2xm1, fyl2x, exp, MSVC CRT asin/acos, constants).
 */
#include <libx87/x87.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool eq80(x87_float80_t a, x87_float80_t b)
{
    return a.se == b.se && a.sig == b.sig;
}

static bool same_f64(double a, double b)
{
    if (isnan(a) && isnan(b)) return true;
    uint64_t ba, bb;
    memcpy(&ba, &a, sizeof(ba));
    memcpy(&bb, &b, sizeof(bb));
    return ba == bb;
}

static uint64_t rng_state = UINT64_C(0x5a17cafe12345678);
static double rng_unit(void)
{
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return ((double)((x * UINT64_C(2685821657736338717)) >> 11) * (1.0 / 9007199254740992.0)) * 2.0 - 1.0;
}

static int check_msvc_crt_asin_acos(void)
{
    /* Exact reference bit patterns from msvcrt.dll _CIasin/_CIacos (also in libx87 main). */
    struct unit_case {
        double x;
        uint16_t asin_se[2];
        uint64_t asin_sig[2];
        uint16_t acos_se[2];
        uint64_t acos_sig[2];
    };
    static const struct unit_case cases[] = {
        { 0.5,   {0x3ffeu, 0x3ffeu}, {UINT64_C(0x860a91c16b9b3000), UINT64_C(0x860a91c16b9b2df2)},
                 {0x3fffu, 0x3fffu}, {UINT64_C(0x860a91c16b9b3000), UINT64_C(0x860a91c16b9b2b3c)} },
        { -0.25, {0xbffdu, 0xbffdu}, {UINT64_C(0x815f4e705c3e6800), UINT64_C(0x815f4e705c3e67b9)},
                 {0x3fffu, 0x3fffu}, {UINT64_C(0xe967ae3e38786000), UINT64_C(0xe967ae3e38785c23)} },
        { 0.75,  {0x3ffeu, 0x3ffeu}, {UINT64_C(0xd91a98ae3406e000), UINT64_C(0xd91a98ae3406de8e)},
                 {0x3ffeu, 0x3ffeu}, {UINT64_C(0xb9051c960ecaa800), UINT64_C(0xb9051c960ecaa5db)} },
        { 1.0,   {0x3fffu, 0x3fffu}, {UINT64_C(0xc90fdaa22168c000), UINT64_C(0xc90fdaa22168c235)},
                 {0x0000u, 0x0000u}, {0u, 0u} },
        { -1.0,  {0xbfffu, 0xbfffu}, {UINT64_C(0xc90fdaa22168c000), UINT64_C(0xc90fdaa22168c235)},
                 {0x4000u, 0x4000u}, {UINT64_C(0xc90fdaa22168c000), UINT64_C(0xc90fdaa22168c235)} },
    };

    const x87_ctx_t ctxs[2] = {
        x87_ctx_make(X87_PREC_64, X87_ROUND_NEAREST),
        x87_ctx_make(X87_PREC_53, X87_ROUND_NEAREST)
    };
    int failures = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const x87_float80_t x = x87_from_f64(cases[i].x);
        for (int p = 0; p < 2; ++p) {
            const x87_float80_t as = x87_asin(ctxs[p], x);
            const x87_float80_t ac = x87_acos(ctxs[p], x);
            /* Binary64-rounded results (p==0) must be bit-identical; 53-bit ext80 (p==1)
             * within 1 ULP of Bochs/hardware fpatan. */
            if (p == 0) {
                failures += !eq80(as, x87_from_bits(cases[i].asin_se[0], cases[i].asin_sig[0]));
                failures += !eq80(ac, x87_from_bits(cases[i].acos_se[0], cases[i].acos_sig[0]));
            } else {
                const uint64_t ds = (as.sig > cases[i].asin_sig[1])
                                  ? (as.sig - cases[i].asin_sig[1])
                                  : (cases[i].asin_sig[1] - as.sig);
                const uint64_t dc = (ac.sig > cases[i].acos_sig[1])
                                  ? (ac.sig - cases[i].acos_sig[1])
                                  : (cases[i].acos_sig[1] - ac.sig);
                failures += (as.se != cases[i].asin_se[1] || ds > 1u);
                failures += (ac.se != cases[i].acos_se[1] || dc > 1u);
            }
        }
    }
    const x87_float80_t dnan = x87_from_bits(0xffffu, UINT64_C(0xc000000000000000));
    failures += !eq80(x87_asin(ctxs[0], x87_from_i32(2)), dnan);
    failures += !eq80(x87_acos(ctxs[0], x87_from_i32(-2)), dnan);
    return failures;
}

static int check_constants(void)
{
    int failures = 0;
    const x87_ctx_t rn = x87_ctx_make(X87_PREC_64, X87_ROUND_NEAREST);
    const x87_ctx_t rd = x87_ctx_make(X87_PREC_64, X87_ROUND_DOWN);
    const x87_ctx_t ru = x87_ctx_make(X87_PREC_64, X87_ROUND_UP);
    const x87_ctx_t rz = x87_ctx_make(X87_PREC_64, X87_ROUND_TO_ZERO);

    failures += !eq80(x87_ln2(rn), x87_from_bits(0x3ffeu, UINT64_C(0xb17217f7d1cf79ac)));
    failures += !eq80(x87_ln2(rd), x87_from_bits(0x3ffeu, UINT64_C(0xb17217f7d1cf79ab)));
    failures += !eq80(x87_log2e(rn), x87_from_bits(0x3fffu, UINT64_C(0xb8aa3b295c17f0bc)));
    failures += !eq80(x87_log2e(rz), x87_from_bits(0x3fffu, UINT64_C(0xb8aa3b295c17f0bb)));
    failures += !eq80(x87_pi(rn), x87_from_bits(0x4000u, UINT64_C(0xc90fdaa22168c235)));
    failures += !eq80(x87_pi(rd), x87_from_bits(0x4000u, UINT64_C(0xc90fdaa22168c234)));
    failures += !eq80(x87_l2t(rn), x87_from_bits(0x4000u, UINT64_C(0xd49a784bcd1b8afe)));
    failures += !eq80(x87_l2t(ru), x87_from_bits(0x4000u, UINT64_C(0xd49a784bcd1b8aff)));
    failures += !eq80(x87_lg2(rn), x87_from_bits(0x3ffdu, UINT64_C(0x9a209a84fbcff799)));
    failures += !eq80(x87_lg2(rd), x87_from_bits(0x3ffdu, UINT64_C(0x9a209a84fbcff798)));
    return failures;
}

static int check_specials_and_accuracy(void)
{
    int failures = 0;
    const x87_ctx_t ctx = x87_ctx_default();
    const x87_float80_t zero = x87_from_i32(0);
    const x87_float80_t one = x87_from_i32(1);
    const x87_float80_t two = x87_from_i32(2);

    bool oor = true;
    failures += (!eq80(x87_sin_ex(ctx, zero, &oor), zero) || oor);
    oor = true;
    failures += (!eq80(x87_cos_ex(ctx, zero, &oor), one) || oor);
    oor = true;
    failures += (!eq80(x87_tan_ex(ctx, zero, &oor), zero) || oor);

    const double big = ldexp(1.25, 63);
    oor = false;
    failures += (!same_f64(x87_to_f64(ctx, x87_sin_ex(ctx, x87_load(big), &oor)), big) || !oor);
    oor = false;
    failures += (!same_f64(x87_to_f64(ctx, x87_cos_ex(ctx, x87_load(-big), &oor)), -big) || !oor);
    oor = false;
    failures += (!same_f64(x87_to_f64(ctx, x87_tan_ex(ctx, x87_load(big), &oor)), big) || !oor);

    failures += !same_f64(x87_to_f64(ctx, x87_sin(ctx, x87_load(-0.0))), -0.0);
    failures += !same_f64(x87_to_f64(ctx, x87_tan(ctx, x87_load(-0.0))), -0.0);
    failures += !eq80(x87_f2xm1(ctx, zero), zero);
    failures += !eq80(x87_fyl2x(ctx, two, two), two);
    failures += !eq80(x87_fyl2x(ctx, one, two), zero);
    failures += !eq80(x87_fyl2x(ctx, one, x87_neg(two)), x87_neg(zero));
    failures += !eq80(x87_exp(ctx, zero), one);
    failures += (x87_to_f64(ctx, x87_atan2(ctx, one, zero)) != 1.5707963267948966);
    failures += !eq80(x87_atan2(ctx, zero, one), zero);

    /* fyl2x near x == 1 (1 + 2^-40, 1 - 2^-40) */
    {
        const double xp = 1.0 + ldexp(1.0, -40);
        const double xm = 1.0 - ldexp(1.0, -40);
        const double lp = x87_to_f64(ctx, x87_fyl2x(ctx, x87_load(xp), x87_load(3.5)));
        const double lm = x87_to_f64(ctx, x87_fyl2x(ctx, x87_load(xm), x87_load(-2.25)));
        const double lp_ref = 3.5 * log2(xp);
        const double lm_ref = -2.25 * log2(xm);
        if (fabs(lp - lp_ref) > 1e-15 * fabs(lp_ref) ||
            fabs(lm - lm_ref) > 1e-15 * fabs(lm_ref)) {
            fprintf(stderr, "FAIL fyl2x near 1: lp=%.17g ref=%.17g lm=%.17g ref=%.17g\n",
                    lp, lp_ref, lm, lm_ref);
            return 1;
        }
    }

    for (int t = 0; t < 2000; ++t) {
        const double x = rng_unit() * 100.0;
        const x87_float80_t ex = x87_load(x);
        const double s = x87_to_f64(ctx, x87_sin(ctx, ex));
        const double c = x87_to_f64(ctx, x87_cos(ctx, ex));
        const double tn = x87_to_f64(ctx, x87_tan(ctx, ex));
        const double s_ref = sin(x);
        const double c_ref = cos(x);
        const double t_ref = tan(x);
        if (fabs(s - s_ref) > 1e-14 || fabs(c - c_ref) > 1e-14 ||
            fabs((s * s + c * c) - 1.0) > 1e-14) {
            fprintf(stderr, "FAIL sincos x=%.17g\n", x);
            return 1;
        }
        if (fabs(c_ref) > 1e-4 && fabs(tn - t_ref) > 1e-13 * (1.0 + fabs(t_ref))) {
            fprintf(stderr, "FAIL tan x=%.17g got=%.17g ref=%.17g\n", x, tn, t_ref);
            return 1;
        }

        const double y = rng_unit() * 10.0;
        const double a2 = x87_to_f64(ctx, x87_atan2(ctx, x87_load(y), ex));
        if (fabs(a2 - atan2(y, x)) > 1e-14) {
            fprintf(stderr, "FAIL atan2 y=%.17g x=%.17g\n", y, x);
            return 1;
        }

        const double u = rng_unit() * 0.999999;
        const double as = x87_to_f64(ctx, x87_asin(ctx, x87_load(u)));
        const double ac = x87_to_f64(ctx, x87_acos(ctx, x87_load(u)));
        if (fabs(as - asin(u)) > 1e-14 || fabs(ac - acos(u)) > 1e-14) {
            fprintf(stderr, "FAIL asin/acos u=%.17g\n", u);
            return 1;
        }

        const double earg = rng_unit() * 50.0;
        const double ev = x87_to_f64(ctx, x87_exp(ctx, x87_load(earg)));
        const double ev_ref = exp(earg);
        if (fabs(ev - ev_ref) > 1e-13 * fabs(ev_ref)) {
            fprintf(stderr, "FAIL exp x=%.17g\n", earg);
            return 1;
        }

        const double lx = exp(rng_unit() * 20.0);
        const double ly = rng_unit() * 5.0;
        const double lv = x87_to_f64(ctx, x87_fyl2x(ctx, x87_load(lx), x87_load(ly)));
        const double lv_ref = ly * log2(lx);
        if (fabs(lv - lv_ref) > 1e-13 * (1.0 + fabs(lv_ref))) {
            fprintf(stderr, "FAIL fyl2x x=%.17g y=%.17g got=%.17g ref=%.17g\n",
                    lx, ly, lv, lv_ref);
            return 1;
        }
    }
    return failures;
}

int main(void)
{
    int failures = 0;
    failures += check_msvc_crt_asin_acos();
    failures += check_constants();
    failures += check_specials_and_accuracy();
    if (failures != 0) {
        fprintf(stderr, "test_transcendentals: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_transcendentals: OK\n");
    return 0;
}
