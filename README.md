# MiniLang v3.9.1

## 🔢 v3.9.0 - Opérations bit à bit

- Opérateurs `&` `|` `^` `~` `<<` `>>`
- Affectations `&=` `|=` `^=` `<<=` `>>=` (variables et éléments de `int[]`)
- Littéraux `0x2A` et `0b101010`
- Opérandes `int` ou `bool`, résultat `int` sur 32 bits ; `>>` garde le signe ; décalage de 0 à 31.

Depuis la v3.9.1, la priorité est celle du C, de la plus forte à la plus faible : `~ ! -`, `* / %`, `+ -`, `<< >>`, `< <= > >=`, `== !=`, `&`, `^`, `|`, `&&`, `||`.
Comme en C, `x & 1 == 0` se lit `x & (1 == 0)` : écrire `(x & 1) == 0`.

Modules natifs en C et `import nom;` : voir [docs/LIBRARIES.md](docs/LIBRARIES.md).

---

# 📦 MiniLang v3.6.0 - SYSTÈME D'IMPORTS

**Fonctionnalité Roadmap Majeure !**

---

## ⚡ v3.8.0 - AST

Le programme est analysé une seule fois en arbre syntaxique (`src/parser.c`), puis l'arbre est exécuté (`src/interp.c`). Optimisations : repli des constantes, branches `if` constantes supprimées, variables résolues à l'analyse, cache des fonctions, chemin rapide pour les entiers.

Mesures sur la machine de développement (3.7.1 → 3.8.0) : fib(27) 0,22 s → 0,07 s ; 3 M d'itérations 1,06 s → 0,23 s ; parcours de tableau 0,52 s → 0,13 s.

Changements de comportement :
- Une erreur de syntaxe arrête le programme avant toute exécution (code 1).
- `&&` et `||` sont court-circuités : l'opérande de droite n'est évalué que si nécessaire.
- Une fonction voit ses variables locales et les globales. Elle ne voit plus les variables locales de son appelant.
- Un `return` au premier niveau arrête le programme.

## ✨ NOUVELLE FONCTIONNALITÉ v3.6.0

### Système d'Imports de Fichiers

MiniLang peut maintenant **importer des bibliothèques** et du code externe !

```c
import "lib/math.ml";

int result = add(10, 20);
print(result);  // 30
```

---

## 🎯 SYNTAXE

### Import Simple

```c
import "lib/math.ml";

// Utiliser les fonctions importées
int sum = add(5, 3);
int product = mul(sum, 2);
```

### Imports Multiples

```c
import "lib/math.ml";
import "lib/string.ml";
import "lib/array.ml";

// Toutes les fonctions sont disponibles
int result = add(10, 20);
str repeated = repeat("Hello", 3);
```

---

## 📚 BIBLIOTHÈQUES INCLUSES

### lib/math.ml

Fonctions mathématiques :

```c
import "lib/math.ml";

int sum = add(10, 5);        // 15
int diff = sub(10, 5);       // 5
int prod = mul(10, 5);       // 50
int quot = div(10, 5);       // 2
int absolute = abs(-10);     // 10
int maximum = max(10, 5);    // 10
int minimum = min(10, 5);    // 5
int power = pow(2, 3);       // 8
```

### lib/string.ml

Manipulation de chaînes :

```c
import "lib/string.ml";

str repeated = repeat("Hi", 3);              // "HiHiHi"
bool starts = starts_with("Hello", "He");    // true
bool ends = ends_with("test.ml", ".ml");     // true
```

### lib/array.ml

Opérations sur tableaux :

```c
import "lib/array.ml";

int nums[5];
nums[0] = 10;
nums[1] = 20;
nums[2] = 30;
nums[3] = 40;
nums[4] = 50;

int total = sum_int(nums, 5);      // 150
int max_val = find_max(nums, 5);   // 50
int min_val = find_min(nums, 5);   // 10
```

---

## 📋 EXEMPLES COMPLETS

### Exemple 1 : Calculatrice avec Math

```c
import "lib/math.ml";

print("Calculatrice:");

int a = 15;
int b = 7;

print("Addition:");
print(add(a, b));      // 22

print("Soustraction:");
print(sub(a, b));      // 8

print("Multiplication:");
print(mul(a, b));      // 105

print("Maximum:");
print(max(a, b));      // 15

print("2^8:");
print(pow(2, 8));      // 256
```

### Exemple 2 : Statistiques sur Tableau

```c
import "lib/array.ml";
import "lib/math.ml";

int scores[5];
scores[0] = 85;
scores[1] = 92;
scores[2] = 78;
scores[3] = 95;
scores[4] = 88;

print("Statistiques:");

int total = sum_int(scores, 5);
print("Total:");
print(total);  // 438

int moyenne = div(total, 5);
print("Moyenne:");
print(moyenne);  // 87

int meilleur = find_max(scores, 5);
print("Meilleur:");
print(meilleur);  // 95

int pire = find_min(scores, 5);
print("Pire:");
print(pire);  // 78
```

