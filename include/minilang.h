#ifndef MINILANG_H
#define MINILANG_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include "version.h"
#include "minilang_api.h"

// ============================================================================
// TYPES ET STRUCTURES
// ============================================================================

// Types de tokens
typedef enum {
    TOKEN_INT, TOKEN_FLOAT, TOKEN_STR, TOKEN_VOID, TOKEN_BOOL,
    TOKEN_IDENTIFIER, TOKEN_NUMBER, TOKEN_STRING,
    TOKEN_ASSIGN, TOKEN_PRINT, TOKEN_INPUT, TOKEN_LPAREN, TOKEN_RPAREN,
    TOKEN_SEMICOLON, TOKEN_EOF, TOKEN_COMMA, TOKEN_DOT,
    TOKEN_PLUS, TOKEN_MINUS, TOKEN_MULT, TOKEN_DIV, TOKEN_MOD,
    TOKEN_PLUS_ASSIGN, TOKEN_MINUS_ASSIGN, TOKEN_MULT_ASSIGN, TOKEN_DIV_ASSIGN,
    TOKEN_EQ, TOKEN_NEQ, TOKEN_LT, TOKEN_GT, TOKEN_LTE, TOKEN_GTE,
    TOKEN_AND, TOKEN_OR, TOKEN_NOT,
    TOKEN_IF, TOKEN_ELSE, TOKEN_WHILE, TOKEN_FOR,
    TOKEN_LBRACE, TOKEN_RBRACE, TOKEN_LBRACKET, TOKEN_RBRACKET,
    TOKEN_FUNC, TOKEN_RETURN, TOKEN_BREAK, TOKEN_CONTINUE,
    TOKEN_TRUE, TOKEN_FALSE,
    TOKEN_CONCAT, TOKEN_IMPORT,
    TOKEN_BAND, TOKEN_BOR, TOKEN_BXOR, TOKEN_BNOT, TOKEN_SHL, TOKEN_SHR,
    TOKEN_AND_ASSIGN, TOKEN_OR_ASSIGN, TOKEN_XOR_ASSIGN,
    TOKEN_SHL_ASSIGN, TOKEN_SHR_ASSIGN
} TokenType;

// Types de variables
typedef enum {
    VAR_INT, VAR_FLOAT, VAR_STRING, VAR_ARRAY, VAR_VOID, VAR_BOOL
} VarType;

// Structure d'un token
typedef struct {
    TokenType type;
    char *value;
    int line;
} Token;

// Structure pour les tableaux
typedef struct {
    int size;
    VarType elem_type;
    int *int_array;
    float *float_array;
    char **str_array;  // Nouveau : tableaux de chaînes
    int *refs;         // Compteur de références (partagé)
} Array;

// Structure d'une variable
typedef struct Variable {
    char *name;
    VarType type;
    union {
        int int_val;
        float float_val;
        char *str_val;
        Array array_val;
    } value;
    struct Variable *next;
} Variable;

// Structure pour les résultats d'expressions
typedef struct {
    VarType type;
    int is_array;  // Indique si c'est un tableau
    union {
        int int_val;
        float float_val;
        char *str_val;
        Array array_val;  // Pour retourner un tableau
    } value;
} ExprResult;

// Structure pour les paramètres de fonction
typedef struct Param {
    char *name;
    VarType type;
    int is_array;  // Nouveau : indique si c'est un tableau
    struct Param *next;
} Param;

typedef struct Node Node;

// Structure pour les fonctions
typedef struct Function {
    char *name;
    VarType return_type;
    int is_array_return;
    Param *params;
    int param_count;
    Node *body;
    int nlocals;               // cases du cadre d'appel
    ml_cfunc native;           // non NULL : fonction d'un module .so
    ml_type native_return;
    ml_type native_params[ML_MAX_ARGS];
} Function;

// Structure pour les valeurs de retour
typedef struct {
    bool has_return;
    ExprResult value;
} ReturnValue;

// Liste des fichiers importés (pour éviter imports circulaires)
typedef struct ImportedFile {
    char *filepath;
    void *handle;       // module natif (dlopen), NULL pour un .ml
    struct ImportedFile *next;
} ImportedFile;

// ============================================================================
// VARIABLES GLOBALES
// ============================================================================

extern Function *current_function;  // Fonction en cours d'exécution
extern Token *tokens;
extern int token_count;
extern int current_token;
extern ReturnValue return_value;
extern ImportedFile *imported_files;  // Fichiers déjà importés

// ============================================================================
// PROTOTYPES - LEXER
// ============================================================================

void lexer(const char *source);
void free_tokens();

// ============================================================================
// PROTOTYPES - INTERPRÉTEUR
// ============================================================================

void process_import(const char *spec, int line);
char *concat_strings(const char *s1, const char *s2);
bool is_true(ExprResult result);

void add_function(Function *func);
Function *find_function(const char *name);
void free_functions(void);

int global_slot(const char *name);
void parser_cleanup(void);

// ============================================================================
// PROTOTYPES - UTILS
// ============================================================================

void print_error(const char *message, int line);
char *read_file(const char *path);

// ============================================================================
// MÉMOIRE
// ============================================================================
// Toute chaîne ou tableau porté par un ExprResult est un emprunt à la pile de
// temporaires, libérée à la fin de l'instruction. Qui conserve la valeur la
// copie (strdup) ou la retient (array_retain).

#define MAX_ARRAY_SIZE 10000000

static inline Token *tok_at(int i) { return &tokens[i < token_count ? i : token_count - 1]; }
#define TOK(i) (*tok_at(i))

Array array_new(int size, VarType elem_type);
void array_retain(Array a);
void array_release(Array a);
char *tmp_str(char *s);      // prend possession de s
void tmp_array(Array a);     // prend possession d'une référence
int tmp_mark(void);
void tmp_release(int mark);
void clear_return_value(void);
void cleanup(void);
void stack_init(void);
void stack_check(int line);

// Imports et modules natifs (native.c)
extern char current_dir[];
char *resolve_import(const char *spec);
void set_current_dir(const char *file);
void print_search_paths(void);
void *load_native(const char *path);
void unload_native(void *handle);
ExprResult call_native(Function *func, const ExprResult *args, int argc, int line);

#include "ast.h"

#endif // MINILANG_H
