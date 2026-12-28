/* Table des fonctions (les Function vivent dans l'arène de l'AST) */
#include "../include/minilang.h"

typedef struct Entry {
    Function *func;
    struct Entry *next;
} Entry;

#define BUCKETS 256
static Entry *table[BUCKETS];

static unsigned bucket(const char *s) {
    unsigned h = 2166136261u;
    while (*s) h = (h ^ (unsigned char)*s++) * 16777619u;
    return h % BUCKETS;
}

/* la dernière définition masque les précédentes */
void add_function(Function *func) {
    Entry *e = ast_alloc(sizeof(Entry));
    e->func = func;
    unsigned b = bucket(func->name);
    e->next = table[b];
    table[b] = e;
}

Function *find_function(const char *name) {
    for (Entry *e = table[bucket(name)]; e; e = e->next)
        if (strcmp(e->func->name, name) == 0) return e->func;
    return NULL;
}

void free_functions(void) {
    memset(table, 0, sizeof(table));
}
