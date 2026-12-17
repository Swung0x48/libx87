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

static int check80(int line, const char *expr, x87_float80_t got, x87_float80_t expected)
{
    if (got.sig == expected.sig && got.se == expected.se) return 0;
    fprintf(stderr, "line %d: %s returned %04x:%016llx, expected %04x:%016llx (cw=%04x)\n",
            line, expr, (unsigned)got.se, (unsigned long long)got.sig,
            (unsigned)expected.se, (unsigned long long)expected.sig, (unsigned)read_cw());
    return 1;
}

static int check_flags(int line, const char *expr, unsigned got, unsigned expected)
{
    if (got == expected) return 0;
    fprintf(stderr, "line %d: %s flags %02x, expected %02x (cw=%04x)\n",
            line, expr, got, expected, (unsigned)read_cw());
    return 1;
}

#define CHECK80(expr, expected) check80(__LINE__, #expr, (expr), (expected))
#define CHECK_FLAGS(st, expected) check_flags(__LINE__, #st, x87_state_get_exceptions(st), (expected))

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

    failures += CHECK80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));
    failures += CHECK_FLAGS(&arith, 0u);
    failures += CHECK_FLAGS(&sw, X87_EXC_INEXACT);

    failures += CHECK80(x87_state_div(&trans, one, three), x87_state_div(&sw, one, three));
    failures += CHECK_FLAGS(&trans, X87_EXC_INEXACT);

    failures += CHECK80(x87_state_sin(&trans, zero, NULL), zero);
    failures += CHECK80(x87_state_cos(&trans, zero, NULL), one);
    failures += CHECK80(x87_state_atan2(&trans, zero, one), zero);
    failures += CHECK80(x87_state_sqrt(&arith, x87_state_load_i32(&sw, 4)), x87_state_load_i32(&sw, 2));

    /* Check operand order and exact loads in the native helpers. */
    failures += CHECK80(x87_state_sub(&arith, three, one), x87_from_i32(2));
    failures += CHECK80(x87_state_load_f32(&arith, -1.25f), x87_from_f32(-1.25f));
    failures += CHECK80(x87_state_load_f64(&arith, 1.0000000000000002), x87_from_f64(1.0000000000000002));
    failures += CHECK80(x87_state_scale(&arith, one, three), x87_from_i32(8));

    /* Control word mismatch falls back transparently to software. */
    write_cw((unsigned short)((saved & ~0x0f00u) | 0x023fu));
    x87_state_clear_exceptions(&arith);
    x87_state_clear_exceptions(&sw);
    failures += CHECK80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));
    failures += CHECK_FLAGS(&arith, x87_state_get_exceptions(&sw));

    x87_state_set_precision(&arith, X87_PREC_24);
    x87_state_set_rounding(&arith, X87_ROUND_UP);
    x87_state_set_precision(&sw, X87_PREC_24);
    x87_state_set_rounding(&sw, X87_ROUND_UP);
    failures += CHECK80(x87_state_div(&arith, one, three), x87_state_div(&sw, one, three));

    /* Invalid ext80 encodings must be rejected before CRT domain classification. */
    const x87_float80_t bad = x87_from_bits(0x3fffu, 0u);
    const x87_float80_t dnan = x87_from_bits(0xffffu, UINT64_C(0xc000000000000000));
    x87_state_set_precision(&trans, X87_PREC_53);
    x87_state_clear_exceptions(&trans);
    failures += CHECK80(x87_state_asin(&trans, bad), dnan);
    failures += CHECK_FLAGS(&trans, X87_EXC_INVALID);
    x87_state_clear_exceptions(&trans);
    failures += CHECK80(x87_state_acos(&trans, bad), dnan);
    failures += CHECK_FLAGS(&trans, X87_EXC_INVALID);

    write_cw(saved);
    if (failures != 0) {
        fprintf(stderr, "test_native: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_native: OK\n");
    return 0;
}
