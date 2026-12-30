/* Arbre syntaxique : le source est analysé une seule fois */
#ifndef MINILANG_AST_H
#define MINILANG_AST_H

typedef enum {
    /* expressions */
    N_LIT, N_VAR, N_INDEX, N_CALL, N_NOT, N_NEG, N_BNOT, N_BIN, N_LOGIC,
    N_LENGTH, N_SUBSTR, N_INPUT,
    /* instructions */
    N_BLOCK, N_PRINT, N_EXPR, N_DECL, N_DECL_ARRAY, N_DECL_FROM,
    N_ASSIGN, N_ASSIGN_INDEX, N_IF, N_WHILE, N_FOR, N_RETURN,
    N_BREAK, N_CONTINUE, N_FUNCDEF, N_IMPORT
} NodeKind;

struct Node {
    NodeKind kind;
    int op;                /* TokenType de l'opérateur */
    int line;
    int slot;              /* case dans le cadre courant, -1 : globale (par nom) */
    VarType type;          /* type déclaré */
    int redeclared;        /* même nom déjà déclaré dans ce bloc */
    ExprResult lit;        /* valeur constante */
    char *name;            /* variable, fonction, module ou message d'input */
    struct Node *a, *b, *c, *d;
    struct Node **list;    /* bloc ou arguments */
    int count;
    Function *func;        /* définition (N_FUNCDEF) ou cache (N_CALL) */
    unsigned generation;   /* validité du cache */
    Variable *global;      /* cache d'une variable globale */
};

/* Tout l'arbre vit dans une arène libérée en une fois */
void *ast_alloc(size_t size);
char *ast_strdup(const char *s);
void ast_free_all(void);

/* parser.c : analyse les tokens courants */
Node *parse_program(int *nslots);
Node *parse_module(void);
Variable *find_global(const char *name);

/* interp.c */
void run_program(Node *program, int nslots);
void run_cleanup(void);

#endif
