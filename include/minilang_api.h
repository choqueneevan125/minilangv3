/* API publique des modules natifs MiniLang. Seul header à inclure. */
#ifndef MINILANG_API_H
#define MINILANG_API_H

#include <stddef.h>

#define ML_ABI_VERSION 1
#define ML_MAX_ARGS 16

typedef enum {
    ML_VOID, ML_INT, ML_FLOAT, ML_STR, ML_BOOL,
    ML_INT_ARRAY, ML_FLOAT_ARRAY, ML_STR_ARRAY
} ml_type;

/* Tableau : un seul des trois pointeurs est non nul, selon le type */
typedef struct {
    int size;
    int *ints;
    float *floats;
    char **strs;     /* élément possiblement NULL ; écrire avec ml_set_str */
    int *refs;       /* interne, ne pas toucher */
} ml_array;

typedef struct {
    ml_type type;
    union {
        int i;       /* ML_INT et ML_BOOL */
        float f;
        const char *s;
        ml_array a;
    } as;
} ml_value;

typedef struct ml_ctx ml_ctx;         /* appel en cours */
typedef struct ml_module ml_module;   /* module en cours de chargement */
typedef ml_value (*ml_cfunc)(ml_ctx *ctx, const ml_value *argv);

/* --- fournies par l'interpréteur --- */
/* signature : "int(int,int)", "void(float[])", "str()" */
void ml_register(ml_module *m, const char *name, ml_cfunc fn, const char *signature);
/* mémoire temporaire à zéro, libérée par MiniLang après l'instruction */
void *ml_alloc(ml_ctx *ctx, size_t size);
/* nouveau tableau de ML_INT_ARRAY, ML_FLOAT_ARRAY ou ML_STR_ARRAY */
ml_value ml_new_array(ml_ctx *ctx, ml_type type, int size);
/* copie s dans la case i d'un tableau de chaînes */
void ml_set_str(ml_ctx *ctx, ml_value array, int i, const char *s);
/* affiche l'erreur et arrête le programme */
void ml_error(ml_ctx *ctx, const char *message) __attribute__((noreturn));

/* --- constructeurs --- */
static inline ml_value ml_void(void)       { ml_value v = { .type = ML_VOID };  return v; }
static inline ml_value ml_int(int x)       { ml_value v = { .type = ML_INT };   v.as.i = x; return v; }
static inline ml_value ml_bool(int x)      { ml_value v = { .type = ML_BOOL };  v.as.i = !!x; return v; }
static inline ml_value ml_float(float x)   { ml_value v = { .type = ML_FLOAT }; v.as.f = x; return v; }
static inline ml_value ml_str(const char *s) { ml_value v = { .type = ML_STR }; v.as.s = s; return v; }

/* Point d'entrée d'un module : ML_MODULE(m) { ml_register(m, ...); } */
#define ML_MODULE(m) \
    __attribute__((visibility("default"))) int minilang_abi = ML_ABI_VERSION; \
    __attribute__((visibility("default"))) void minilang_init(ml_module *m)

#endif
