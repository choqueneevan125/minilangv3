#include <ctype.h>
#include <string.h>
#include <minilang_api.h>

static ml_value upper(ml_ctx *ctx, const ml_value *argv) {
    size_t n = strlen(argv[0].as.s);
    char *out = ml_alloc(ctx, n);   /* libéré par MiniLang */
    for (size_t i = 0; i < n; i++) out[i] = toupper((unsigned char)argv[0].as.s[i]);
    return ml_str(out);
}

static ml_value contains(ml_ctx *ctx, const ml_value *argv) {
    (void)ctx;
    return ml_bool(strstr(argv[0].as.s, argv[1].as.s) != NULL);
}

static ml_value chars(ml_ctx *ctx, const ml_value *argv) {
    int n = (int)strlen(argv[0].as.s);
    ml_value out = ml_new_array(ctx, ML_STR_ARRAY, n);
    for (int i = 0; i < n; i++) {
        char c[2] = { argv[0].as.s[i], '\0' };
        ml_set_str(ctx, out, i, c);
    }
    return out;
}

ML_MODULE(m) {
    ml_register(m, "upper", upper, "str(str)");
    ml_register(m, "contains", contains, "bool(str,str)");
    ml_register(m, "chars", chars, "str[](str)");
}
