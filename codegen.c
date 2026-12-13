/* =====================================================
   5. GENERATION DE CODE RISC-V (format du simulateur RARS)
   -----------------------------------------------------
   Idee : chaque quadruplet est traduit seul, toujours de la meme facon :
       1. charger les operandes dans les registres t0 et t1
       2. calculer dans t0
       3. ranger t0 dans la variable resultat
   Toutes les valeurs vivent en memoire (pas d'allocation de registres).

   Ou sont les variables ?
     - globales                          -> section .data, etiquette v_nom
     - parametres, locales, temporaires  -> dans la pile, a l'adresse fp + decalage

   Cadre de pile d'une fonction :
        fp + 4*k  : arguments (empiles par l'appelant)
        fp - 4    : ra sauvegarde (adresse de retour)
        fp - 8    : ancien fp
        fp - 12.. : locales et temporaires

   Appels systeme (ecall, numero dans a7) :
        1 = afficher un entier   4 = afficher une chaine   5 = lire un entier
       11 = afficher un caractere   10 = quitter
   ===================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "ir.h"

static FILE *out;

/* ecrit une instruction : instr("add  t0, t0, t1") */
static void instr(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(out, "    ");
    vfprintf(out, fmt, ap);
    fprintf(out, "\n");
    va_end(ap);
}

static int is_number(const char *x) {
    return isdigit(x[0]) || (x[0] == '-' && isdigit(x[1]));
}

/* ---------- les variables de la fonction en cours : nom -> decalage par rapport a fp ---------- */
typedef struct { char name[64]; int offset; } Slot;
static Slot slots[500];
static int  nslots;
static int  frame_size;                   /* taille du cadre de pile, en octets */

static int find_slot(const char *name) {  /* -1 si ce n'est pas une variable de la pile */
    for (int i = 0; i < nslots; i++)
        if (strcmp(slots[i].name, name) == 0) return i;
    return -1;
}

static void add_slot(const char *name, int offset) {
    strcpy(slots[nslots].name, name);
    slots[nslots].offset = offset;
    nslots++;
}

/* reserve 'words' mots sous fp pour la variable 'name' */
static void reserve(const char *name, int words) {
    frame_size += 4 * words;
    add_slot(name, -frame_size);
}

/* un temporaire (_t1, _t2...) recoit une place la premiere fois qu'on le voit */
static void reserve_temp(const char *name) {
    if (name[0] == '_' && find_slot(name) == -1) reserve(name, 1);
}

/* ---------- acces a la memoire ---------- */
static void load_address(const char *x) {          /* t2 = adresse de x */
    int i = find_slot(x);
    if (i >= 0) {                                   /* variable de la pile */
        instr("li   t3, %d", slots[i].offset);
        instr("add  t2, fp, t3");
    } else {                                        /* variable globale */
        instr("la   t2, v_%s", x);
    }
}

static void load(const char *reg, const char *x) { /* reg = valeur de x */
    if (is_number(x)) {
        instr("li   %s, %s", reg, x);
    } else {
        load_address(x);
        instr("lw   %s, 0(t2)", reg);
    }
}

static void store(const char *x) {                 /* x = t0 */
    load_address(x);
    instr("sw   t0, 0(t2)");
}

static void print_newline(void) {
    instr("li   a0, 10");                           /* 10 = code du caractere '\n' */
    instr("li   a7, 11");
    instr("ecall");
}

/* ---------- debut et fin de fonction ---------- */
static void prologue(int start) {
    /* 1er passage sur la fonction : on donne une place a chaque variable */
    nslots = 0;
    frame_size = 8;                                 /* ra et ancien fp */
    for (int i = start + 1; code[i].op != 'E'; i++) {
        Quad *q = &code[i];
        if (q->op == 'A') {                         /* parametre numero a (sur b) : au-dessus de fp */
            int num = atoi(q->a), count = atoi(q->b);
            add_slot(q->res, 4 * (count - 1 - num));
        }
        if (q->op == 'D') reserve(q->res, atoi(q->a));   /* locale de a mots */
        reserve_temp(q->res);
        reserve_temp(q->a);
        reserve_temp(q->b);
    }
    frame_size = (frame_size + 15) / 16 * 16;      /* la pile doit rester alignee sur 16 octets */

    fprintf(out, "\nf_%s:\n", code[start].res);
    instr("sw   ra, -4(sp)");                       /* sauver l'adresse de retour */
    instr("sw   fp, -8(sp)");                       /* sauver l'ancien fp         */
    instr("mv   fp, sp");
    instr("li   t3, %d", frame_size);
    instr("sub  sp, sp, t3");                       /* reserver le cadre          */
}

static void epilogue(const char *name) {
    fprintf(out, "f_%s_ret:\n", name);              /* tous les return sautent ici */
    instr("lw   ra, -4(fp)");
    instr("mv   t0, fp");
    instr("lw   fp, -8(fp)");
    instr("mv   sp, t0");
    instr("ret");
}

