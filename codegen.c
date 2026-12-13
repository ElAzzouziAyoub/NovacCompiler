/* =====================================================
   5. GENERATION DE CODE RISC-V (a partir du code intermediaire et du CFG)
   -----------------------------------------------------
   Format RARS. Appels systeme (ecall) :
     a7=1 print int   a7=4 print string   a7=5 read int   a7=11 print char   a7=10 exit
   Memoire :
     - variables globales  -> .data  (etiquette v_nom)
     - locales, parametres, temporaires -> pile, adresse = fp + decalage
   Cadre de pile d'une fonction :
        fp + 4*k  : arguments (empiles par l'appelant)
        fp - 4    : ra sauvegarde
        fp - 8    : ancien fp
        fp - 12.. : locales et temporaires
   ===================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "ir.h"

static FILE *out;
static int isnum(const char *s) { return isdigit(s[0]) || (s[0] == '-' && isdigit(s[1])); }

/* ---------- variables locales de la fonction en cours : nom -> decalage ---------- */
static char lname[500][64]; static int loff[500], nloc, frame;

static int local(const char *x) {
    for (int i = 0; i < nloc; i++) if (!strcmp(lname[i], x)) return i;
    return -1;
}
static void add_local(const char *x, int off) { strcpy(lname[nloc], x); loff[nloc++] = off; }
static void alloc(const char *x, int words)   { frame += 4 * words; add_local(x, -frame); }

/* ---------- acces memoire ---------- */
static void addr(const char *x) {                       /* t2 = adresse de x */
    int i = local(x);
    if (i >= 0) fprintf(out, "    li   t3, %d\n    add  t2, fp, t3\n", loff[i]);
    else        fprintf(out, "    la   t2, v_%s\n", x);
}
static void load(const char *reg, const char *x) {      /* reg = valeur de x */
    if (isnum(x)) fprintf(out, "    li   %s, %s\n", reg, x);
    else { addr(x); fprintf(out, "    lw   %s, 0(t2)\n", reg); }
}
static void store(const char *x) { addr(x); fprintf(out, "    sw   t0, 0(t2)\n"); }   /* x = t0 */
static void newline(void) { fprintf(out, "    li   a0, 10\n    li   a7, 11\n    ecall\n"); }

/* ---------- debut de fonction : on calcule la taille du cadre ---------- */
static void prologue(int start) {
    nloc = 0; frame = 8;
    for (int j = start + 1; code[j].op != 'E'; j++) {
        Quad *q = &code[j];
        if (q->op == 'A') { int i, n; sscanf(q->a, "%d", &i); sscanf(q->b, "%d", &n); add_local(q->res, 4 * (n - 1 - i)); }
        if (q->op == 'D') { int n; sscanf(q->a, "%d", &n); alloc(q->res, n); }
        const char *names[3] = { q->res, q->a, q->b };
        for (int k = 0; k < 3; k++) if (names[k][0] == '_' && local(names[k]) < 0) alloc(names[k], 1);
    }
    frame = (frame + 15) / 16 * 16;
    fprintf(out, "\nf_%s:\n", code[start].res);
    fprintf(out, "    sw   ra, -4(sp)\n    sw   fp, -8(sp)\n    mv   fp, sp\n");
    fprintf(out, "    li   t3, %d\n    sub  sp, sp, t3\n", frame);
}
static void epilogue(const char *name) {
    fprintf(out, "f_%s_ret:\n", name);
    fprintf(out, "    lw   ra, -4(fp)\n    mv   t0, fp\n    lw   fp, -8(fp)\n    mv   sp, t0\n    ret\n");
}

