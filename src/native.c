/* Résolution des imports et modules natifs */
#include <dlfcn.h>
#include <limits.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../include/minilang.h"

#define EXPORT __attribute__((visibility("default"), used, externally_visible))

struct ml_ctx { const char *name; int line; };
struct ml_module { const char *path; };

char current_dir[PATH_MAX] = ".";

/* ---------- recherche des fichiers ---------- */

static int ends_with(const char *s, const char *suffix) {
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && strcmp(s + n - m, suffix) == 0;
}

/* Répertoires de recherche, dans l'ordre de priorité. Renvoie 0 après le dernier. */
static int search_dir(int index, char *out, size_t size) {
    const char *env = getenv("MINILANG_PATH");
    while (env && *env) {
        size_t len = strcspn(env, ":");
        if (len > 0 && index-- == 0) {
            snprintf(out, size, "%.*s", (int)len, env);
            return 1;
        }
        env += len;
        if (*env == ':') env++;
    }
    const char *home = getenv("HOME");
    if (home && *home && index-- == 0) {
        snprintf(out, size, "%s/.minilang/lib", home);
        return 1;
    }
    /* <prefixe>/bin/minilang -> <prefixe>/lib/minilang */
    if (index == 0) {
        char exe[PATH_MAX];
        ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
        if (n > 0) {
            exe[n] = '\0';
            char *slash = strrchr(exe, '/');
            if (slash) {
                *slash = '\0';
                snprintf(out, size, "%s/../lib/minilang", exe);
                return 1;
            }
        }
    }
    return 0;
}

static char *try_file(const char *dir, const char *name, const char *ext) {
    char path[PATH_MAX];
    int n = dir ? snprintf(path, sizeof(path), "%s/%s%s", dir, name, ext)
                : snprintf(path, sizeof(path), "%s%s", name, ext);
    struct stat st;
    if (n < 0 || (size_t)n >= sizeof(path) || stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        return NULL;
    return realpath(path, NULL);
}

static char *try_module(const char *dir, const char *name, int is_file) {
    if (is_file) return try_file(dir, name, "");
    char *found = try_file(dir, name, ".so");
    return found ? found : try_file(dir, name, ".ml");
}

char *resolve_import(const char *spec) {
    int is_file = ends_with(spec, ".ml") || ends_with(spec, ".so");
    char *found = NULL;
    /* chemin explicite : répertoire courant d'abord (comportement 3.6) */
    if (is_file || strchr(spec, '/')) {
        found = try_module(NULL, spec, is_file);
        if (found || spec[0] == '/') return found;
    }
    found = try_module(current_dir, spec, is_file);
    char dir[PATH_MAX];
    for (int i = 0; !found && search_dir(i, dir, sizeof(dir)); i++)
        found = try_module(dir, spec, is_file);
    return found;
}

void set_current_dir(const char *file) {
    const char *slash = strrchr(file, '/');
    if (!slash) snprintf(current_dir, sizeof(current_dir), ".");
    else snprintf(current_dir, sizeof(current_dir), "%.*s", (int)(slash - file + 1), file);
}

void print_search_paths(void) {
    char dir[PATH_MAX];
    printf("1. le dossier du fichier qui importe\n");
    for (int i = 0; search_dir(i, dir, sizeof(dir)); i++) printf("%d. %s\n", i + 2, dir);
}

/* ---------- API des modules ---------- */

static void fatal(const char *fmt, const char *a, const char *b) {
    fprintf(stderr, "Erreur module natif: ");
    fprintf(stderr, fmt, a, b);
    fputc('\n', stderr);
    exit(1);
}

EXPORT void ml_error(ml_ctx *ctx, const char *message) {
    fprintf(stderr, "Erreur ligne %d: [natif %s] %s\n", ctx->line, ctx->name, message);
    exit(1);
}

EXPORT void *ml_alloc(ml_ctx *ctx, size_t size) {
    char *p = size < SIZE_MAX ? calloc(1, size + 1) : NULL;
    if (!p) ml_error(ctx, "mémoire insuffisante");
    return tmp_str(p);
}

static VarType elem_of(ml_type t) {
    return t == ML_INT_ARRAY ? VAR_INT : t == ML_FLOAT_ARRAY ? VAR_FLOAT : VAR_STRING;
}

static ml_value wrap_array(Array a) {
    ml_value v;
    memset(&v, 0, sizeof(v));
    v.type = a.elem_type == VAR_INT ? ML_INT_ARRAY
           : a.elem_type == VAR_FLOAT ? ML_FLOAT_ARRAY : ML_STR_ARRAY;
    v.as.a.size = a.size;
    v.as.a.ints = a.int_array;
    v.as.a.floats = a.float_array;
    v.as.a.strs = a.str_array;
    v.as.a.refs = a.refs;
    return v;
}

EXPORT ml_value ml_new_array(ml_ctx *ctx, ml_type type, int size) {
    if (type < ML_INT_ARRAY || type > ML_STR_ARRAY) ml_error(ctx, "type de tableau invalide");
    if (size <= 0 || size > MAX_ARRAY_SIZE) ml_error(ctx, "taille de tableau invalide");
    Array a = array_new(size, elem_of(type));
    tmp_array(a);
    return wrap_array(a);
}

EXPORT void ml_set_str(ml_ctx *ctx, ml_value array, int i, const char *s) {
    if (array.type != ML_STR_ARRAY || i < 0 || i >= array.as.a.size)
        ml_error(ctx, "écriture de chaîne invalide");
    char *copy = strdup(s ? s : "");
    free(array.as.a.strs[i]);
    array.as.a.strs[i] = copy;
}

/* Lit un nom de type dans une signature ; -1 si inconnu */
static int read_type(const char **s) {
    static const char *names[] = { "void", "int[]", "float[]", "str[]", "int", "float", "str", "bool" };
    static const ml_type types[] = { ML_VOID, ML_INT_ARRAY, ML_FLOAT_ARRAY, ML_STR_ARRAY,
                                     ML_INT, ML_FLOAT, ML_STR, ML_BOOL };
    while (**s == ' ') (*s)++;
    for (int i = 0; i < 8; i++) {
        size_t n = strlen(names[i]);
        if (strncmp(*s, names[i], n) == 0) {
            *s += n;
            while (**s == ' ') (*s)++;
            return types[i];
        }
    }
    return -1;
}

EXPORT void ml_register(ml_module *m, const char *name, ml_cfunc fn, const char *signature) {
    if (!name || !fn || !signature) fatal("%s: enregistrement incomplet%s", m->path, "");
    Function *func = calloc(1, sizeof(Function));
    const char *s = signature;
    int type = read_type(&s);
    if (type < 0 || *s++ != '(') fatal("signature invalide pour %s: %s", name, signature);
    func->native = fn;
    func->native_return = type;
    while (*s != ')') {
        type = read_type(&s);
        if (type <= ML_VOID || func->param_count >= ML_MAX_ARGS || (*s != ',' && *s != ')'))
            fatal("signature invalide pour %s: %s", name, signature);
        func->native_params[func->param_count++] = type;
        if (*s == ',') s++;
    }
    if (find_function(name)) fatal("fonction '%s' déjà définie (%s)", name, m->path);
    func->name = strdup(name);
    add_function(func);
}

void *load_native(const char *path) {
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle) fatal("%s%s", dlerror(), "");
    int *abi = dlsym(handle, "minilang_abi");
    void (*init)(ml_module *);
    *(void **)&init = dlsym(handle, "minilang_init");
    if (!abi || !init) fatal("%s n'est pas un module MiniLang%s", path, "");
    if (*abi != ML_ABI_VERSION) fatal("%s: version d'API incompatible, recompilez-le%s", path, "");
    ml_module m = { path };
    init(&m);
    return handle;
}

