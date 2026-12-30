/* Analyse syntaxique : tokens -> AST, avec résolution des variables
 * et repli des constantes. */
#include "../include/minilang.h"

typedef struct {
    const char *name;
    int slot;
    int depth;
} Local;

typedef struct {
    Local *locals;
    int count, cap;
    int depth;
    int nslots;
    int is_main;
} Scope;

static Scope *scope;

/* Variables de premier niveau du programme principal, visibles des fonctions */
static struct { const char *name; int slot; } *globals;
static int global_count, global_cap;
static int *global_buckets;          /* index + 1, 0 = libre */
static int bucket_count;

static Node *statement(void);
static Node *expression(void);

static unsigned hash(const char *s) {
    unsigned h = 2166136261u;
    while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
    return h;
}

static int global_index(const char *name) {
    if (!bucket_count) return -1;
    for (unsigned i = hash(name); ; i++) {
        int k = global_buckets[i % bucket_count];
        if (!k) return -1;
        if (strcmp(globals[k - 1].name, name) == 0) return k - 1;
    }
}

static void bucket_insert(int index) {
    unsigned i = hash(globals[index].name);
    while (global_buckets[i % bucket_count]) i++;
    global_buckets[i % bucket_count] = index + 1;
}

static void add_global(const char *name, int slot) {
    if (global_index(name) >= 0) return;
    if (global_count == global_cap) {
        global_cap = global_cap ? global_cap * 2 : 64;
        globals = realloc(globals, global_cap * sizeof(*globals));
    }
    globals[global_count].name = name;
    globals[global_count].slot = slot;
    global_count++;
    if (global_count * 2 >= bucket_count) {
        bucket_count = bucket_count ? bucket_count * 2 : 128;
        free(global_buckets);
        global_buckets = calloc(bucket_count, sizeof(int));
        for (int i = 0; i < global_count; i++) bucket_insert(i);
    } else {
        bucket_insert(global_count - 1);
    }
}

int global_slot(const char *name) {
    int i = global_index(name);
    return i < 0 ? -1 : globals[i].slot;
}

void parser_cleanup(void) {
    free(globals);
    free(global_buckets);
    globals = NULL;
    global_buckets = NULL;
    global_count = global_cap = bucket_count = 0;
    /* non NULL seulement si une erreur de syntaxe a interrompu l'analyse */
    for (Scope *s = scope; s; s = NULL) free(s->locals);
    scope = NULL;
}

/* ---------- utilitaires ---------- */

static Token *peek(void) { return &TOK(current_token); }
static int at(TokenType t) { return peek()->type == t; }
static int accept(TokenType t) {
    if (!at(t)) return 0;
    current_token++;
    return 1;
}

static __attribute__((noreturn)) void syntax_error(const char *message) {
    print_error(message, peek()->line);
    exit(1);
}

static void expect(TokenType t, const char *message) {
    if (!accept(t)) syntax_error(message);
}

static Node *node(NodeKind kind) {
    Node *n = ast_alloc(sizeof(Node));
    n->kind = kind;
    n->line = peek()->line;
    n->slot = -1;
    return n;
}

static void push(Node ***list, int *count, int *cap, Node *n) {
    if (*count == *cap) {
        int next = *cap ? *cap * 2 : 4;
        Node **bigger = ast_alloc(next * sizeof(Node *));
        if (*count) memcpy(bigger, *list, *count * sizeof(Node *));
        *list = bigger;
        *cap = next;
    }
    (*list)[(*count)++] = n;
}

/* ---------- variables ---------- */

static int lookup(const char *name) {
    for (int i = scope->count - 1; i >= 0; i--)
        if (strcmp(scope->locals[i].name, name) == 0) return scope->locals[i].slot;
    return -1;
}

static int declare(const char *name, int *redeclared) {
    for (int i = scope->count - 1; i >= 0 && scope->locals[i].depth == scope->depth; i--) {
        if (strcmp(scope->locals[i].name, name) == 0) {
            if (redeclared) *redeclared = 1;
            return scope->locals[i].slot;
        }
    }
    if (scope->count == scope->cap) {
        scope->cap = scope->cap ? scope->cap * 2 : 16;
        scope->locals = realloc(scope->locals, scope->cap * sizeof(Local));
    }
    Local *l = &scope->locals[scope->count++];
    l->name = name;
    l->slot = scope->nslots++;
    l->depth = scope->depth;
    if (scope->is_main && scope->depth == 0) add_global(name, l->slot);
    return l->slot;
}

