/* Exécution de l'AST */
#include <limits.h>
#include "../include/minilang.h"

typedef enum { RUN, DO_BREAK, DO_CONTINUE, DO_RETURN } Flow;

/* Cadre d'appel ; chaînés pour le nettoyage en cas d'arrêt */
typedef struct Frame {
    Variable *slots;
    int count;
    struct Frame *prev;
} Frame;

static Frame *frames;          /* tous les cadres vivants */
static Frame *current;         /* cadre du code en cours */
static Frame *main_frame;
static unsigned generation = 1;

static ExprResult eval(Node *n);
static Flow exec(Node *n);

/* ---------- cadres et variables ---------- */

static void clear_slot(Variable *v) {
    if (v->type == VAR_STRING) free(v->value.str_val);
    else if (v->type == VAR_ARRAY) array_release(v->value.array_val);
    memset(&v->value, 0, sizeof(v->value));
}

static Frame *new_frame(int count) {
    Frame *f = malloc(sizeof(Frame) + (size_t)count * sizeof(Variable));
    if (!f) {
        fprintf(stderr, "Erreur: mémoire insuffisante\n");
        exit(1);
    }
    f->slots = (Variable *)(f + 1);
    f->count = count;
    for (int i = 0; i < count; i++) {
        memset(&f->slots[i], 0, sizeof(Variable));
        f->slots[i].type = VAR_VOID;       /* non déclarée */
    }
    f->prev = frames;
    frames = f;
    return f;
}

static void drop_frame(void) {
    Frame *f = frames;
    frames = f->prev;
    for (int i = 0; i < f->count; i++) clear_slot(&f->slots[i]);
    free(f);
}

void run_cleanup(void) {
    while (frames) drop_frame();
    current = main_frame = NULL;
}

/* NULL si la variable n'est pas (encore) déclarée */
static Variable *find(Node *n) {
    if (n->slot >= 0) {
        Variable *v = &current->slots[n->slot];
        return v->type == VAR_VOID ? NULL : v;
    }
    if (!n->global) {
        int slot = global_slot(n->name);
        if (slot < 0) return NULL;
        n->global = &main_frame->slots[slot];
    }
    return n->global->type == VAR_VOID ? NULL : n->global;
}

/* ---------- conversions ---------- */

static void set_int(ExprResult *r, VarType type, int value) {
    memset(r, 0, sizeof(*r));
    r->type = type;
    r->value.int_val = value;
}

static int to_int(ExprResult r) {
    if (r.type == VAR_FLOAT) return (int)r.value.float_val;
    if (r.type == VAR_STRING) return atoi(r.value.str_val);
    return r.value.int_val;
}

static float to_float(ExprResult r) {
    if (r.type == VAR_FLOAT) return r.value.float_val;
    if (r.type == VAR_STRING) return atof(r.value.str_val);
    return (float)r.value.int_val;
}

bool is_true(ExprResult r) {
    if (r.type == VAR_INT || r.type == VAR_BOOL) return r.value.int_val != 0;
    if (r.type == VAR_FLOAT) return r.value.float_val != 0.0;
    return false;
}

/* chaîne temporaire */
static const char *to_text(ExprResult r) {
    char buffer[64];
    switch (r.type) {
        case VAR_INT:   snprintf(buffer, sizeof(buffer), "%d", r.value.int_val); break;
        case VAR_FLOAT: snprintf(buffer, sizeof(buffer), "%g", r.value.float_val); break;
        case VAR_BOOL:  return r.value.int_val ? "true" : "false";
        case VAR_STRING: return r.value.str_val ? r.value.str_val : "";
        default: return "";
    }
    return tmp_str(strdup(buffer));
}

static ExprResult temp_string(char *owned) {
    ExprResult r;
    memset(&r, 0, sizeof(r));
    r.type = VAR_STRING;
    r.value.str_val = tmp_str(owned);
    return r;
}

static __attribute__((noreturn)) void stop(const char *message, int line) {
    print_error(message, line);
    exit(1);
}

static const char *array_name(VarType elem) {
    return elem == VAR_INT ? "int[]" : elem == VAR_FLOAT ? "float[]"
         : elem == VAR_STRING ? "str[]" : "tableau";
}

static void type_mismatch(const char *what, VarType expected, VarType got, int line) {
    char message[256];
    snprintf(message, sizeof(message), "%s incompatible (attendu: %s, recu: %s)",
             what, array_name(expected), array_name(got));
    print_error(message, line);
}

