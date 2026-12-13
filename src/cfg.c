/* =====================================================
   4b. BLOCS DE BASE ET GRAPHE DE FLOT DE CONTROLE (CFG)
   -----------------------------------------------------
   On travaille fonction par fonction (les quadruplets entre "func" et "endfunc").

   Etape 1. Trouver les LEADERS (= premiere instruction d'un bloc) :
            - la premiere instruction de la fonction
            - chaque label            (on peut y arriver par un saut)
            - chaque instruction qui suit un goto / ifFalse / return
   Etape 2. Un BLOC DE BASE va d'un leader jusqu'au leader suivant.
   Etape 3. Les ARETES (qui peut s'executer apres ce bloc ?), selon sa derniere instruction :
            - goto L           -> le bloc de L
            - ifFalse L -> le bloc de L, et aussi le bloc suivant
            - return           -> la sortie de la fonction
            - autre            -> le bloc suivant
   Etape 4. En partant du premier bloc, on marque les blocs ATTEIGNABLES.
            Les autres ne s'executeront jamais : c'est du code mort.
   ===================================================== */
#include <stdio.h>
#include <string.h>
#include "ir.h"

typedef struct {
    int first, last;                      /* le bloc va du quadruplet first au quadruplet last */
    int succ[2], nsucc;                   /* blocs qui peuvent s'executer juste apres          */
    int to_exit;                          /* 1 si on peut sortir de la fonction apres ce bloc  */
    int reachable;                        /* 1 si on peut l'atteindre depuis le debut          */
    const char *func;                     /* nom de la fonction                                */
} Block;

static Block blocks[2000];
static int nblocks = 0;
static int block_of[5000];          /* block_of[i] = numero du bloc du quadruplet i (-1 si aucun) */

/* les instructions apres lesquelles un nouveau bloc commence */
static int is_jump(char op) {
    return op == 'G' || op == 'F' || op == 'R';
}

/* numero du bloc qui contient "label:" */
static int block_of_label(const char *label) {
    for (int i = 0; i < ncode; i++)
        if (code[i].op == 'L' && strcmp(code[i].res, label) == 0)
            return block_of[i];
    return -1;
}

static void add_edge(Block *b, int target) {
    b->succ[b->nsucc] = target;
    b->nsucc++;
}

/* l'execution continue au bloc suivant, ou sort si c'etait le dernier */
static void add_next(Block *b, int k) {
    if (k + 1 < nblocks) add_edge(b, k + 1);
    else                 b->to_exit = 1;
}

/* parcours en profondeur : tout ce qu'on atteint depuis le bloc k */
static void mark_reachable(int k) {
    if (blocks[k].reachable) return;               /* deja visite */
    blocks[k].reachable = 1;
    for (int j = 0; j < blocks[k].nsucc; j++)
        mark_reachable(blocks[k].succ[j]);
}

/* la fonction 'name' occupe les quadruplets first..last */
static void build_function(const char *name, int first, int last) {
    int first_block = nblocks;
    if (first > last) return;                      /* fonction vide : aucun bloc */

    /* etapes 1 et 2 : les leaders ouvrent un nouveau bloc */
    for (int i = first; i <= last; i++) {
        int leader = 0;
        if (i == first)                       leader = 1;
        if (code[i].op == 'L')                leader = 1;
        if (i > first && is_jump(code[i-1].op)) leader = 1;

        if (leader) {
            Block *b = &blocks[nblocks];
            memset(b, 0, sizeof *b);
            b->first = i;
            b->func  = name;
            nblocks++;
        }
        blocks[nblocks - 1].last = i;              /* le bloc en cours s'agrandit */
        block_of[i] = nblocks - 1;
    }

    /* etape 3 : les aretes */
    for (int k = first_block; k < nblocks; k++) {
        Block *b  = &blocks[k];
        Quad  *q  = &code[b->last];                /* derniere instruction du bloc */
        if (q->op == 'G') {
            add_edge(b, block_of_label(q->res));
        } else if (q->op == 'F') {
            add_edge(b, block_of_label(q->res));   /* on saute...            */
            add_next(b, k);                        /* ...ou on continue      */
        } else if (q->op == 'R') {
            b->to_exit = 1;
        } else {
            add_next(b, k);
        }
    }

    /* etape 4 : les blocs atteignables */
    mark_reachable(first_block);
}