static void open_block(void) { scope->depth++; }

static void close_block(void) {
    while (scope->count && scope->locals[scope->count - 1].depth == scope->depth) scope->count--;
    scope->depth--;
}

static Node *variable(NodeKind kind, const char *name) {
    Node *n = node(kind);
    n->name = ast_strdup(name);
    n->slot = lookup(name);
    return n;
}

/* ---------- constantes ---------- */

static Node *literal(VarType type) {
    Node *n = node(N_LIT);
    n->lit.type = type;
    return n;
}

static int is_number(Node *n) {
    return n->kind == N_LIT && (n->lit.type == VAR_INT || n->lit.type == VAR_FLOAT);
}

/* Calcule à l'analyse les opérations entre nombres littéraux */
static Node *fold(Node *n) {
    if (!is_number(n->a) || !is_number(n->b)) return n;
    ExprResult l = n->a->lit, r = n->b->lit;
    if ((n->op == TOKEN_DIV || n->op == TOKEN_MOD) &&
        (r.type == VAR_INT ? r.value.int_val == 0 : r.value.float_val == 0)) return n;
    if (n->op == TOKEN_MOD && (l.type == VAR_FLOAT || r.type == VAR_FLOAT)) return n;
    Node *out = literal(VAR_INT);
    out->line = n->line;
    if (l.type == VAR_INT && r.type == VAR_INT) {
        unsigned a = l.value.int_val, b = r.value.int_val;
        int sa = l.value.int_val, sb = r.value.int_val, v;
        switch (n->op) {
            case TOKEN_PLUS:  v = (int)(a + b); break;
            case TOKEN_MINUS: v = (int)(a - b); break;
            case TOKEN_MULT:  v = (int)(a * b); break;
            case TOKEN_DIV:   v = sb == -1 ? (int)(0u - a) : sa / sb; break;
            case TOKEN_MOD:   v = sb == -1 ? 0 : sa % sb; break;
            case TOKEN_EQ:    v = sa == sb; break;
            case TOKEN_NEQ:   v = sa != sb; break;
            case TOKEN_LT:    v = sa < sb; break;
            case TOKEN_GT:    v = sa > sb; break;
            case TOKEN_LTE:   v = sa <= sb; break;
            case TOKEN_GTE:   v = sa >= sb; break;
            case TOKEN_BAND:  v = (int)(a & b); break;
            case TOKEN_BOR:   v = (int)(a | b); break;
            case TOKEN_BXOR:  v = (int)(a ^ b); break;
            case TOKEN_SHL:   if (sb < 0 || sb > 31) return n; v = (int)(a << sb); break;
            case TOKEN_SHR:   if (sb < 0 || sb > 31) return n; v = sa >> sb; break;
            default: return n;
        }
        out->lit.value.int_val = v;
    } else {
        float a = l.type == VAR_FLOAT ? l.value.float_val : (float)l.value.int_val;
        float b = r.type == VAR_FLOAT ? r.value.float_val : (float)r.value.int_val;
        switch (n->op) {
            case TOKEN_PLUS:  out->lit.type = VAR_FLOAT; out->lit.value.float_val = a + b; break;
            case TOKEN_MINUS: out->lit.type = VAR_FLOAT; out->lit.value.float_val = a - b; break;
            case TOKEN_MULT:  out->lit.type = VAR_FLOAT; out->lit.value.float_val = a * b; break;
            case TOKEN_DIV:   out->lit.type = VAR_FLOAT; out->lit.value.float_val = a / b; break;
            case TOKEN_EQ:    out->lit.value.int_val = a == b; break;
            case TOKEN_NEQ:   out->lit.value.int_val = a != b; break;
            case TOKEN_LT:    out->lit.value.int_val = a < b; break;
            case TOKEN_GT:    out->lit.value.int_val = a > b; break;
            case TOKEN_LTE:   out->lit.value.int_val = a <= b; break;
            case TOKEN_GTE:   out->lit.value.int_val = a >= b; break;
            default: return n;
        }
    }
    return out;
}