/* ---------- appels ---------- */

static ExprResult call_native_node(Node *n, Function *f) {
    ExprResult args[ML_MAX_ARGS] = {0};
    if (n->count != f->param_count || n->count > ML_MAX_ARGS)
        return call_native(f, args, n->count, n->line);
    for (int i = 0; i < n->count; i++) args[i] = eval(n->list[i]);
    return call_native(f, args, n->count, n->line);
}

static ExprResult call(Node *n) {
    ExprResult result;
    set_int(&result, VAR_VOID, 0);

    if (n->generation != generation) {
        n->func = find_function(n->name);
        n->generation = generation;
    }
    Function *f = n->func;
    if (!f) {
        print_error("Fonction non définie", n->line);
        return result;
    }
    if (f->native) return call_native_node(n, f);
    if (n->count != f->param_count) {
        print_error("Nombre d'arguments incorrect", n->line);
        return result;
    }

    stack_check(n->line);
    Frame *frame = new_frame(f->nlocals);
    int i = 0;
    for (Param *p = f->params; p; p = p->next, i++) {
        Variable *v = &frame->slots[i];
        Node *arg = n->list[i];
        if (p->is_array) {
            /* passage par référence : il faut le nom d'un tableau */
            Variable *src = arg->kind == N_VAR ? find(arg) : NULL;
            /* comme en 3.x : l'appel est abandonné, le programme continue */
            if (!src || src->type != VAR_ARRAY) {
                print_error("Tableau attendu comme argument", n->line);
                drop_frame();
                return result;
            }
            if (src->value.array_val.elem_type != p->type) {
                type_mismatch("Type de tableau", p->type, src->value.array_val.elem_type, n->line);
                drop_frame();
                return result;
            }
            array_retain(src->value.array_val);
            v->value.array_val = src->value.array_val;
            v->type = VAR_ARRAY;
            continue;
        }
        ExprResult value = eval(arg);
        if (value.is_array) set_int(&value, VAR_INT, 0);   /* 0 ou "" */
        if (p->type == VAR_INT) v->value.int_val = to_int(value);
        else if (p->type == VAR_FLOAT) v->value.float_val = to_float(value);
        else if (p->type == VAR_BOOL) v->value.int_val = is_true(value);
        else v->value.str_val = strdup(value.type == VAR_STRING ? value.value.str_val : "");
        v->type = p->type;
    }

    Frame *caller = current;
    Function *caller_func = current_function;
    current = frame;
    current_function = f;
    Flow flow = exec(f->body);
    current = caller;
    current_function = caller_func;
    drop_frame();

    if (flow == DO_RETURN && return_value.has_return) {
        result = return_value.value;
        if (result.is_array) tmp_array(result.value.array_val);
        else if (result.type == VAR_STRING) tmp_str(result.value.str_val);
        memset(&return_value, 0, sizeof(return_value));
    } else if (f->is_array_return) {
        result.type = VAR_ARRAY;
        result.is_array = 1;
        result.value.array_val.elem_type = f->return_type;
    } else {
        result.type = f->return_type;
        if (result.type == VAR_STRING) result.value.str_val = "";
    }
    return result;
}

/* ---------- bit à bit ---------- */

static int is_bit_op(int op) {
    return op == TOKEN_BAND || op == TOKEN_BOR || op == TOKEN_BXOR ||
           op == TOKEN_SHL || op == TOKEN_SHR;
}

static int is_bit_assign(int op) {
    return op >= TOKEN_AND_ASSIGN && op <= TOKEN_SHR_ASSIGN;
}

/* les opérations bit à bit n'acceptent que int et bool */
static int bit_value(ExprResult r, int line) {
    if (r.is_array || (r.type != VAR_INT && r.type != VAR_BOOL))
        stop("Opération bit à bit : entier attendu", line);
    return r.value.int_val;
}

static int bit_apply(int op, int a, int b, int line) {
    if (op == TOKEN_BAND || op == TOKEN_AND_ASSIGN) return a & b;
    if (op == TOKEN_BOR || op == TOKEN_OR_ASSIGN) return a | b;
    if (op == TOKEN_BXOR || op == TOKEN_XOR_ASSIGN) return a ^ b;
    if (b < 0 || b > 31) stop("Décalage invalide (0 à 31)", line);
    if (op == TOKEN_SHL || op == TOKEN_SHL_ASSIGN) return (int)((unsigned)a << b);
    return a >> b;                        /* arithmétique : garde le signe */
}

