/* =====================================================
   4b. BLOCS DE BASE ET GRAPHE DE FLOT DE CONTROLE (CFG)
   -----------------------------------------------------
   Pour chaque fonction (quadruplets entre 'f' et 'E') :
   1. Les LEADERS : la premiere instruction, chaque label (cible d'un saut)
      et chaque instruction qui suit un saut (goto, ifFalse, ifTrue, return).
   2. Un BLOC DE BASE va d'un leader jusqu'au leader suivant (exclu).
   3. Les ARETES : un goto va vers le bloc de son label ; un saut
      conditionnel a deux successeurs (le label et la suite) ; un return
      va vers la sortie ; sinon on continue dans le bloc suivant.
   4. Un parcours depuis le premier bloc marque les blocs ATTEIGNABLES.
      Les autres sont du code mort : codegen.c ne les traduit pas.
   ===================================================== */
#include <stdio.h>
#include <string.h>
#include "ir.h"

Block blocks[2000]; int nblocks = 0;
static int block_of[5000];                    /* quadruplet -> numero de bloc (-1 si aucun) */

static int is_jump(char op) { return op == 'G' || op == 'F' || op == 'T' || op == 'R'; }

/* bloc qui contient le label 'name' dans la fonction [s, e) */
static int label_block(const char *name, int s, int e) {
    for (int i = s; i < e; i++) if (code[i].op == 'L' && !strcmp(code[i].res, name)) return block_of[i];
    return -1;
}

static void visit(int b) {
    if (blocks[b].reachable) return;
    blocks[b].reachable = 1;
    for (int k = 0; k < blocks[b].nsucc; k++) visit(blocks[b].succ[k]);
}

static void build_function(int f, int e) {          /* code[f] = 'f', code[e] = 'E' */
    int s = f + 1, b0 = nblocks;
    if (s == e) return;                              /* corps vide : aucun bloc */

    /* 1-2. leaders et blocs (des labels consecutifs restent dans le meme bloc) */
    for (int i = s; i < e; i++) {
        int leader = i == s
                  || is_jump(code[i-1].op)
                  || (code[i].op == 'L' && code[i-1].op != 'L');
        if (leader) {
            if (nblocks > b0) blocks[nblocks-1].last = i - 1;
            Block *b = &blocks[nblocks++];
            memset(b, 0, sizeof *b);
            b->first = i; b->func = code[f].res;
        }
        block_of[i] = nblocks - 1;
    }
    blocks[nblocks-1].last = e - 1;

    /* 3. aretes */
    for (int k = b0; k < nblocks; k++) {
        Block *b = &blocks[k];
        Quad  *q = &code[b->last];
        int has_next = k + 1 < nblocks;
        if (q->op == 'G' || q->op == 'F' || q->op == 'T') b->succ[b->nsucc++] = label_block(q->res, s, e);
        if (q->op == 'R')        b->to_exit = 1;
        else if (q->op != 'G') {                     /* on continue a l'instruction suivante */
            if (has_next) b->succ[b->nsucc++] = k + 1;
            else          b->to_exit = b->falls_off = 1;
        }
    }

    /* 4. blocs atteignables depuis l'entree */
    visit(b0);
}

void build_cfg(void) {
    for (int i = 0; i < ncode; i++) block_of[i] = -1;
    for (int i = 0; i < ncode; i++)
        if (code[i].op == 'f') {
            int e = i;
            while (code[e].op != 'E') e++;
            build_function(i, e);
            i = e;
        }
}

int quad_reachable(int i) { return block_of[i] < 0 || blocks[block_of[i]].reachable; }

int func_falls_off(const char *func) {
    int found = 0;
    for (int k = 0; k < nblocks; k++)
        if (!strcmp(blocks[k].func, func)) {
            found = 1;
            if (blocks[k].reachable && blocks[k].falls_off) return 1;
        }
    return !found;                                   /* corps vide : on tombe a la fin */
}

/* ---------- affichage texte ---------- */
void print_cfg(void) {
    printf("\n--- Blocs de base et graphe de flot de controle ---\n");
    const char *func = NULL;
    for (int k = 0; k < nblocks; k++) {
        Block *b = &blocks[k];
        if (!func || strcmp(func, b->func)) { func = b->func; printf("\nfunc %s :\n", func); }
        char range[32]; sprintf(range, "[%d-%d]", b->first, b->last);
        printf("    B%-3d %-12s ->", k, range);
        for (int j = 0; j < b->nsucc; j++) printf("%s B%d", j ? "," : "", b->succ[j]);
        if (b->to_exit) printf("%s sortie", b->nsucc ? "," : "");
        if (!b->reachable) printf("    (inaccessible : code mort)");
        printf("\n");
    }
}

/* ---------- export Graphviz : dot -Tpng cfg.dot -o cfg.png ---------- */
static void dot_escape(FILE *f, const char *s) {
    for (; *s; s++) { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); }
}

void write_dot(const char *filename) {
    FILE *f = fopen(filename, "w");
    char buf[256];
    fprintf(f, "digraph CFG {\n  node [shape=box, fontname=\"monospace\"];\n");
    for (int k = 0; k < nblocks; ) {
        const char *func = blocks[k].func;
        fprintf(f, "  subgraph cluster_%s {\n    label=\"%s\";\n", func, func);
        fprintf(f, "    %s_entree [shape=oval, label=\"entree\"];\n", func);
        fprintf(f, "    %s_sortie [shape=oval, label=\"sortie\"];\n", func);
        fprintf(f, "    %s_entree -> B%d;\n", func, k);
        for (; k < nblocks && !strcmp(blocks[k].func, func); k++) {
            Block *b = &blocks[k];
            fprintf(f, "    B%d [label=\"B%d\\l", k, k);
            for (int i = b->first; i <= b->last; i++) { format_quad(i, buf); dot_escape(f, buf); fprintf(f, "\\l"); }
            fprintf(f, "\"%s];\n", b->reachable ? "" : ", style=dashed, color=gray");
            for (int j = 0; j < b->nsucc; j++) fprintf(f, "    B%d -> B%d;\n", k, b->succ[j]);
            if (b->to_exit) fprintf(f, "    B%d -> %s_sortie;\n", k, func);
        }
        fprintf(f, "  }\n");
    }
    fprintf(f, "}\n");
    fclose(f);
}
