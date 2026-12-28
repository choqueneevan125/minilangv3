# Librairies MiniLang (v3.7.0)

Une librairie est soit un fichier `.ml`, soit un module natif `.so` écrit en C.

## Démarrage rapide

```bash
make && make install                 # installe dans ~/.local (PREFIX=... pour changer)
export PATH="$HOME/.local/bin:$PATH"
```

`hello.c` :

```c
#include <minilang_api.h>

static ml_value twice(ml_ctx *ctx, const ml_value *argv)
{
    (void)ctx;
    return ml_int(argv[0].as.i * 2);
}

ML_MODULE(m)
{
    ml_register(m, "twice", twice, "int(int)");
}
```

```bash
minilang-build hello.c --user        # -> ~/.minilang/lib/hello.so
```

`main.ml` :

```c
import hello;
print(twice(21));                    // 42
```

## Comment `import` trouve un fichier

`import nom;` cherche `nom.so` puis `nom.ml`, dossier par dossier :

1. le dossier du fichier qui contient l'`import`
2. les dossiers de `MINILANG_PATH` (séparés par `:`)
3. `~/.minilang/lib`
4. `<prefixe>/lib/minilang` (à côté de l'exécutable installé)

`minilang --paths` affiche la liste (le dossier 1 dépend du fichier importeur).

`import "chemin/lib.ml";` ou `.so` : essayé depuis le répertoire courant, puis,
si le chemin est relatif, dans les dossiers ci-dessus.

Un même fichier n'est chargé qu'une fois.

## Construire un module

```bash
minilang-build mod.c                       # ./mod.so
minilang-build mod.c -o build/mod.so -lm   # options gcc à la fin
minilang-build mod.c --user -lm            # ~/.minilang/lib/mod.so
```

L'ordre des arguments est fixe : source, `-o`, `--user`, puis les options `gcc`.

## Référence de l'API (`minilang_api.h`)

### Signatures

`ml_register(m, "nom", fonction, "retour(param,param)")`

Types : `int`, `float`, `str`, `bool`, `int[]`, `float[]`, `str[]`, et `void`
(retour uniquement). 16 paramètres maximum.

L'interpréteur vérifie le nombre et le type des arguments avant l'appel :
`argv[i]` a toujours le type déclaré. Seules conversions : `int` vers `float`,
`int` vers `bool`.

### Lire les arguments

| Type | Accès |
|---|---|
| `int`, `bool` | `argv[i].as.i` |
| `float` | `argv[i].as.f` (simple précision) |
| `str` | `argv[i].as.s` (jamais NULL, lecture seule) |
| `int[]` | `argv[i].as.a.ints`, `argv[i].as.a.size` |
| `float[]` | `argv[i].as.a.floats`, `.size` |
| `str[]` | `argv[i].as.a.strs` (élément possiblement NULL), `.size` |

### Retourner une valeur

`ml_void()`, `ml_int(x)`, `ml_bool(x)`, `ml_float(x)`, `ml_str(s)`, ou un tableau.

### Fonctions

| Fonction | Rôle |
|---|---|
| `ml_alloc(ctx, n)` | `n` octets à zéro (+1 pour le `\0`), libérés par MiniLang |
| `ml_new_array(ctx, type, n)` | tableau de `n` éléments (`n` >= 1) |
| `ml_set_str(ctx, tab, i, s)` | copie `s` dans `tab[i]` |
| `ml_error(ctx, msg)` | affiche l'erreur et arrête le programme |

## Mémoire : les règles

- Ne jamais `free` un argument ni un tableau MiniLang.
- Les chaînes retournées sont copiées : un littéral, `ml_alloc` ou un argument conviennent.
  Un `malloc` retourné directement fuit : utiliser `ml_alloc`.
- Ne pas conserver de pointeur vers un argument après le retour de la fonction.
- Les tableaux sont passés par référence : les modifications sont visibles en MiniLang.
- Ne pas écrire directement dans `strs[i]` : utiliser `ml_set_str`.

## Exemples fournis

`examples/libs/mathx.c`, `examples/libs/strx.c`, `examples/demo.ml` :

```bash
make modules
MINILANG_PATH=build/modules ./minilang examples/demo.ml
```

## Limites et sécurité

- Un module natif s'exécute dans le processus de l'interpréteur, sans bac à sable.
  Un bug en C peut le faire planter. N'importer que des `.so` de confiance, et se
  méfier d'un script livré avec des `.so` dans son dossier : ils sont prioritaires.
- Un seul espace de noms : les noms de fonctions doivent être uniques.
  Un module natif qui redéfinit un nom existant provoque une erreur ; une fonction
  `.ml` déclarée ensuite remplace silencieusement la précédente.
- Un `.ml` importé n'exécute rien : seuls ses fonctions et imports sont chargés.
- Linux uniquement. Recompiler les modules si `ML_ABI_VERSION` change.

## Exemple : une fenêtre SDL2

```bash
sudo apt install build-essential libsdl2-dev
make run-window
```

Installer le module pour tous ses scripts :

```bash
minilang-build examples/sdl2/window.c --user $(sdl2-config --cflags --libs)
```

| Fonction | Rôle |
|---|---|
| `window(titre, l, h)` | ouvre la fenêtre |
| `win_running()` | traite les événements, `false` après la croix |
| `win_key(nom)` | touche enfoncée (`"Left"`, `"Space"`, `"Escape"`...) |
| `win_clear(r, g, b)` | efface |
| `win_rect(x, y, l, h, r, g, b)` | rectangle plein |
| `win_present()` | affiche l'image |
| `win_close()` | ferme |