/* ---------- expressions ---------- */

static ExprResult binary(Node *n) {
    ExprResult l = eval(n->a);
    ExprResult r = eval(n->b);
    ExprResult out;
    int op = n->op;

    /* chemin rapide : deux entiers */
    if (l.type == VAR_INT && r.type == VAR_INT && !l.is_array && !r.is_array) {
        int a = l.value.int_val, b = r.value.int_val;
        switch (op) {
            case TOKEN_PLUS:  l.value.int_val = (int)((unsigned)a + (unsigned)b); return l;
            case TOKEN_MINUS: l.value.int_val = (int)((unsigned)a - (unsigned)b); return l;
            case TOKEN_MULT:  l.value.int_val = (int)((unsigned)a * (unsigned)b); return l;
            case TOKEN_DIV:
                if (!b) stop("Division par zéro - Arrêt du programme", n->line);
                l.value.int_val = b == -1 ? (int)(0u - (unsigned)a) : a / b;
                return l;
            case TOKEN_MOD:
                if (!b) stop("Modulo par zéro - Arrêt du programme", n->line);
                l.value.int_val = b == -1 ? 0 : a % b;
                return l;
            case TOKEN_EQ:  l.value.int_val = a == b; return l;
            case TOKEN_NEQ: l.value.int_val = a != b; return l;
            case TOKEN_LT:  l.value.int_val = a < b; return l;
            case TOKEN_GT:  l.value.int_val = a > b; return l;
            case TOKEN_LTE: l.value.int_val = a <= b; return l;
            case TOKEN_GTE: l.value.int_val = a >= b; return l;
        }
    }

    if (is_bit_op(op)) {
        int a = bit_value(l, n->line);
        set_int(&out, VAR_INT, bit_apply(op, a, bit_value(r, n->line), n->line));
        return out;
    }

    if (l.is_array || r.is_array) {
        if (op < TOKEN_EQ || op > TOKEN_GTE)
            stop("Opération invalide sur une chaîne ou un tableau", n->line);
        set_int(&out, VAR_INT, op == TOKEN_NEQ);   /* jamais égaux */
        return out;
    }
    int strings = (l.type == VAR_STRING) + (r.type == VAR_STRING);

    if (op >= TOKEN_EQ && op <= TOKEN_GTE) {
        set_int(&out, VAR_INT, 0);
        if (strings == 2) {
            if (op == TOKEN_EQ || op == TOKEN_NEQ)
                out.value.int_val = (strcmp(l.value.str_val, r.value.str_val) == 0) == (op == TOKEN_EQ);
            else
                print_error("Opérateur non supporté pour les chaînes", n->line);
            return out;
        }
        if (strings) {
            print_error("Comparaison entre une chaîne et un nombre", n->line);
            return out;
        }
        float a = to_float(l), b = to_float(r);
        out.value.int_val = op == TOKEN_EQ ? a == b : op == TOKEN_NEQ ? a != b
                          : op == TOKEN_LT ? a < b : op == TOKEN_GT ? a > b
                          : op == TOKEN_LTE ? a <= b : a >= b;
        return out;
    }

    if (strings) {
        if (op != TOKEN_PLUS) stop("Opération invalide sur une chaîne ou un tableau", n->line);
        return temp_string(concat_strings(to_text(l), to_text(r)));
    }

    set_int(&out, VAR_INT, 0);
    if (l.type == VAR_FLOAT || r.type == VAR_FLOAT) {
        float a = to_float(l), b = to_float(r);
        out.type = VAR_FLOAT;
        if (op == TOKEN_PLUS) out.value.float_val = a + b;
        else if (op == TOKEN_MINUS) out.value.float_val = a - b;
        else if (op == TOKEN_MULT) out.value.float_val = a * b;
        else if (op == TOKEN_MOD) stop("Modulo sur un float", n->line);
        else if (b == 0) stop("Division par zéro - Arrêt du programme", n->line);
        else out.value.float_val = a / b;
        return out;
    }
    /* bool mêlé à un entier */
    unsigned a = l.value.int_val, b = r.value.int_val;
    if (op == TOKEN_PLUS) out.value.int_val = (int)(a + b);
    else if (op == TOKEN_MINUS) out.value.int_val = (int)(a - b);
    else if (op == TOKEN_MULT) out.value.int_val = (int)(a * b);
    else if (!b) stop(op == TOKEN_DIV ? "Division par zéro - Arrêt du programme"
                                      : "Modulo par zéro - Arrêt du programme", n->line);
    else if ((int)b == -1) out.value.int_val = op == TOKEN_DIV ? (int)(0u - a) : 0;
    else out.value.int_val = op == TOKEN_DIV ? (int)a / (int)b : (int)a % (int)b;
    return out;
}

