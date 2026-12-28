#include "../include/minilang.h"

typedef union Chunk {
    union Chunk *next;
    long double align;
} Chunk;

static Chunk *arena = NULL;

void *ast_alloc(size_t size) {
    Chunk *c = calloc(1, sizeof(Chunk) + size);
    if (!c) {
        fprintf(stderr, "Erreur: mémoire insuffisante\n");
        exit(1);
    }
    c->next = arena;
    arena = c;
    return c + 1;
}

char *ast_strdup(const char *s) {
    return strcpy(ast_alloc(strlen(s) + 1), s);
}

void ast_free_all(void) {
    while (arena) {
        Chunk *next = arena->next;
        free(arena);
        arena = next;
    }
}