void build_cfg(void) {
    for (int i = 0; i < ncode; i++) block_of[i] = -1;

    for (int i = 0; i < ncode; i++) {
        if (code[i].op != 'f') continue;           /* on cherche "func f" ...  */
        int end = i + 1;
        while (code[end].op != 'E') end++;         /* ... et son "endfunc f"   */
        build_function(code[i].res, i + 1, end - 1);
    }
}

/* utilise par codegen.c : faux si le quadruplet i est du code mort */
int quad_reachable(int i) {
    if (block_of[i] == -1) return 1;               /* hors fonction (globales...) */
    return blocks[block_of[i]].reachable;
}

/* utilise par semantic.c : la fonction peut-elle finir sans return ?
   C'est le cas si son dernier bloc est atteignable et ne finit ni par return ni par goto. */
int func_falls_off(const char *name) {
    int last = -1;
    for (int k = 0; k < nblocks; k++)
        if (strcmp(blocks[k].func, name) == 0) last = k;
    if (last == -1) return 1;                      /* fonction vide */

    char op = code[blocks[last].last].op;
    return blocks[last].reachable && op != 'R' && op != 'G';
}

/* ---------- affichage texte ---------- */
static int new_function(int k) {                   /* le bloc k commence-t-il une fonction ? */
    return k == 0 || strcmp(blocks[k].func, blocks[k-1].func) != 0;
}

void print_cfg(void) {
    printf("\n--- Blocs de base et graphe de flot de controle ---\n");
    for (int k = 0; k < nblocks; k++) {
        Block *b = &blocks[k];
        if (new_function(k)) printf("\nfunc %s :\n", b->func);

        printf("    B%d\t[%d-%d]\t->", k, b->first, b->last);
        for (int j = 0; j < b->nsucc; j++) printf(" B%d", b->succ[j]);
        if (b->to_exit)    printf(" sortie");
        if (!b->reachable) printf("\t(inaccessible : code mort)");
        printf("\n");
    }
}

/* ---------- export Graphviz, pour dessiner le graphe : dot -Tpng cfg.dot -o cfg.png ---------- */
static void write_escaped(FILE *f, const char *s) {        /* " et \ doivent etre precedes de \ */
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') fputc('\\', f);
        fputc(*s, f);
    }
}

int write_dot(const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) { perror(filename); return 0; }
    fprintf(f, "digraph CFG {\n");
    fprintf(f, "  node [shape=box, fontname=\"monospace\"];\n");

    for (int k = 0; k < nblocks; k++) {
        Block *b = &blocks[k];
        const char *fn = b->func;

        if (new_function(k)) {                     /* un cadre par fonction */
            if (k > 0) fprintf(f, "  }\n");
            fprintf(f, "  subgraph cluster_%s {\n", fn);
            fprintf(f, "    label=\"%s\";\n", fn);
            fprintf(f, "    entree_%s [shape=oval, label=\"entree\"];\n", fn);
            fprintf(f, "    sortie_%s [shape=oval, label=\"sortie\"];\n", fn);
            fprintf(f, "    entree_%s -> B%d;\n", fn, k);
        }

        /* le bloc : son nom puis ses instructions (\l = retour a la ligne) */
        fprintf(f, "    B%d [label=\"B%d\\l", k, k);
        for (int i = b->first; i <= b->last; i++) {
            char text[256];
            format_quad(i, text);
            write_escaped(f, text);
            fprintf(f, "\\l");
        }
        fprintf(f, "\"");
        if (!b->reachable) fprintf(f, ", style=dashed, color=gray");   /* code mort */
        fprintf(f, "];\n");

        /* ses aretes */
        for (int j = 0; j < b->nsucc; j++) fprintf(f, "    B%d -> B%d;\n", k, b->succ[j]);
        if (b->to_exit) fprintf(f, "    B%d -> sortie_%s;\n", k, fn);
    }
    if (nblocks > 0) fprintf(f, "  }\n");
    fprintf(f, "}\n");
    int failed = ferror(f);
    if (fclose(f) != 0 || failed) { perror(filename); return 0; }
    return 1;
}