void gen_riscv(const char *filename) {
    out = fopen(filename, "w");

    /* ----- .data : globales puis chaines ----- */
    fprintf(out, ".data\n");
    for (int i = 0; i < ncode; i++) {
        Quad *q = &code[i];
        if (q->op != 'g') continue;
        if (!strcmp(q->a, "1")) fprintf(out, "v_%s: .word %s\n", q->res, q->b);
        else                    fprintf(out, "v_%s: .space %d\n", q->res, 4 * atoi(q->a));
    }
    for (int i = 0; i < ncode; i++)
        if (code[i].op == 's') fprintf(out, "str%d: .asciz %s\n", i, code[i].a);   /* nom = numero du quadruplet */

    /* ----- .text : point d'entree, puis une traduction par quadruplet ----- */
    fprintf(out, "\n.text\n.globl main\nmain:\n    jal  f_main\n    li   a7, 10\n    ecall\n");
    for (int i = 0; i < ncode; i++) {
        Quad *q = &code[i];
        switch (q->op) {
            case 'g': case 'A': case 'D': continue;
            case 'f': prologue(i); continue;
            case 'E': epilogue(q->res); continue;
        }
        if (!quad_reachable(i)) continue;              /* bloc inaccessible du CFG : code mort */
        char text[256]; format_quad(i, text);
        fprintf(out, "    # %s\n", text);                  /* rappel du quadruplet traduit */
        switch (q->op) {
            case 'L': fprintf(out, "%s:\n", q->res); continue;
            case 'G': fprintf(out, "    j    %s\n", q->res); continue;
            case 'F': load("t0", q->a); fprintf(out, "    beqz t0, %s\n", q->res); continue;
            case 'T': load("t0", q->a); fprintf(out, "    bnez t0, %s\n", q->res); continue;
            case 'p': load("a0", q->a); fprintf(out, "    li   a7, 1\n    ecall\n"); newline(); continue;
            case 's': fprintf(out, "    la   a0, str%d\n    li   a7, 4\n    ecall\n", i); newline(); continue;
            case 'r': fprintf(out, "    li   a7, 5\n    ecall\n    mv   t0, a0\n"); store(q->res); continue;
            case 'P': load("t0", q->a); fprintf(out, "    addi sp, sp, -4\n    sw   t0, 0(sp)\n"); continue;
            case 'C': fprintf(out, "    jal  f_%s\n    addi sp, sp, %d\n", q->a, 4 * atoi(q->b));
                      if (q->res[0]) { fprintf(out, "    mv   t0, a0\n"); store(q->res); }
                      continue;
            case 'R': if (q->a[0]) load("a0", q->a);
                      fprintf(out, "    j    f_%s_ret\n", q->res); continue;
            case 'X': load("t1", q->b); fprintf(out, "    slli t1, t1, 2\n"); addr(q->a);
                      fprintf(out, "    add  t2, t2, t1\n    lw   t0, 0(t2)\n"); store(q->res); continue;
            case 'Y': load("t0", q->b); load("t1", q->a); fprintf(out, "    slli t1, t1, 2\n"); addr(q->res);
                      fprintf(out, "    add  t2, t2, t1\n    sw   t0, 0(t2)\n"); continue;
        }
        /* expressions : t0 = t0 op t1 */
        load("t0", q->a);
        if (q->b[0]) load("t1", q->b);
        switch (q->op) {
            case '+': fprintf(out, "    add  t0, t0, t1\n"); break;
            case '-': fprintf(out, "    sub  t0, t0, t1\n"); break;
            case '*': fprintf(out, "    mul  t0, t0, t1\n"); break;
            case '/': fprintf(out, "    div  t0, t0, t1\n"); break;
            case '%': fprintf(out, "    rem  t0, t0, t1\n"); break;
            case '<': fprintf(out, "    slt  t0, t0, t1\n"); break;
            case '>': fprintf(out, "    slt  t0, t1, t0\n"); break;
            case 'l': fprintf(out, "    slt  t0, t1, t0\n    xori t0, t0, 1\n"); break;
            case 'g': fprintf(out, "    slt  t0, t0, t1\n    xori t0, t0, 1\n"); break;
            case 'e': fprintf(out, "    sub  t0, t0, t1\n    seqz t0, t0\n"); break;
            case 'n': fprintf(out, "    sub  t0, t0, t1\n    snez t0, t0\n"); break;
            case '&': fprintf(out, "    snez t0, t0\n    snez t1, t1\n    and  t0, t0, t1\n"); break;
            case '|': fprintf(out, "    or   t0, t0, t1\n    snez t0, t0\n"); break;
            case '!': fprintf(out, "    seqz t0, t0\n"); break;
            case 'm': fprintf(out, "    neg  t0, t0\n"); break;
        }
        store(q->res);
    }
    fclose(out);
}
