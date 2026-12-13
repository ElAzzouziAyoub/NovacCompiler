# NovaC : un compilateur vers RISC-V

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
make test       # compile le programme d'exemple test.nc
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

Sinon, il affiche les erreurs avec leur numéro de ligne et s'arrête (code de retour 1).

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

`exemple.nc` :

```c
int carre(int x) {
    return x * x;
}

int main() {
    int i = 0;
    while (i < 3) {
        print carre(i);
        i = i + 1;
    }
    return 0;
}
```

`./novac exemple.nc` (extrait) :

```
--- Arbre syntaxique abstrait (annote) ---
PROGRAM
  FUNC int carre
    PARAM int x
    BLOCK
      RETURN
        BINOP *  : int
          ID x  : int  -> locale
          ID x  : int  -> locale
  ...

--- Code intermediaire (quadruplets) ---
   5  func main
   6      local i[1]
   7      i = 0
   8  L1:
   9      _t2 = i < 3
  10      ifFalse _t2 goto L2
  11      arg i
  12      _t3 = call carre, 1
  13      print _t3
  14      _t4 = i + 1
  15      i = _t4
  16      goto L1
  17  L2:
  18      return 0
  19  endfunc main

--- Blocs de base et graphe de flot de controle ---
func main :
    B1   [6-7]        -> B2
    B2   [8-10]       -> B4, B3
    B3   [11-16]      -> B2
    B4   [17-18]      -> sortie
```

Dans RARS, le programme affiche `0`, `1` et `4`, un nombre par ligne.

---

## 4. Le langage NovaC

### Types et déclarations

```c
int  x;                 // entier (initialisé à 0)
bool fini = false;      // booléen : true / false
int  tab[10];           // tableau à une dimension
```

- Une variable **globale** ne peut être initialisée que par une constante.
- Une variable **locale** cache une globale du même nom.
- Les tableaux ne sont pas initialisables à la déclaration.

### Fonctions

```c
int max(int a, int b) {
    if (a > b) { return a; } else { return b; }
}

void afficher(int n) { print n; }
```

- Types de retour : `int`, `bool` ou `void`. Paramètres : `int` ou `bool` (10 au plus).
- La récursivité est permise. Une fonction doit être déclarée **avant** d'être appelée.
- Le programme commence par `int main()` (sans paramètres), qui est obligatoire.

### Instructions

```c
x = 3;  tab[i] = x;                     // affectation
print x;  print "texte";                // affichage (un retour à la ligne est ajouté)
read x;                                 // lecture d'un entier au clavier

if (c) { ... } else if (d) { ... } else { ... }
while (c) { ... }
do { ... } while (c);
for (i = 0; i < n; i = i + 1) { ... }
switch (x) { case 1: ... break; case 2: ... default: ... }

break;  continue;  return;  return e;
```

- Les accolades sont **obligatoires** après `if`, `else`, `while`, `for` et `do`.
- Les conditions doivent être de type `bool` (écrire `if (x != 0)`, pas `if (x)`).
- `switch` porte sur un `int`. Sans `break`, l'exécution continue dans le `case` suivant, comme en C.
- Dans un `for`, l'initialisation et l'incrément sont des affectations.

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

Le compilateur signale **toutes** les erreurs du fichier en une seule exécution :

```
Ligne 2 : Erreur semantique : initialisation : type int attendu, bool trouve
Ligne 3 : Erreur semantique : 'y' non declare
2 erreur(s), compilation arretee.
```

| Phase | Exemples d'erreurs détectées |
|---|---|
| Lexicale | caractère inconnu (`$`), identificateur invalide (`12abc`), identificateur de plus de 31 caractères, chaîne non fermée |
| Syntaxique | `while (x > ) { }`, `;` manquant… Le parser reprend au `;` suivant. |
| Sémantique | nom non déclaré ou déjà déclaré, type incorrect, variable utilisée comme tableau ou l'inverse, mauvais nombre ou type d'arguments, fonction `void` utilisée comme valeur, `return` incorrect, `break` / `continue` hors boucle, indice constant hors limites, `case` en double, `main` absente |

Le CFG permet en plus un **avertissement**, qui n'arrête pas la compilation :

```
Attention : Ligne 2 : la fonction 'sign' peut se terminer sans return
```

`test_erreur.nc` contient un exemple de chaque sorte d'erreur : `./novac test_erreur.nc`.

---

## 6. Organisation du code

| Fichier | Étape | Rôle |
|---|---|---|
| `lexer.l` | 1. Analyse lexicale | texte → tokens (Flex) |
| `parser.y` | 2. Analyse syntaxique | tokens → **AST** (Bison, LALR(1)) ; contient `main()` |
| `ast.h`, `ast.c` | | structure de l'AST, construction, affichage |
| `symtab.h`, `symtab.c` | 3. Analyse sémantique | table des symboles, portées, messages d'erreur |
| `semantic.c` | 3. Analyse sémantique | parcours de l'AST : liaison des noms, typage → **AST annoté** |
| `irgen.c` | 4. Code intermédiaire | AST annoté → **quadruplets** (code à trois adresses) |
| `ir.h`, `ir.c` | 4. Code intermédiaire | quadruplets, temporaires, labels, affichage |
| `cfg.c` | 4b. CFG | leaders, **blocs de base**, arêtes, blocs atteignables, export `cfg.dot` |
| `codegen.c` | 5. Génération | quadruplets → **RISC-V** (`out.s`), sans le code mort |
| `test.nc` | | programme correct qui utilise tout le langage |
| `test_erreur.nc` | | programme rempli d'erreurs |

### Détails du code RISC-V produit

- Les globales sont dans `.data` (étiquette `v_nom`). Les locales, les paramètres et les temporaires sont sur la pile, à `fp + décalage`.
- Les arguments sont empilés par l'appelant, et la valeur de retour est dans `a0`.
- Les entrées/sorties utilisent les appels système RARS (`ecall`, numéro dans `a7`) : 1 = afficher un entier, 4 = afficher une chaîne, 5 = lire un entier, 11 = afficher un caractère, 10 = quitter.
- `mul`, `div` et `rem` demandent l'extension M de RISC-V, que RARS prend en charge.