static Node *binary(NodeKind kind, int op, int line, Node *a, Node *b) {
    Node *n = node(kind);
    n->op = op;
    n->line = line;
    n->a = a;
    n->b = b;
    return kind == N_BIN ? fold(n) : n;
}

/* ---------- expressions ---------- */

static void arguments(Node *n) {
    int cap = 0;
    expect(TOKEN_LPAREN, "'(' attendu");
    while (!accept(TOKEN_RPAREN)) {
        push(&n->list, &n->count, &cap, expression());
        if (!accept(TOKEN_COMMA) && !at(TOKEN_RPAREN)) syntax_error("')' attendu");
    }
    n->line = TOK(current_token - 1).line;
}

static Node *input_expr(void) {
    Node *n = node(N_INPUT);
    expect(TOKEN_LPAREN, "'(' attendu après input");
    if (at(TOKEN_STRING)) n->name = ast_strdup(TOK(current_token++).value);
    expect(TOKEN_RPAREN, "')' attendu");
    return n;
}

static Node *primary(void) {
    Token t = *peek();
    current_token++;
    switch (t.type) {
        case TOKEN_NUMBER: {
            int is_float = strchr(t.value, '.') != NULL;
            Node *n = literal(is_float ? VAR_FLOAT : VAR_INT);
            if (is_float) n->lit.value.float_val = atof(t.value);
            else if (t.value[0] == '0' && t.value[1] && strchr("xXbB", t.value[1])) {
                int base = (t.value[1] == 'x' || t.value[1] == 'X') ? 16 : 2;
                char *end;
                unsigned long long v = strtoull(t.value + 2, &end, base);
                if (end == t.value + 2 || *end || v > 0xFFFFFFFFull) {
                    current_token--;
                    syntax_error("Nombre hexadécimal ou binaire invalide");
                }
                n->lit.value.int_val = (int)(unsigned)v;
            } else n->lit.value.int_val = atoi(t.value);
            return n;
        }
        case TOKEN_STRING: {
            Node *n = literal(VAR_STRING);
            n->lit.value.str_val = ast_strdup(t.value);
            return n;
        }
        case TOKEN_TRUE:
        case TOKEN_FALSE: {
            Node *n = literal(VAR_BOOL);
            n->lit.value.int_val = t.type == TOKEN_TRUE;
            return n;
        }
        case TOKEN_INPUT:
            return input_expr();
        case TOKEN_LPAREN: {
            Node *n = expression();
            expect(TOKEN_RPAREN, "')' attendu");
            return n;
        }
        case TOKEN_IDENTIFIER: {
            if (at(TOKEN_LPAREN)) {
                Node *n = node(N_CALL);
                n->name = ast_strdup(t.value);
                arguments(n);
                return n;
            }
            Node *n = variable(N_VAR, t.value);
            if (accept(TOKEN_LBRACKET)) {
                n->kind = N_INDEX;
                n->a = expression();
                expect(TOKEN_RBRACKET, "']' attendu");
                n->line = peek()->line;
            }
            return n;
        }
        default:
            current_token--;
            syntax_error("Expression attendue");
    }
}

static Node *postfix(void) {
    Node *n = primary();
    while (at(TOKEN_DOT)) {
        current_token++;
        const char *method = peek()->value;
        if (accept(TOKEN_IDENTIFIER) && strcmp(method, "length") == 0) {
            Node *len = node(N_LENGTH);
            len->a = n;
            n = len;
        } else if (strcmp(method, "substring") == 0) {
            Node *sub = node(N_SUBSTR);
            sub->a = n;
            expect(TOKEN_LPAREN, "'(' attendu après substring");
            sub->b = expression();
            expect(TOKEN_COMMA, "',' attendu dans substring");
            sub->c = expression();
            expect(TOKEN_RPAREN, "')' attendu");
            n = sub;
        } else {
            syntax_error("Méthode inconnue");
        }
    }
    return n;
}

