/* test_state.c -- Stateful x87_state_t exception flags, isolation, quiet vs.
 * signaling compare, x87_add_float/x87_multiply_float, and rpcndr macro safety.
 */
#define small char
#include <libx87/x87.h>
#undef small

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool eq80(x87_float80_t a, x87_float80_t b)
{
    return a.se == b.se && a.sig == b.sig;
}

int main(void)
{
    int failures = 0;
    x87_state_t st, other;
    x87_state_init(&st, X87_PREC_64, X87_ROUND_NEAREST);
    x87_state_init(&other, X87_PREC_24, X87_ROUND_UP);

    const x87_float80_t zero = x87_state_load_i32(&st, 0);
    const x87_float80_t one = x87_state_load_i32(&st, 1);
    const x87_float80_t three = x87_state_load_i32(&st, 3);

    /* Division by zero sets DIVBYZERO on st only, not on other */
    const x87_float80_t inf = x87_state_div(&st, one, zero);
    failures += (inf.se != 0x7fffu || inf.sig != UINT64_C(0x8000000000000000));
    failures += ((x87_state_get_exceptions(&st) & X87_EXC_DIVBYZERO) == 0u);
    failures += ((x87_state_get_exceptions(&other) & X87_EXC_DIVBYZERO) != 0u);
    x87_state_clear_exceptions(&st);
    failures += (x87_state_get_exceptions(&st) != 0u);

    /* Fast path inexact accumulation */
    (void)x87_state_div(&st, one, three);
    failures += (x87_state_get_exceptions(&st) != (unsigned)X87_EXC_INEXACT);
    x87_state_clear_exceptions(&st);

    /* 0 / 0 sets INVALID */
    const x87_float80_t nan = x87_state_div(&st, zero, zero);
    failures += ((x87_state_get_exceptions(&st) & X87_EXC_INVALID) == 0u);
    x87_state_clear_exceptions(&st);

    /* Quiet vs signaling compare on QNaN */
    failures += (x87_state_compare(&st, nan, one, true) != X87_UNORDERED);
    failures += (x87_state_get_exceptions(&st) != 0u);
    failures += (x87_state_compare(&st, nan, one, false) != X87_UNORDERED);
    failures += ((x87_state_get_exceptions(&st) & X87_EXC_INVALID) == 0u);
    x87_state_clear_exceptions(&st);

    /* Overflow on store_f32 */
    const x87_float80_t huge = x87_from_bits(0x7ffeu, UINT64_MAX);
    const float ovf = x87_state_store_f32(&st, huge);
    uint32_t ovf_bits;
    memcpy(&ovf_bits, &ovf, sizeof(ovf_bits));
    failures += (ovf_bits != 0x7f800000u);
    failures += ((x87_state_get_exceptions(&st) & (X87_EXC_OVERFLOW | X87_EXC_INEXACT)) !=
                 (unsigned)(X87_EXC_OVERFLOW | X87_EXC_INEXACT));
    x87_state_clear_exceptions(&st);

    /* Subnormal input raises DENORMAL */
    const float sub_f32 = ldexpf(1.0f, -140);
    (void)x87_state_load_f32(&st, sub_f32);
    failures += (x87_state_get_exceptions(&st) != (unsigned)X87_EXC_DENORMAL);
    x87_state_clear_exceptions(&st);

    /* fyl2x special exception flags: log2(0) -> DIVBYZERO, log2(-1) -> INVALID */
    (void)x87_state_fyl2x(&st, zero, one);
    failures += ((x87_state_get_exceptions(&st) & X87_EXC_DIVBYZERO) == 0u);
    x87_state_clear_exceptions(&st);
    (void)x87_state_fyl2x(&st, x87_neg(one), one);
    failures += ((x87_state_get_exceptions(&st) & X87_EXC_INVALID) == 0u);
    x87_state_clear_exceptions(&st);

    /* Constants do not raise INEXACT */
    (void)x87_state_ln2(&st);
    (void)x87_state_log2e(&st);
    (void)x87_state_pi(&st);
    failures += (x87_state_get_exceptions(&st) != 0u);

    /* raise_exceptions */
    x87_state_raise_exceptions(&st, X87_EXC_UNDERFLOW);
    failures += (x87_state_get_exceptions(&st) != (unsigned)X87_EXC_UNDERFLOW);
    x87_state_clear_exceptions(&st);

    /* x87_add_float and x87_multiply_float single-rounding checks */
    failures += (x87_add_float(1.0f, 2.0f) != 3.0f);
    failures += (x87_multiply_float(1.5f, -4.0f) != -6.0f);
    failures += !isnan(x87_multiply_float(0.0f, INFINITY));
    failures += !eq80(x87_state_exp(&st, zero), one);

    /* Hardware control word enter/leave round-trip */
    const uint16_t saved = x87_hw_enter_extended();
    x87_hw_leave_extended(saved);

    if (failures != 0) {
        fprintf(stderr, "test_state: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_state: OK\n");
    return 0;
}
