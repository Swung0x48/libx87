/* test_cpp_compat.cpp -- Verify <libx87/x87.h> and <libx87/cert.h> compile
 * cleanly as C++11 and survive Windows rpcndr.h macros.
 */
#define small char
#include <libx87/cert.h>
#include <libx87/x87.h>
#undef small

int main()
{
    const x87_ctx_t ctx = x87_ctx_default();
    const x87_float80_t q = x87_div(ctx, x87_from_i32(1), x87_from_i32(4));
    if (x87_to_f64(ctx, q) != 0.25) return 1;
    if (x87_to_f64(ctx, x87_sqrt(ctx, x87_from_i32(4))) != 2.0) return 1;

    x87_state_t st;
    x87_state_init(&st, X87_PREC_64, X87_ROUND_NEAREST);
    if (x87_state_store_f64(&st, x87_state_add(&st, x87_state_load_i32(&st, 2),
                                               x87_state_load_i32(&st, 3))) != 5.0) {
        return 1;
    }

    double out = 0.0;
    if (!x87_cert_dd_to_double(x87_cert_dd_mul_f64(1.5, 2.0), &out) || out != 3.0) return 1;
    return 0;
}