static Node *unary(void) {
    stack_check(peek()->line);
    if (at(TOKEN_BNOT)) {
        current_token++;
        Node *a = unary();
        if (a->kind == N_LIT && a->lit.type == VAR_INT) {
            a->lit.value.int_val = ~a->lit.value.int_val;
            return a;
        }
        Node *n = node(N_BNOT);
        n->a = a;
        return n;
    }
    if (at(TOKEN_NOT) || at(TOKEN_MINUS)) {
        int op = peek()->type;
        current_token++;
        Node *a = unary();
        if (op == TOKEN_MINUS && is_number(a)) {
            if (a->lit.type == VAR_INT) a->lit.value.int_val = (int)(0u - (unsigned)a->lit.value.int_val);
            else a->lit.value.float_val = -a->lit.value.float_val;
            return a;
        }
        Node *n = node(op == TOKEN_NOT ? N_NOT : N_NEG);
        n->a = a;
        return n;
    }
    return postfix();
}

static Node *term(void) {
    Node *n = unary();
    while (at(TOKEN_MULT) || at(TOKEN_DIV) || at(TOKEN_MOD)) {
        int op = peek()->type;
        current_token++;
        Node *b = unary();
        n = binary(N_BIN, op, TOK(current_token - 1).line, n, b);
    }
    return n;
}

static Node *sum(void) {
    Node *n = term();
    while (at(TOKEN_PLUS) || at(TOKEN_MINUS)) {
        int op = peek()->type;
        current_token++;
        Node *b = term();
        n = binary(N_BIN, op, TOK(current_token - 1).line, n, b);
    }
    return n;
}

/* Priorités du C, de la plus forte à la plus faible :
 * + -  >  << >>  >  < <= > >=  >  == !=  >  &  >  ^  >  |  >  &&  >  || */
static int is_shift(TokenType t)      { return t == TOKEN_SHL || t == TOKEN_SHR; }
static int is_relational(TokenType t) { return t >= TOKEN_LT && t <= TOKEN_GTE; }
static int is_equality(TokenType t)   { return t == TOKEN_EQ || t == TOKEN_NEQ; }
static int is_bit_and(TokenType t)    { return t == TOKEN_BAND; }
static int is_bit_xor(TokenType t)    { return t == TOKEN_BXOR; }
static int is_bit_or(TokenType t)     { return t == TOKEN_BOR; }
static int is_logic_and(TokenType t)  { return t == TOKEN_AND; }
static int is_logic_or(TokenType t)   { return t == TOKEN_OR; }

/* un niveau de priorité : opérateurs associatifs à gauche */
static Node *level(NodeKind kind, int (*matches)(TokenType), Node *(*next)(void)) {
    Node *n = next();
    while (matches(peek()->type)) {
        int op = peek()->type, line = peek()->line;
        current_token++;
        Node *b = next();
        n = binary(kind, op, line, n, b);
    }
    return n;
}

static Node *shift(void)      { return level(N_BIN, is_shift, sum); }
static Node *relational(void) { return level(N_BIN, is_relational, shift); }
static Node *equality(void)   { return level(N_BIN, is_equality, relational); }
static Node *bit_and(void)    { return level(N_BIN, is_bit_and, equality); }
static Node *bit_xor(void)    { return level(N_BIN, is_bit_xor, bit_and); }
static Node *bit_or(void)     { return level(N_BIN, is_bit_or, bit_xor); }
static Node *logic_and(void)  { return level(N_LOGIC, is_logic_and, bit_or); }

static Node *expression(void) {
    stack_check(peek()->line);
    return level(N_LOGIC, is_logic_or, logic_and);
}

/* ---------- instructions ---------- */

static Node *block(void) {
    Node *n = node(N_BLOCK);
    int cap = 0;
    expect(TOKEN_LBRACE, "'{' attendu");
    open_block();
    while (!accept(TOKEN_RBRACE)) {
        if (at(TOKEN_EOF)) syntax_error("'}' attendu");
        Node *s = statement();
        if (s) push(&n->list, &n->count, &cap, s);
    }
    close_block();
    return n;
}

static Node *body(void) {
    if (at(TOKEN_LBRACE)) return block();
    Node *s = statement();
    return s ? s : node(N_BLOCK);
}

static int type_of(TokenType t) {
    switch (t) {
        case TOKEN_INT: return VAR_INT;
        case TOKEN_FLOAT: return VAR_FLOAT;
        case TOKEN_STR: return VAR_STRING;
        case TOKEN_BOOL: return VAR_BOOL;
        case TOKEN_VOID: return VAR_VOID;
        default: return -1;
    }
}