/* NULL (avec message) si l'indice sort du tableau */
static int check_index(Array a, int index, int line) {
    if (index >= 0 && index < a.size) return 1;
    char message[128];
    snprintf(message, sizeof(message), "Index tableau hors limites: %d (taille: %d)", index, a.size);
    print_error(message, line);
    return 0;
}

static char *read_line(const char *prompt) {
    if (prompt) {
        printf("%s", prompt);
        fflush(stdout);
    }
    char buffer[1024];
    if (!fgets(buffer, sizeof(buffer), stdin)) return strdup("");
    buffer[strcspn(buffer, "\n")] = '\0';
    return strdup(buffer);
}

static ExprResult eval(Node *n) {
    ExprResult r;
    switch (n->kind) {
        case N_LIT:
            return n->lit;
        case N_VAR: {
            Variable *v = find(n);
            set_int(&r, VAR_INT, 0);
            if (!v) return r;
            r.type = v->type;
            if (v->type == VAR_STRING) {
                /* copie : la variable peut changer avant l'usage de la valeur */
                r.value.str_val = tmp_str(strdup(v->value.str_val ? v->value.str_val : ""));
            } else if (v->type == VAR_ARRAY) {
                r.is_array = 1;
                r.value.array_val = v->value.array_val;
                array_retain(r.value.array_val);
                tmp_array(r.value.array_val);
            } else if (v->type == VAR_FLOAT) {
                r.value.float_val = v->value.float_val;
            } else {
                r.value.int_val = v->value.int_val;
            }
            return r;
        }
        case N_INDEX: {
            int index = to_int(eval(n->a));
            Variable *v = find(n);
            set_int(&r, VAR_INT, 0);
            if (!v || v->type != VAR_ARRAY) return r;
            Array a = v->value.array_val;
            if (!check_index(a, index, n->line)) return r;
            r.type = a.elem_type;
            if (a.elem_type == VAR_INT) r.value.int_val = a.int_array[index];
            else if (a.elem_type == VAR_FLOAT) r.value.float_val = a.float_array[index];
            else r.value.str_val = tmp_str(strdup(a.str_array[index] ? a.str_array[index] : ""));
            return r;
        }
        case N_CALL:
            return call(n);
        case N_NOT:
            r = eval(n->a);
            set_int(&r, VAR_INT, !is_true(r));
            return r;
        case N_BNOT:
            r = eval(n->a);
            set_int(&r, VAR_INT, ~bit_value(r, n->line));
            return r;
        case N_NEG:
            r = eval(n->a);
            if (r.is_array || r.type == VAR_STRING)
                stop("Opération invalide sur une chaîne ou un tableau", n->line);
            if (r.type == VAR_FLOAT) r.value.float_val = -r.value.float_val;
            else set_int(&r, VAR_INT, (int)(0u - (unsigned)r.value.int_val));
            return r;
        case N_BIN:
            return binary(n);
        case N_LOGIC: {
            /* court-circuit : la droite n'est évaluée que si nécessaire */
            int left = is_true(eval(n->a));
            if (left == (n->op == TOKEN_AND)) left = is_true(eval(n->b));
            set_int(&r, VAR_INT, left);
            return r;
        }
        case N_LENGTH: {
            ExprResult s = eval(n->a);
            if (s.type != VAR_STRING || s.is_array) stop(".length attend une chaîne", n->line);
            set_int(&r, VAR_INT, (int)strlen(s.value.str_val));
            return r;
        }
        case N_SUBSTR: {
            ExprResult s = eval(n->a);
            int start = to_int(eval(n->b)), end = to_int(eval(n->c));
            if (s.type != VAR_STRING || s.is_array) stop(".substring attend une chaîne", n->line);
            int len = (int)strlen(s.value.str_val);
            if (start < 0) start = 0;
            if (end > len) end = len;
            if (start >= end) return temp_string(strdup(""));
            return temp_string(strndup(s.value.str_val + start, end - start));
        }
        case N_INPUT:
            return temp_string(read_line(n->name));
        default:
            stop("Noeud d'expression invalide", n->line);
    }
}

