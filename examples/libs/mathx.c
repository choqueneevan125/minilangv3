#include <math.h>
#include <minilang_api.h>

static ml_value gcd(ml_ctx *ctx, const ml_value *argv) {
    (void)ctx;
    unsigned a = argv[0].as.i, b = argv[1].as.i;
    while (b) { unsigned t = a % b; a = b; b = t; }
    return ml_int((int)a);
}

static ml_value root(ml_ctx *ctx, const ml_value *argv) {
    if (argv[0].as.f < 0) ml_error(ctx, "racine d'un nombre negatif");
    return ml_float(sqrtf(argv[0].as.f));
}

static ml_value range(ml_ctx *ctx, const ml_value *argv) {
    ml_value out = ml_new_array(ctx, ML_INT_ARRAY, argv[0].as.i);
    for (int i = 0; i < out.as.a.size; i++) out.as.a.ints[i] = i;
    return out;
}

/* les tableaux sont passés par référence */
static ml_value scale(ml_ctx *ctx, const ml_value *argv) {
    (void)ctx;
    for (int i = 0; i < argv[0].as.a.size; i++) argv[0].as.a.floats[i] *= argv[1].as.f;
    return ml_void();
}

ML_MODULE(m) {
    ml_register(m, "gcd", gcd, "int(int,int)");
    ml_register(m, "root", root, "float(float)");
    ml_register(m, "range", range, "int[](int)");
    ml_register(m, "scale", scale, "void(float[],float)");
}