### Exemple 3 : Programme Complet

```c
import "lib/math.ml";
import "lib/array.ml";

print("=== Programme de statistiques ===");

// Créer des données
int data[10];
for (int i = 0; i < 10; i += 1) {
    data[i] = mul(i, i);
}

// Calculer statistiques
int total = sum_int(data, 10);
int max_val = find_max(data, 10);
int min_val = find_min(data, 10);

print("Somme:");
print(total);

print("Maximum:");
print(max_val);

print("Minimum:");
print(min_val);
```

---

## 🔧 FONCTIONNEMENT

### Gestion des Imports

- ✅ Protection contre imports circulaires
- ✅ Import multiple du même fichier ignoré
- ✅ Fichiers inexistants détectés
- ✅ Tokens conservés en mémoire
- ✅ Fonctions disponibles immédiatement

### Architecture

```
Programme principal
    ↓
import "lib/math.ml"
    ↓
Tokens conservés → Fonctions enregistrées
    ↓
Appel add(10, 20)
    ↓
Restauration tokens source → Exécution
```

---

## 🛡️ SÉCURITÉ

### Protection Imports Circulaires

```c
// fichier_a.ml
import "fichier_b.ml";

// fichier_b.ml
import "fichier_a.ml";  // Ignoré automatiquement
```

### Gestion Erreurs

```c
import "inexistant.ml";
// Erreur: Impossible d'ouvrir le fichier
// Le programme continue
```

---

## 🧪 TESTS VALIDÉS

7 nouveaux tests créés :

- ✅ test_import_01.ml - Import math
- ✅ test_import_02.ml - Import string  
- ✅ test_import_03.ml - Import array
- ✅ test_import_04.ml - Imports multiples
- ✅ test_import_05.ml - Import circulaire
- ✅ test_import_06.ml - Import inexistant
- ✅ test_import_07.ml - Double import

**TOTAL : 105 tests** (98 précédents + 7 nouveaux)

---

## 📊 COMPARAISON

### ❌ Avant v3.6.0

```c
// Impossible d'importer !
// Toutes les fonctions dans un seul fichier
func int add(int a, int b) { ... }
func int sub(int a, int b) { ... }
// ... des centaines de lignes
```

### ✅ Avec v3.6.0

```c
// Fichier principal propre
import "lib/math.ml";

int result = add(10, 20);
```

```c
// lib/math.ml - Réutilisable
func int add(int a, int b) {
    return a + b;
}
```

---

## 🎯 CAS D'USAGE

### 1. Bibliothèques Réutilisables

Créer des bibliothèques de fonctions communes :
- Mathématiques
- Manipulation de chaînes
- Opérations sur tableaux
- Utilitaires

### 2. Organisation de Code

Séparer le code en modules logiques :

```
projet/
├── main.ml
├── lib/
│   ├── math.ml
│   ├── string.ml
│   └── array.ml
```

### 3. Collaboration

Partager des bibliothèques entre projets :

```c
// projet_a/main.ml
import "../shared/utils.ml";

// projet_b/main.ml
import "../shared/utils.ml";
```

---

## ⚙️ FONCTIONNALITÉS COMPLÈTES v3.6.0

**Types** :
- int, float, str, bool, void
- Tableaux : int[], float[], str[]
- Tableaux en retour de fonction

**Imports** ⭐ :
- Syntaxe `import "fichier.ml"`
- Protection imports circulaires
- Conservation tokens en mémoire
- Erreurs claires

**Fonctions** :
- Paramètres multiples
- Récursivité
- Tableaux en paramètres
- Tableaux en retour
- Scopes isolés

**Sécurité** :
- Validation stricte types
- Protection débordements
- Messages d'erreur clairs
- 0 warnings compilation

---

## 🚀 INSTALLATION

```bash
make
./minilang --version  # v3.6.0
```

### Créer votre bibliothèque

```c
// lib/ma_lib.ml
func int ma_fonction(int x) {
    return x * 2;
}
```

```c
// main.ml
import "lib/ma_lib.ml";

int result = ma_fonction(21);
print(result);  // 42
```

---

## 📈 ÉVOLUTION

| Version | Fonctionnalité |
|---------|----------------|
| v3.5.1 | 4 bugs corrigés |
| v3.5.0 | Tableaux en retour |
| **v3.6.0** | **Système d'imports** ⭐ |

**TOTAL : 20 versions, 19 bugs corrigés, 105 tests !**

---

## 🎯 ROADMAP

✅ Tableaux en retour de fonction
✅ Système d'imports ← **FAIT v3.6.0 !**

**Prochaines étapes** :
- 🔄 Structures (struct)
- 🔄 Tableaux dynamiques
- 🔄 Fonctions natives étendues
- 🔄 Modules système

---

**MiniLang v3.6.0 - Code Modulaire et Réutilisable !** 🎉📦

**Développement complet avec débogage approfondi - 100% fonctionnel !** 🛡️