/* ---------- instructions ---------- */

static void redeclaration(Node *n) {
    char message[256];
    snprintf(message, sizeof(message), "Variable '%s' deja declaree", n->name);
    print_error(message, 0);
}

/* Écrit value dans une variable en la convertissant à son type */
static void store(Variable *v, ExprResult value, int line) {
    if (value.is_array) {
        if (v->type != VAR_ARRAY) {
            print_error("Impossible d'affecter un tableau a une variable simple (utilisez type[])", line);
        } else if (v->value.array_val.elem_type != value.value.array_val.elem_type) {
            type_mismatch("Type de tableau", v->value.array_val.elem_type,
                          value.value.array_val.elem_type, line);
        } else {
            array_retain(value.value.array_val);
            array_release(v->value.array_val);
            v->value.array_val = value.value.array_val;
        }
        return;
    }
    switch (v->type) {
        case VAR_INT: v->value.int_val = to_int(value); break;
        case VAR_FLOAT: v->value.float_val = to_float(value); break;
        case VAR_BOOL:
            if (value.type == VAR_STRING)
                v->value.int_val = !strcmp(value.value.str_val, "true") || !strcmp(value.value.str_val, "1");
            else
                v->value.int_val = is_true(value);
            break;
        case VAR_STRING: {
            char *copy = strdup(to_text(value));
            free(v->value.str_val);
            v->value.str_val = copy;
            break;
        }
        default:
            print_error("Affectation incompatible avec un tableau", line);
    }
}

static int apply_int(int current_value, int op, int operand, int line) {
    unsigned a = current_value, b = operand;
    if (is_bit_assign(op)) return bit_apply(op, current_value, operand, line);
    if (op == TOKEN_PLUS_ASSIGN) return (int)(a + b);
    if (op == TOKEN_MINUS_ASSIGN) return (int)(a - b);
    if (op == TOKEN_MULT_ASSIGN) return (int)(a * b);
    if (!operand) stop("Division par zéro - Arrêt du programme", line);
    return operand == -1 ? (int)(0u - a) : current_value / operand;
}

static float apply_float(float current_value, int op, float operand, int line) {
    if (op == TOKEN_PLUS_ASSIGN) return current_value + operand;
    if (op == TOKEN_MINUS_ASSIGN) return current_value - operand;
    if (op == TOKEN_MULT_ASSIGN) return current_value * operand;
    if (operand == 0) stop("Division par zéro - Arrêt du programme", line);
    return current_value / operand;
}

static void assign(Node *n) {
    Variable *v = find(n);
    if (!v) {
        char message[256];
        snprintf(message, sizeof(message), "Variable '%s' non declaree", n->name);
        print_error(message, n->line);
        return;
    }
    ExprResult value = eval(n->a);
    if (n->op == TOKEN_ASSIGN) {
        store(v, value, n->line);
    } else if (is_bit_assign(n->op)) {
        if (v->type != VAR_INT) stop("Opération bit à bit : entier attendu", n->line);
        v->value.int_val = apply_int(v->value.int_val, n->op, bit_value(value, n->line), n->line);
    } else if (value.is_array) {
        print_error("Opérateur non supporté pour les tableaux", n->line);
    } else if (v->type == VAR_INT) {
        v->value.int_val = apply_int(v->value.int_val, n->op, to_int(value), n->line);
    } else if (v->type == VAR_FLOAT) {
        v->value.float_val = apply_float(v->value.float_val, n->op, to_float(value), n->line);
    } else if (v->type == VAR_STRING && n->op == TOKEN_PLUS_ASSIGN) {
        char *joined = concat_strings(v->value.str_val, to_text(value));
        free(v->value.str_val);
        v->value.str_val = joined;
    } else if (v->type == VAR_STRING) {
        print_error("Operateur non supporte pour les chaines (utilisez += pour concatener)", n->line);
    }
}