void unload_native(void *handle) {
    if (handle) dlclose(handle);
}

/* ---------- appel depuis MiniLang ---------- */

static int convert_arg(ExprResult r, ml_type want, ml_value *out) {
    memset(out, 0, sizeof(*out));
    out->type = want;
    if (want >= ML_INT_ARRAY) {
        if (!r.is_array || r.value.array_val.elem_type != elem_of(want)) return 0;
        *out = wrap_array(r.value.array_val);
        return 1;
    }
    if (r.is_array) return 0;
    switch (want) {
        case ML_INT:   if (r.type != VAR_INT) return 0; out->as.i = r.value.int_val; return 1;
        case ML_BOOL:  if (r.type != VAR_BOOL && r.type != VAR_INT) return 0;
                       out->as.i = r.value.int_val != 0; return 1;
        case ML_FLOAT: if (r.type == VAR_INT) out->as.f = (float)r.value.int_val;
                       else if (r.type == VAR_FLOAT) out->as.f = r.value.float_val;
                       else return 0;
                       return 1;
        case ML_STR:   if (r.type != VAR_STRING) return 0;
                       out->as.s = r.value.str_val ? r.value.str_val : ""; return 1;
        default:       return 0;
    }
}

/* current_token est juste après '(' */
ExprResult call_native(Function *func) {
    ml_ctx ctx = { func->name, TOK(current_token).line };
    ml_value argv[ML_MAX_ARGS];
    int argc = 0;

    while (TOK(current_token).type != TOKEN_RPAREN) {
        if (argc >= func->param_count) ml_error(&ctx, "trop d'arguments");
        if (!convert_arg(evaluate_logical(), func->native_params[argc], &argv[argc]))
            ml_error(&ctx, "type d'argument incompatible");
        argc++;
        if (TOK(current_token).type == TOKEN_COMMA) current_token++;
        else if (TOK(current_token).type != TOKEN_RPAREN) ml_error(&ctx, "')' attendu");
    }
    current_token++;
    if (argc != func->param_count) ml_error(&ctx, "nombre d'arguments incorrect");

    ml_value v = func->native(&ctx, argv);
    ml_type want = func->native_return;
    if (want != ML_VOID && v.type != want) ml_error(&ctx, "type de retour différent de la signature");

    ExprResult r;
    memset(&r, 0, sizeof(r));
    switch (want) {
        case ML_VOID:  r.type = VAR_VOID; break;
        case ML_INT:   r.type = VAR_INT; r.value.int_val = v.as.i; break;
        case ML_BOOL:  r.type = VAR_BOOL; r.value.int_val = v.as.i != 0; break;
        case ML_FLOAT: r.type = VAR_FLOAT; r.value.float_val = v.as.f; break;
        case ML_STR:   r.type = VAR_STRING;
                       r.value.str_val = tmp_str(strdup(v.as.s ? v.as.s : "")); break;
        default: {
            if (!v.as.a.refs) ml_error(&ctx, "tableau non créé par MiniLang");
            Array a = { v.as.a.size, elem_of(want), v.as.a.ints, v.as.a.floats, v.as.a.strs, v.as.a.refs };
            array_retain(a);
            tmp_array(a);
            r.type = VAR_ARRAY;
            r.is_array = 1;
            r.value.array_val = a;
        }
    }
    return r;
}