/* ---------- res = a op b  (ou res = op a) ---------- */
static void gen_operation(Quad *q) {
    load("t0", q->a);
    if (q->b[0]) load("t1", q->b);
    switch (q->op) {
        case '+': instr("add  t0, t0, t1"); break;
        case '-': instr("sub  t0, t0, t1"); break;
        case '*': instr("mul  t0, t0, t1"); break;
        case '/': instr("div  t0, t0, t1"); break;
        case '%': instr("rem  t0, t0, t1"); break;
        case '<': instr("slt  t0, t0, t1"); break;                            /* a < b         */
        case '>': instr("slt  t0, t1, t0"); break;                            /* b < a         */
        case 'l': instr("slt  t0, t1, t0"); instr("xori t0, t0, 1"); break;   /* a <= b : !(b < a) */
        case 'g': instr("slt  t0, t0, t1"); instr("xori t0, t0, 1"); break;   /* a >= b : !(a < b) */
        case 'e': instr("sub  t0, t0, t1"); instr("seqz t0, t0"); break;      /* a == b : a-b == 0 */
        case 'n': instr("sub  t0, t0, t1"); instr("snez t0, t0"); break;      /* a != b : a-b != 0 */
        case '&': instr("snez t0, t0"); instr("snez t1, t1"); instr("and  t0, t0, t1"); break;
        case '|': instr("or   t0, t0, t1"); instr("snez t0, t0"); break;
        case '!': instr("seqz t0, t0"); break;
        case 'm': instr("neg  t0, t0"); break;                                /* moins unaire  */
    }
    store(q->res);
}

/* ---------- traduction d'un quadruplet ---------- */
static void gen_quad(int i) {
    Quad *q = &code[i];
    switch (q->op) {
    case 'L':                                       /* L: */
        fprintf(out, "%s:\n", q->res);
        break;
    case 'G':                                       /* goto L */
        instr("j    %s", q->res);
        break;
    case 'F':                                       /* ifFalse a goto L */
        load("t0", q->a);
        instr("beqz t0, %s", q->res);
        break;
    case 'T':                                       /* ifTrue a goto L */
        load("t0", q->a);
        instr("bnez t0, %s", q->res);
        break;
    case 'p':                                       /* print a (entier) */
        load("a0", q->a);
        instr("li   a7, 1");
        instr("ecall");
        print_newline();
        break;
    case 's':                                       /* print "texte" */
        instr("la   a0, str%d", i);
        instr("li   a7, 4");
        instr("ecall");
        print_newline();
        break;
    case 'r':                                       /* read x */
        instr("li   a7, 5");
        instr("ecall");
        instr("mv   t0, a0");
        store(q->res);
        break;
    case 'P':                                       /* arg a : empiler a */
        load("t0", q->a);
        instr("addi sp, sp, -4");
        instr("sw   t0, 0(sp)");
        break;
    case 'C':                                       /* res = call f, n */
        instr("jal  f_%s", q->a);
        instr("addi sp, sp, %d", 4 * atoi(q->b));  /* retirer les n arguments */
        if (q->res[0]) {                            /* le resultat est dans a0 */
            instr("mv   t0, a0");
            store(q->res);
        }
        break;
    case 'R':                                       /* return a */
        if (q->a[0]) load("a0", q->a);
        instr("j    f_%s_ret", q->res);
        break;
    case 'X':                                       /* res = a[b] */
        load("t1", q->b);
        instr("slli t1, t1, 2");                    /* indice * 4 octets */
        load_address(q->a);
        instr("add  t2, t2, t1");
        instr("lw   t0, 0(t2)");
        store(q->res);
        break;
    case 'Y':                                       /* res[a] = b */
        load("t0", q->b);
        load("t1", q->a);
        instr("slli t1, t1, 2");
        load_address(q->res);
        instr("add  t2, t2, t1");
        instr("sw   t0, 0(t2)");
        break;
    default:                                        /* operations et copies */
        gen_operation(q);
    }
}

void gen_riscv(const char *filename) {
    out = fopen(filename, "w");

    /* ----- .data : les variables globales, puis les chaines a afficher ----- */
    fprintf(out, ".data\n");
    for (int i = 0; i < ncode; i++) {
        Quad *q = &code[i];
        if (q->op != 'g') continue;
        if (strcmp(q->a, "1") == 0) fprintf(out, "v_%s: .word %s\n", q->res, q->b);              /* variable */
        else                        fprintf(out, "v_%s: .space %d\n", q->res, 4 * atoi(q->a));   /* tableau  */
    }
    for (int i = 0; i < ncode; i++)
        if (code[i].op == 's') fprintf(out, "str%d: .asciz %s\n", i, code[i].a);   /* nom = numero du quadruplet */

    /* ----- .text : le point d'entree appelle main puis quitte ----- */
    fprintf(out, "\n.text\n.globl main\nmain:\n");
    instr("jal  f_main");
    instr("li   a7, 10");
    instr("ecall");

    /* ----- puis chaque quadruplet ----- */
    for (int i = 0; i < ncode; i++) {
        char op = code[i].op;
        if (op == 'f') { prologue(i); continue; }
        if (op == 'E') { epilogue(code[i].res); continue; }
        if (op == 'g' || op == 'A' || op == 'D') continue;   /* deja traites (.data, prologue) */
        if (!quad_reachable(i)) continue;                    /* code mort, d'apres le CFG       */

        char text[256];
        format_quad(i, text);
        fprintf(out, "    # %s\n", text);                    /* rappel du quadruplet en commentaire */
        gen_quad(i);
    }
    fclose(out);
}
