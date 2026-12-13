# NovaC — Un compilateur vers RISC-V

NovaC est un petit langage inspiré du C. Ce compilateur, écrit avec **Flex**, **Bison** et **C**,
lit un programme `.nc`, le vérifie, puis produit de l'assembleur **RISC-V** (`out.s`) exécutable
dans le simulateur [RARS](https://github.com/TheThirdOne/rars).

```
source .nc ─▶ lexer ─▶ parser ─▶ AST ─▶ analyse sémantique ─▶ AST annoté
           ─▶ quadruplets ─▶ blocs de base + CFG ─▶ RISC-V (out.s)
```

---

## 1. Prérequis

| Outil | Rôle | Installation (Arch / Debian-Ubuntu) |
|---|---|---|
| `gcc`, `make` | compiler le projet | `pacman -S base-devel` / `apt install build-essential` |
| `flex` | analyseur lexical | `pacman -S flex` / `apt install flex` |
| `bison` | analyseur syntaxique | `pacman -S bison` / `apt install bison` |
| `java` + RARS *(facultatif)* | exécuter `out.s` | télécharger `rars1_6.jar` depuis la page *Releases* de RARS |
| `graphviz` *(facultatif)* | dessiner le CFG | `pacman -S graphviz` / `apt install graphviz` |

## 2. Compiler le compilateur

```sh
make            # produit l'exécutable ./novac
make test       # vérifie les exemples, les diagnostics et la grammaire
make clean      # supprime les fichiers générés
```

## 3. Utilisation

```sh
./novac programme.nc
```

Si le programme est correct, `novac` :

1. affiche l'**arbre syntaxique abstrait annoté** (type de chaque expression, portée de chaque variable) ;
2. affiche le **code intermédiaire** (quadruplets numérotés) ;
3. affiche les **blocs de base** et leurs successeurs dans le **graphe de flot de contrôle** ;
4. écrit l'assembleur RISC-V dans **`out.s`** et le graphe dans **`cfg.dot`**.

En cas d’erreur de compilation, il indique la ligne concernée et renvoie le code 1. Les fichiers produits lors d’une compilation précédente restent disponibles.

### Exécuter le programme généré

```sh
java -jar rars1_6.jar nc out.s       # nc : sans le message de copyright
```

On peut aussi ouvrir `out.s` dans l'interface graphique de RARS (*Assemble*, puis *Run*).

### Voir le graphe de flot de contrôle

```sh
dot -Tpng cfg.dot -o cfg.png
```

Chaque fonction est un cadre avec une entrée et une sortie. Les blocs inaccessibles (code mort) sont en pointillés.

### Exemple

Le fichier `examples/demo.nc` parcourt les entiers de 0 à 2 et affiche leur carré.

```sh
./novac examples/demo.nc
java -jar rars1_6.jar nc out.s
```

La sortie attendue est `0`, `1` et `4`, un nombre par ligne. Après chaque itération,
le graphe de flot de contrôle ramène le programme au test `i < 3`.

## 4. Le langage NovaC

### Types et déclarations

```c
int  x;                 // entier (initialisé à 0)
bool fini = false;      // booléen : true / false
```

- Une variable globale peut être initialisée par un littéral entier ou booléen. Une variable sans initialisation vaut zéro ou `false`.
- Une variable locale est visible à partir de sa déclaration et jusqu’à la fin de sa fonction. Elle masque une globale du même nom.

### Fonctions

```c
int max(int a, int b) {
    if (a > b) { return a; } else { return b; }
}
```

- Paramètres et valeurs de retour de type `int` ou `bool` (10 paramètres au plus).
- La récursivité est permise. Une fonction doit être déclarée **avant** d'être appelée.
- Le point d’entrée est la fonction obligatoire `main()`, sans paramètres. Les exemples utilisent `int main()`.

### Instructions

```c
x = 3;                  // affectation
print x;                // affiche un entier ou un booléen (0 ou 1)
read x;                 // lit un entier au clavier

if (x > 0) { ... } else { ... }
while (x > 0) { ... }
return x;
```

- Les conditions doivent être de type `bool` et les accolades sont obligatoires autour des blocs.
- Une chaîne de conditions s’écrit avec `else if`. Une fonction renvoie une expression de son type déclaré.

### Opérateurs (du moins au plus prioritaire)

| Opérateurs | Opérandes | Résultat |
|---|---|---|
| `\|\|` | bool | bool |
| `&&` | bool | bool |
| `==` `!=` | deux opérandes de même type | bool |
| `<` `>` `<=` `>=` | int | bool |
| `+` `-` | int | int |
| `*` `/` `%` | int | int |
| `!` (bool), `-` unaire (int) | | |

Les parenthèses changent l'ordre d'évaluation. `&&` et `||` évaluent toujours leurs deux opérandes.

### Commentaires

```c
// sur une ligne
/* sur plusieurs
   lignes */
```

---

## 5. Messages d'erreur

Le compilateur peut signaler plusieurs erreurs au cours d’une même exécution.

```
Ligne 6 : Erreur semantique : initialisation : type int attendu, bool trouve
Ligne 7 : Erreur semantique : 'y' non declare
```

| Phase | Exemples d'erreurs détectées |
|---|---|
| Lexicale | caractère inconnu (`$`), identificateur invalide (`12abc`), identificateur de plus de 31 caractères |
| Syntaxique | `while (x > ) { }`, `;` manquant… Dans un bloc, l’analyseur essaie de reprendre au point-virgule suivant. |
| Sémantique | nom non déclaré ou déjà déclaré, type incorrect, mauvais nombre ou type d’arguments, type de retour incorrect, `main` absente |

Le CFG permet en plus un **avertissement**, qui n'arrête pas la compilation :

```
Attention : Ligne 2 : la fonction 'sign' peut se terminer sans return
```

Le fichier `tests/test_erreur.nc` illustre les trois familles d’erreurs.

---

## 6. Organisation du code

| Emplacement | Rôle |
|---|---|
| `src/lexer.l` | Flex découpe le texte en unités lexicales. |
| `src/parser.y`, `src/ast.*` | Bison applique la grammaire et construit l’arbre syntaxique abstrait (AST). |
| `src/semantic.c`, `src/symtab.*` | Vérification des noms et des types, puis annotation de l’AST. |
| `src/irgen.c`, `src/ir.*` | Traduction de l’AST annoté en instructions intermédiaires, les quadruplets. |
| `src/cfg.c` | Construction des blocs de base, détection du code inaccessible et export du graphe. |
| `src/codegen.c` | Traduction des quadruplets accessibles en assembleur RISC-V. |
| `tests/` | Programmes de test et vérifications lancées par `make test`. |
| `examples/` | Programme court pour la démo orale. |
| `docs/rapport.pdf` | Version imprimable de la documentation. |
| `build/` | Sources générées par Flex et Bison lors de la compilation. |

### Détails du code RISC-V produit

- Les globales portent le préfixe `@` dans les quadruplets et l’étiquette `v_nom` dans la section `.data`. Les locales, les paramètres et les temporaires sont sur la pile, à `fp + décalage`.
- Les arguments sont empilés par l'appelant, et la valeur de retour est dans `a0`.
- Les entrées/sorties utilisent les appels système RARS (`ecall`, numéro dans `a7`) : 1 = afficher un entier, 5 = lire un entier, 11 = afficher un caractère, 10 = quitter.
- `mul`, `div` et `rem` demandent l'extension M de RISC-V, que RARS prend en charge.