static void assign_index(Node *n) {
    int index = to_int(eval(n->a));
    ExprResult value = eval(n->b);
    Variable *v = find(n);
    if (!v || v->type != VAR_ARRAY) return;
    Array a = v->value.array_val;
    if (!check_index(a, index, n->line)) return;
    if (is_bit_assign(n->op)) {
        if (a.elem_type != VAR_INT) stop("Opération bit à bit : entier attendu", n->line);
        a.int_array[index] = bit_apply(n->op, a.int_array[index], bit_value(value, n->line), n->line);
    } else if (value.is_array) {
        print_error("Un élément ne peut pas contenir un tableau", n->line);
    } else if (a.elem_type == VAR_INT) {
        int x = to_int(value);
        a.int_array[index] = n->op == TOKEN_ASSIGN ? x
            : apply_int(a.int_array[index], n->op, x, n->line);
    } else if (a.elem_type == VAR_FLOAT) {
        float x = to_float(value);
        a.float_array[index] = n->op == TOKEN_ASSIGN ? x
            : apply_float(a.float_array[index], n->op, x, n->line);
    } else if (n->op == TOKEN_ASSIGN) {
        char *copy = strdup(to_text(value));
        free(a.str_array[index]);
        a.str_array[index] = copy;
    }
}

static void declare(Node *n) {
    Variable *v = &current->slots[n->slot];
    if (n->redeclared && v->type != VAR_VOID) {
        redeclaration(n);
        if (n->kind != N_DECL || v->type != n->type) {
            if (n->a && n->kind == N_DECL) eval(n->a);
            return;
        }
    }
    clear_slot(v);

    if (n->kind == N_DECL) {
        v->type = n->type;
        if (n->a) {
            ExprResult value = eval(n->a);
            if (value.is_array)
                print_error("Impossible d'affecter un tableau a une variable simple (utilisez type[])", n->line);
            else
                store(v, value, n->line);
        }
        return;
    }

    v->type = VAR_VOID;
    if (n->kind == N_DECL_ARRAY) {
        int size = to_int(eval(n->a));
        if (size <= 0) {
            char message[128];
            snprintf(message, sizeof(message), "Taille de tableau invalide: %d (doit être > 0)", size);
            print_error(message, n->line);
            return;
        }
        if (size > MAX_ARRAY_SIZE) stop("Tableau trop grand - Arrêt du programme", n->line);
        v->value.array_val = array_new(size, n->type);
    } else {
        ExprResult value = eval(n->a);
        if (!value.is_array) {
            print_error("Expression retournant un tableau attendue", n->line);
            return;
        }
        if (value.value.array_val.elem_type != n->type) {
            type_mismatch("Type de tableau", n->type, value.value.array_val.elem_type, n->line);
            return;
        }
        v->value.array_val = value.value.array_val;
        array_retain(v->value.array_val);
    }
    v->type = VAR_ARRAY;
}

/* Vérifie puis mémorise la valeur ; RUN si elle est refusée */
static Flow do_return(Node *n) {
    clear_return_value();
    if (!n->a) {
        return_value.has_return = true;
        return DO_RETURN;
    }
    ExprResult value = eval(n->a);
    Function *f = current_function;
    if (f && f->is_array_return) {
        if (!value.is_array) {
            char message[128];
            snprintf(message, sizeof(message), "La fonction doit retourner %s, pas un type simple",
                     array_name(f->return_type));
            print_error(message, n->line);
            return RUN;
        }
        if (value.value.array_val.elem_type != f->return_type) {
            type_mismatch("Type de retour", f->return_type, value.value.array_val.elem_type, n->line);
            return RUN;
        }
    } else if (f && value.is_array) {
        const char *t = f->return_type == VAR_INT ? "int" : f->return_type == VAR_FLOAT ? "float"
                      : f->return_type == VAR_STRING ? "str" : f->return_type == VAR_BOOL ? "bool" : "void";
        char message[128];
        snprintf(message, sizeof(message), "La fonction doit retourner %s, pas un tableau", t);
        print_error(message, n->line);
        return RUN;
    }
    if (value.is_array) array_retain(value.value.array_val);
    else if (value.type == VAR_STRING) value.value.str_val = strdup(value.value.str_val);
    return_value.value = value;
    return_value.has_return = true;
    return DO_RETURN;
}

static void print(Node *n) {
    ExprResult r = eval(n->a);
    if (r.is_array) print_error("Impossible d'afficher un tableau entier", n->line);
    else if (r.type == VAR_INT) printf("%d\n", r.value.int_val);
    else if (r.type == VAR_FLOAT) printf("%g\n", r.value.float_val);
    else if (r.type == VAR_STRING) printf("%s\n", r.value.str_val);
    else if (r.type == VAR_BOOL) printf("%s\n", r.value.int_val ? "true" : "false");
}