static Node *function(void) {
    Node *n = node(N_FUNCDEF);
    current_token++;                      /* 'func' */
    Function *f = ast_alloc(sizeof(Function));

    int type = type_of(peek()->type);
    if (type >= 0) current_token++;
    f->return_type = type < 0 ? VAR_VOID : type;
    if (accept(TOKEN_LBRACKET)) {
        expect(TOKEN_RBRACKET, "']' attendu pour type de retour tableau");
        f->is_array_return = 1;
    }
    if (!at(TOKEN_IDENTIFIER)) syntax_error("Nom de fonction attendu");
    f->name = ast_strdup(TOK(current_token++).value);
    expect(TOKEN_LPAREN, "'(' attendu après le nom de fonction");

    Scope local = {0};
    Scope *outer = scope;
    scope = &local;

    Param **tail = &f->params;
    while (!accept(TOKEN_RPAREN)) {
        int ptype = type_of(peek()->type);
        if (ptype < 0 || ptype == VAR_VOID) syntax_error("Type de paramètre attendu");
        current_token++;
        if (!at(TOKEN_IDENTIFIER)) syntax_error("Nom de paramètre attendu");
        Param *p = ast_alloc(sizeof(Param));
        p->name = ast_strdup(TOK(current_token++).value);
        p->type = ptype;
        if (accept(TOKEN_LBRACKET)) {
            expect(TOKEN_RBRACKET, "']' attendu pour tableau en paramètre");
            p->is_array = 1;
        }
        /* chaque paramètre a sa case, dans l'ordre */
        int slot = declare(p->name, NULL);
        if (slot != f->param_count) syntax_error("Paramètre en double");
        *tail = p;
        tail = &p->next;
        f->param_count++;
        accept(TOKEN_COMMA);
    }

    if (!at(TOKEN_LBRACE)) syntax_error("'{' attendu pour le corps de fonction");
    f->body = block();
    f->nlocals = local.nslots;
    free(local.locals);
    scope = outer;
    n->func = f;
    return n;
}

static Node *declaration(void) {
    int line = peek()->line;
    VarType type = type_of(TOK(current_token++).type);
    int from = 0;
    if (accept(TOKEN_LBRACKET)) {
        expect(TOKEN_RBRACKET, "']' attendu pour type tableau");
        from = 1;
    }
    if (!at(TOKEN_IDENTIFIER)) syntax_error("Nom de variable attendu");
    const char *name = ast_strdup(TOK(current_token++).value);

    Node *n = node(from ? N_DECL_FROM : N_DECL);
    n->line = line;
    n->type = type;
    n->name = (char *)name;
    if (from) {
        expect(TOKEN_ASSIGN, "= attendu pour affecter le tableau");
        n->a = expression();
        n->slot = declare(name, &n->redeclared);
    } else if (accept(TOKEN_LBRACKET)) {
        n->kind = N_DECL_ARRAY;
        n->a = expression();
        expect(TOKEN_RBRACKET, "']' attendu");
        if (at(TOKEN_LBRACKET)) syntax_error("Tableaux multidimensionnels non supportes");
        n->slot = declare(name, &n->redeclared);
    } else {
        /* déclarée avant l'initialisation : 'int x = x + 1' lit le nouveau x */
        n->slot = declare(name, &n->redeclared);
        if (accept(TOKEN_ASSIGN)) n->a = expression();
    }
    accept(TOKEN_SEMICOLON);
    return n;
}

static int is_assign(TokenType t) {
    return t == TOKEN_ASSIGN || (t >= TOKEN_PLUS_ASSIGN && t <= TOKEN_DIV_ASSIGN) ||
           (t >= TOKEN_AND_ASSIGN && t <= TOKEN_SHR_ASSIGN);
}

/* affectation ou expression seule */
static Node *simple(void) {
    if (at(TOKEN_IDENTIFIER) && is_assign(TOK(current_token + 1).type)) {
        int line = peek()->line;
        const char *name = TOK(current_token++).value;
        Node *n = variable(N_ASSIGN, name);
        n->line = line;
        n->op = TOK(current_token++).type;
        n->a = expression();
        /* 'a = b = c' : la suite est ignorée, comme en 3.x */
        while (accept(TOKEN_ASSIGN)) expression();
        return n;
    }
    Node *e = expression();
    if (e->kind == N_INDEX && is_assign(peek()->type)) {
        e->kind = N_ASSIGN_INDEX;
        e->op = TOK(current_token++).type;
        e->b = expression();
        return e;
    }
    Node *n = node(N_EXPR);
    n->line = e->line;
    n->a = e;
    return n;
}

