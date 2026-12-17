/* test_native.c -- Hardware x87 native path verification on 32-bit x86. */
#include <libx87/x87.h>

#include <stdio.h>

static unsigned short read_cw(void)
{
    unsigned short control;
#if defined(_MSC_VER)
    __asm fnstcw control
#else
    __asm__ __volatile__("fnstcw %0" : "=m"(control));
#endif
    return control;
}

static void write_cw(unsigned short control)
{
#if defined(_MSC_VER)
    __asm fldcw control
#else
    __asm__ __volatile__("fldcw %0" : : "m"(control));
#endif
}

static bool eq80(x87_float80_t a, x87_float80_t b)
{
    return a.sig == b.sig && a.se == b.se;
}

int main(void)
{
    const unsigned short saved = read_cw();
    write_cw((unsigned short)((saved & ~0x0f00u) | 0x033fu));

    x87_state_t sw, arith, trans;
    x87_state_init(&sw, X87_PREC_64, X87_ROUND_NEAREST);
    x87_state_init_native(&arith, X87_PREC_64, X87_ROUND_NEAREST, true, false);
    x87_state_init_native(&trans, X87_PREC_64, X87_ROUND_NEAREST, false, true);

    const x87_float80_t zero = x87_state_load_i32(&sw, 0);
    const x87_float80_t one = x87_state_load_i32(&sw, 1);
    const x87_float80_t three = x87_state_load_i32(&sw, 3);
    int failures = 0;

    failures += !eq80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));
    failures += (x87_state_get_exceptions(&arith) != 0u);
    failures += (x87_state_get_exceptions(&sw) != (unsigned)X87_EXC_INEXACT);

    failures += !eq80(x87_state_div(&trans, one, three), x87_state_div(&sw, one, three));
    failures += (x87_state_get_exceptions(&trans) != (unsigned)X87_EXC_INEXACT);

    failures += !eq80(x87_state_sin(&trans, zero, NULL), zero);
    failures += !eq80(x87_state_cos(&trans, zero, NULL), one);
    failures += !eq80(x87_state_atan2(&trans, zero, one), zero);
    failures += !eq80(x87_state_sqrt(&arith, x87_state_load_i32(&sw, 4)), x87_state_load_i32(&sw, 2));

    /* Control word mismatch falls back transparently to software. */
    write_cw((unsigned short)((saved & ~0x0f00u) | 0x023fu));
    x87_state_clear_exceptions(&arith);
    x87_state_clear_exceptions(&sw);
    failures += !eq80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));
    failures += (x87_state_get_exceptions(&arith) != x87_state_get_exceptions(&sw));

    x87_state_set_precision(&arith, X87_PREC_24);
    x87_state_set_rounding(&arith, X87_ROUND_UP);
    x87_state_set_precision(&sw, X87_PREC_24);
    x87_state_set_rounding(&sw, X87_ROUND_UP);
    failures += !eq80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));

    /* Invalid ext80 encodings must be rejected before CRT domain classification. */
    const x87_float80_t bad = x87_from_bits(0x3fffu, 0u);
    const x87_float80_t dnan = x87_from_bits(0xffffu, UINT64_C(0xc000000000000000));
    x87_state_set_precision(&trans, X87_PREC_53);
    x87_state_clear_exceptions(&trans);
    failures += !eq80(x87_state_asin(&trans, bad), dnan);
    failures += x87_state_get_exceptions(&trans) != X87_EXC_INVALID;
    x87_state_clear_exceptions(&trans);
    failures += !eq80(x87_state_acos(&trans, bad), dnan);
    failures += x87_state_get_exceptions(&trans) != X87_EXC_INVALID;

    write_cw(saved);
    if (failures != 0) {
        fprintf(stderr, "test_native: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_native: OK\n");
    return 0;
}
