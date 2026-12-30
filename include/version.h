#ifndef VERSION_H
#define VERSION_H

// Version de MiniLang
#define MINILANG_VERSION_MAJOR 3
#define MINILANG_VERSION_MINOR 8
#define MINILANG_VERSION_PATCH 0

#define MINILANG_VERSION "3.9.1"

// Date et heure de compilation
#define MINILANG_BUILD_DATE __DATE__
#define MINILANG_BUILD_TIME __TIME__

// Fonctionnalités de cette version
#define MINILANG_FEATURES \
    "  - Types: int, float, str, bool, void, tableaux\n" \
    "  - Opérateurs: arithmétiques, comparaison, logiques\n" \
    "  - Structures: if/else, while, for, break, continue\n" \
    "  - Fonctions avec paramètres et return\n" \
    "  - Procédures void (sans retour)\n" \
    "  - Type bool natif (true/false)\n" \
    "  - Concaténation de chaînes avec +\n" \
    "  - input() pour lire l'entrée utilisateur\n" \
    "  - Scopes isolés\n" \
    "  - Commentaires // et /* */"

// Historique des versions
#define MINILANG_CHANGELOG \
    "Historique:\n" \
    "  v3.9.1 - Priorité des opérateurs identique au C\n" \
    "  v3.9.0 - Opérateurs bit à bit, littéraux 0x et 0b\n" \
    "  v3.8.0 - AST : analyse unique, repli des constantes, variables résolues\n" \
    "  v3.7.1 - Module fenetre SDL2, temporaires des boucles\n" \
    "  v3.7.0 - Modules natifs C (.so), import nom, chemins de recherche\n" \
    "  v3.6.3 - Build gcc : LTO complet, PGO\n" \
    "  v3.6.2 - Mémoire : fuites et segfaults, LTO, PGO\n" \
    "  v3.6.0 - IMPORTS: import \"fichier.ml\"\n" \
    "  v3.5.1 - 4 bugs tableaux en retour\n" \
    "  v3.5.0 - Tableaux en retour\n" \
    "  v3.4.2 - 3 bugs (taille, 2D, +=)\n" \
    "  v3.4.1 - 2 bugs (type, .length)\n" \
    "  v3.4.0 - str[], .length, .substring\n" \
    "  v3.3.5 - Division/Modulo par zéro\n" \
    "  v3.3.4 - Validation stricte\n" \
    "  v3.3.3 - if/else if\n" \
    "  v3.3.0 - Opérateurs composés\n" \
    "  v3.2.0 - Bool natif\n" \
    "  v3.0.0 - Fonctions\n" \
    "  v1.0.0 - Initial"

// Prototypes
void print_version();
void print_help();

#endif // VERSION_H
