#include <sys/stat.h>
#include <sys/resource.h>
#include <stdint.h>
#include "../include/minilang.h"

typedef struct {
    char *str;
    Array arr;
} Temp;

static Temp *temps = NULL;
static int temp_count = 0;
static int temp_cap = 0;

static void *xcheck(void *p) {
    if (p == NULL) {
        fprintf(stderr, "Erreur: mémoire insuffisante\n");
        exit(1);
    }
    return p;
}

static uintptr_t stack_base = 0;
static size_t stack_budget = 0;

void stack_init(void) {
    struct rlimit rl;
    size_t size = 8u << 20;
    if (getrlimit(RLIMIT_STACK, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY) size = rl.rlim_cur;
    stack_base = (uintptr_t)__builtin_frame_address(0);
    stack_budget = size / 4 * 3;
}

// Arrête proprement avant que la récursion ne fasse déborder la pile C
void stack_check(int line) {
    if (stack_base - (uintptr_t)__builtin_frame_address(0) > stack_budget) {
        print_error("Récursion ou imbrication trop profonde - Arrêt du programme", line);
        exit(1);
    }
}

Array array_new(int size, VarType elem_type) {
    Array a;
    memset(&a, 0, sizeof(a));
    a.size = size;
    a.elem_type = elem_type;
    a.refs = xcheck(malloc(sizeof(int)));
    *a.refs = 1;
    if (elem_type == VAR_FLOAT) a.float_array = xcheck(calloc(size, sizeof(float)));
    else if (elem_type == VAR_STRING) a.str_array = xcheck(calloc(size, sizeof(char *)));
    else a.int_array = xcheck(calloc(size, sizeof(int)));
    return a;
}

void array_retain(Array a) {
    if (a.refs) (*a.refs)++;
}

void array_release(Array a) {
    if (!a.refs || --(*a.refs) > 0) return;
    if (a.str_array) {
        for (int i = 0; i < a.size; i++) free(a.str_array[i]);
    }
    free(a.str_array);
    free(a.int_array);
    free(a.float_array);
    free(a.refs);
}

static Temp *tmp_push(void) {
    if (temp_count == temp_cap) {
        temp_cap = temp_cap ? temp_cap * 2 : 64;
        temps = xcheck(realloc(temps, temp_cap * sizeof(Temp)));
    }
    Temp *t = &temps[temp_count++];
    memset(t, 0, sizeof(*t));
    return t;
}

char *tmp_str(char *s) {
    xcheck(s);
    tmp_push()->str = s;
    return s;
}

void tmp_array(Array a) {
    tmp_push()->arr = a;
}

int tmp_mark(void) {
    return temp_count;
}

void tmp_release(int mark) {
    while (temp_count > mark) {
        Temp *t = &temps[--temp_count];
        free(t->str);
        array_release(t->arr);
    }
}

void free_variable(Variable *var) {
    if (var->type == VAR_STRING) free(var->value.str_val);
    else if (var->type == VAR_ARRAY) array_release(var->value.array_val);
    free(var->name);
    free(var);
}

void free_function(Function *func) {
    Param *p = func->params;
    while (p) {
        Param *next = p->next;
        free(p->name);
        free(p);
        p = next;
    }
    free(func->name);
    free(func);
}

void clear_return_value(void) {
    if (return_value.value.is_array) array_release(return_value.value.value.array_val);
    else if (return_value.value.type == VAR_STRING) free(return_value.value.value.str_val);
    memset(&return_value, 0, sizeof(return_value));
    return_value.value.type = VAR_VOID;
}

static void free_token_list(Token *list, int count) {
    for (int i = 0; i < count; i++) free(list[i].value);
    free(list);
}

// Appelée aussi par atexit : les sorties sur erreur ne laissent rien derrière
void cleanup(void) {
    while (current_scope) pop_scope();
    free_variables();
    clear_return_value();
    tmp_release(0);
    free(temps);
    temps = NULL;
    temp_cap = 0;
    free_functions();
    while (imported_files) {
        ImportedFile *next = imported_files->next;
        free_token_list(imported_files->tokens, imported_files->token_count);
        unload_native(imported_files->handle);
        free(imported_files->filepath);
        free(imported_files);
        imported_files = next;
    }
    free_token_list(main_tokens, main_token_count);
    main_tokens = NULL;
    main_token_count = 0;
}

char *read_file(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return NULL;
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char *source = xcheck(malloc((size_t)st.st_size + 1));
    size_t n = fread(source, 1, (size_t)st.st_size, f);
    source[n] = '\0';
    fclose(f);
    return source;
}
