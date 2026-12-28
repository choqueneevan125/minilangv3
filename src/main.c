#include "../include/minilang.h"

// ============================================================================
// DÉFINITION DES VARIABLES GLOBALES
// ============================================================================

Function *current_function = NULL;  // Fonction en cours d'exécution
Token *tokens = NULL;
int token_count = 0;
int current_token = 0;
ReturnValue return_value = {false, {VAR_VOID, 0, {0}}};
ImportedFile *imported_files = NULL;  // Liste des fichiers importés
// ============================================================================
// FONCTION PRINCIPALE
// ============================================================================

int main(int argc, char *argv[]) {
    // Gestion des arguments
    if (argc < 2) {
        print_help();
        return 1;
    }
    
    // Option --version ou -v
    if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0) {
        print_version();
        return 0;
    }
    
    // Option --help ou -h
    if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_help();
        return 0;
    }
    
    if (strcmp(argv[1], "--paths") == 0) {
        print_search_paths();
        return 0;
    }

    char *source = read_file(argv[1]);
    if (source == NULL) {
        fprintf(stderr, "Erreur: impossible d'ouvrir le fichier %s\n", argv[1]);
        fprintf(stderr, "Utilisez 'minilang --help' pour plus d'informations\n");
        return 1;
    }

    atexit(cleanup);
    stack_init();
    set_current_dir(argv[1]);

    // Analyse complète avant exécution ; les tokens ne servent plus ensuite
    lexer(source);
    free(source);
    int nslots;
    Node *program = parse_program(&nslots);
    free_tokens();

    run_program(program, nslots);

    return 0;
}