static Node *condition(const char *message) {
    expect(TOKEN_LPAREN, message);
    Node *c = expression();
    expect(TOKEN_RPAREN, "')' attendu");
    return c;
}

/* Renvoie NULL quand il n'y a rien à exécuter */
static Node *statement(void) {
    stack_check(peek()->line);
    Node *n;
    switch (peek()->type) {
        case TOKEN_SEMICOLON:
            current_token++;
            return NULL;
        case TOKEN_LBRACE:
            return block();
        case TOKEN_INT:
        case TOKEN_FLOAT:
        case TOKEN_STR:
        case TOKEN_BOOL:
            return declaration();
        case TOKEN_FUNC:
            return function();
        case TOKEN_IMPORT:
            n = node(N_IMPORT);
            current_token++;
            if (!at(TOKEN_STRING) && !isalpha((unsigned char)peek()->value[0]))
                syntax_error("Nom de module ou chemin attendu apres import");
            n->name = ast_strdup(TOK(current_token++).value);
            accept(TOKEN_SEMICOLON);
            return n;
        case TOKEN_RETURN:
            n = node(N_RETURN);
            current_token++;
            if (!at(TOKEN_SEMICOLON) && !at(TOKEN_RBRACE)) n->a = expression();
            accept(TOKEN_SEMICOLON);
            return n;
        case TOKEN_BREAK:
        case TOKEN_CONTINUE:
            n = node(at(TOKEN_BREAK) ? N_BREAK : N_CONTINUE);
            current_token++;
            accept(TOKEN_SEMICOLON);
            return n;
        case TOKEN_PRINT:
            n = node(N_PRINT);
            current_token++;
            n->a = condition("'(' attendu après print");
            accept(TOKEN_SEMICOLON);
            return n;
        case TOKEN_IF: {
            n = node(N_IF);
            current_token++;
            n->a = condition("'(' attendu après if");
            n->b = body();
            if (accept(TOKEN_ELSE)) n->c = body();
            /* branche morte : condition constante */
            if (n->a->kind == N_LIT && n->a->lit.type != VAR_STRING) {
                int yes = n->a->lit.type == VAR_FLOAT ? n->a->lit.value.float_val != 0
                                                      : n->a->lit.value.int_val != 0;
                return yes ? n->b : n->c;
            }
            return n;
        }
        case TOKEN_WHILE:
            n = node(N_WHILE);
            current_token++;
            n->a = condition("'(' attendu après while");
            n->b = body();
            return n;
        case TOKEN_FOR:
            n = node(N_FOR);
            current_token++;
            expect(TOKEN_LPAREN, "'(' attendu après for");
            open_block();
            n->a = statement();
            if (!at(TOKEN_SEMICOLON)) n->b = expression();
            expect(TOKEN_SEMICOLON, "';' attendu");
            if (!at(TOKEN_RPAREN)) n->c = simple();
            expect(TOKEN_RPAREN, "')' attendu");
            n->d = body();
            close_block();
            return n;
        default:
            n = simple();
            accept(TOKEN_SEMICOLON);
            return n;
    }
}

Node *parse_program(int *nslots) {
    static Scope main_scope;
    main_scope.is_main = 1;
    scope = &main_scope;
    Node *n = node(N_BLOCK);
    int cap = 0;
    while (!at(TOKEN_EOF)) {
        Node *s = statement();
        if (s) push(&n->list, &n->count, &cap, s);
    }
    *nslots = main_scope.nslots;
    free(main_scope.locals);
    memset(&main_scope, 0, sizeof(main_scope));
    scope = NULL;
    return n;
}

/* Un .ml importé n'exécute rien : seuls ses fonctions et imports comptent */
Node *parse_module(void) {
    Node *n = node(N_BLOCK);
    int cap = 0;
    while (!at(TOKEN_EOF)) {
        if (at(TOKEN_FUNC) || at(TOKEN_IMPORT)) push(&n->list, &n->count, &cap, statement());
        else current_token++;
    }
    return n;
}