static int test(Node *n) {
    int mark = tmp_mark();
    int yes = is_true(eval(n));
    tmp_release(mark);
    return yes;
}

static Flow loop(Node *condition, Node *step, Node *body) {
    while (condition && test(condition)) {
        Flow flow = exec(body);
        if (flow == DO_BREAK) break;
        if (flow == DO_RETURN) return flow;
        if (step) exec(step);
    }
    return RUN;
}

static Flow exec_node(Node *n) {
    switch (n->kind) {
        case N_BLOCK:
            for (int i = 0; i < n->count; i++) {
                Flow flow = exec(n->list[i]);
                if (flow != RUN) return flow;
            }
            return RUN;
        case N_PRINT: print(n); return RUN;
        case N_EXPR: eval(n->a); return RUN;
        case N_DECL:
        case N_DECL_ARRAY:
        case N_DECL_FROM: declare(n); return RUN;
        case N_ASSIGN: assign(n); return RUN;
        case N_ASSIGN_INDEX: assign_index(n); return RUN;
        case N_IF:
            if (test(n->a)) return n->b ? exec(n->b) : RUN;
            return n->c ? exec(n->c) : RUN;
        case N_WHILE: return loop(n->a, NULL, n->b);
        case N_FOR:
            if (n->a) exec(n->a);
            return loop(n->b, n->c, n->d);
        case N_RETURN: return do_return(n);
        case N_BREAK: return DO_BREAK;
        case N_CONTINUE: return DO_CONTINUE;
        case N_FUNCDEF:
            if (find_function(n->func->name) != n->func) {
                add_function(n->func);
                generation++;
            }
            return RUN;
        case N_IMPORT:
            process_import(n->name, n->line);
            generation++;
            return RUN;
        default:
            eval(n);
            return RUN;
    }
}

/* Chaque instruction libère ses temporaires */
static Flow exec(Node *n) {
    int mark = tmp_mark();
    Flow flow = exec_node(n);
    tmp_release(mark);
    return flow;
}

static void run_module(Node *module) {
    for (int i = 0; i < module->count; i++) exec(module->list[i]);
}

void process_import(const char *spec, int line) {
    char *path = resolve_import(spec);
    if (path == NULL) {
        char error_msg[512];
        snprintf(error_msg, sizeof(error_msg), "Impossible d'ouvrir le fichier: %s", spec);
        print_error(error_msg, line);
        return;
    }
    
    // Chemins canoniques : un même fichier n'est chargé qu'une fois
    for (ImportedFile *f = imported_files; f != NULL; f = f->next) {
        if (strcmp(f->filepath, path) == 0) {
            free(path);
            return;
        }
    }
    
    size_t len = strlen(path);
    int native = len > 3 && strcmp(path + len - 3, ".so") == 0;
    char *source = NULL;
    if (!native && (source = read_file(path)) == NULL) {
        print_error("Lecture du module impossible", line);
        free(path);
        return;
    }
    
    // Enregistré AVANT le chargement : coupe les imports circulaires
    ImportedFile *new_import = calloc(1, sizeof(ImportedFile));
    new_import->filepath = path;
    new_import->next = imported_files;
    imported_files = new_import;
    
    if (native) {
        new_import->handle = load_native(path);
        return;
    }
    
    char saved_dir[PATH_MAX];
    strcpy(saved_dir, current_dir);
    set_current_dir(path);
    
    // Analyse, puis les tokens sont libérés avant d'exécuter les définitions
    lexer(source);
    free(source);
    current_token = 0;
    Node *module = parse_module();
    free_tokens();
    run_module(module);
    
    strcpy(current_dir, saved_dir);
}

void run_program(Node *program, int nslots) {
    stack_check(0);
    main_frame = current = new_frame(nslots);
    for (int i = 0; i < program->count; i++)
        if (exec(program->list[i]) == DO_RETURN) break;
    drop_frame();
    current = main_frame = NULL;
}

/* ---------- utilitaires de chaînes ---------- */

char *concat_strings(const char *s1, const char *s2) {
    if (!s1) s1 = "";
    if (!s2) s2 = "";
    size_t a = strlen(s1), b = strlen(s2);
    char *out = malloc(a + b + 1);
    if (!out) stop("mémoire insuffisante", 0);
    memcpy(out, s1, a);
    memcpy(out + a, s2, b + 1);
    return out;
}
