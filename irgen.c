/* =====================================================
   4. CODE INTERMEDIAIRE : traduction de l'AST annote en quadruplets
   -----------------------------------------------------
   gen_expr(e)  emet le code qui calcule l'expression e, et renvoie
                l'endroit ou se trouve le resultat : une constante ("5"),
                une variable ("x") ou un temporaire ("_t3").
   gen_stmt(s)  emet le code d'une instruction. Les instructions de
                controle (if, while...) creent leurs labels et leurs sauts.
   ===================================================== */
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"
#include "ir.h"

static char *cur_func;                   /* pour les return */

/* labels de sortie (break) et de tour suivant (continue) des boucles en cours */
static char *break_label[50];    static int nbreak = 0;
static char *continue_label[50]; static int ncontinue = 0;

static char *num(int n) {                /* entier -> texte */
    char *s = malloc(16);
    sprintf(s, "%d", n);
    return s;
}

static void gen_stmt(Ast *s);
static char *gen_expr(Ast *e);

static void gen_stmts(Ast *s) {          /* une liste d'instructions */
    while (s) {
        gen_stmt(s);
        s = s->next;
    }
}

/* ---------- expressions ---------- */
static char *gen_call(Ast *e) {          /* arg x1 ; arg x2 ; t = call f, 2 */
    int n = 0;
    for (Ast *arg = e->a; arg; arg = arg->next) {
        char *v = gen_expr(arg);
        emit('P', "", v, "");
        n++;
    }
    char *t = "";
    if (e->type != T_VOID) t = newtemp();    /* une fonction void ne renvoie rien */
    emit('C', t, e->text, num(n));
    return t;
}

static char *gen_expr(Ast *e) {
    char *a, *b, *t;
    switch (e->kind) {
    case AST_NUM:  return num(e->value);
    case AST_BOOL: return num(e->value);        /* true = 1, false = 0 */
    case AST_ID:   return e->text;
    case AST_CALL: return gen_call(e);
    case AST_INDEX:                              /* t = tab[i] */
        a = gen_expr(e->a);
        t = newtemp();
        emit('X', t, e->text, a);
        return t;
    case AST_NOT:                                /* t = !a */
        a = gen_expr(e->a);
        t = newtemp();
        emit('!', t, a, "");
        return t;
    case AST_NEG:                                /* t = -a */
        a = gen_expr(e->a);
        t = newtemp();
        emit('m', t, a, "");
        return t;
    case AST_BINOP:                              /* t = a op b */
        a = gen_expr(e->a);
        b = gen_expr(e->b);
        t = newtemp();
        emit(e->value, t, a, b);
        return t;
    default:
        return "";
    }
}

/* ---------- declarations et affectations ---------- */
static void gen_decl(Ast *d, int global) {
    char *size = num(1);
    if (d->kind == AST_ARRDECL) size = num(d->value);
    char *init = "0";
    if (d->a) init = gen_expr(d->a);

    if (global) {
        emit('g', d->text, size, init);          /* global x[taille] = valeur */
    } else {
        emit('D', d->text, size, "");            /* local x[taille]           */
        if (d->kind == AST_VARDECL) emit('=', d->text, init, "");
    }
}

static void gen_assign(Ast *s) {
    Ast *target = s->a;
    if (target->kind == AST_ID) {                /* x = v */
        char *v = gen_expr(s->b);
        emit('=', target->text, v, "");
    } else {                                     /* tab[i] = v */
        char *i = gen_expr(target->a);
        char *v = gen_expr(s->b);
        emit('Y', target->text, i, v);
    }
}

/* ---------- instructions de controle ---------- */

/*      ifFalse c goto Lsinon
        <alors>
        goto Lfin
   Lsinon:
        <sinon>
   Lfin:                          (sans else : pas de goto ni de Lfin) */
static void gen_if(Ast *s) {
    char *c = gen_expr(s->a);
    char *l_else = newlabel();
    emit('F', l_else, c, "");
    gen_stmt(s->b);
    if (s->c == NULL) {
        emit('L', l_else, "", "");
        return;
    }
    char *l_end = newlabel();
    emit('G', l_end, "", "");
    emit('L', l_else, "", "");
    gen_stmt(s->c);
    emit('L', l_end, "", "");
}

/* Ldebut:
        ifFalse c goto Lfin
        <corps>                   break -> Lfin, continue -> Ldebut
        goto Ldebut
   Lfin:                                                           */
static void gen_while(Ast *s) {
    char *l_start = newlabel();
    char *l_end   = newlabel();
    emit('L', l_start, "", "");
    char *c = gen_expr(s->a);
    emit('F', l_end, c, "");

    break_label[nbreak++] = l_end;
    continue_label[ncontinue++] = l_start;
    gen_stmt(s->b);
    nbreak--;
    ncontinue--;

    emit('G', l_start, "", "");
    emit('L', l_end, "", "");
}

/* Ldebut:
        <corps>                   break -> Lfin, continue -> Ltest
   Ltest:
        ifTrue c goto Ldebut
   Lfin:                                                           */
static void gen_do(Ast *s) {
    char *l_start = newlabel();
    char *l_test  = newlabel();
    char *l_end   = newlabel();
    emit('L', l_start, "", "");

    break_label[nbreak++] = l_end;
    continue_label[ncontinue++] = l_test;
    gen_stmt(s->a);
    nbreak--;
    ncontinue--;

    emit('L', l_test, "", "");
    char *c = gen_expr(s->b);
    emit('T', l_start, c, "");
    emit('L', l_end, "", "");
}

/*      <init>
   Ltest:
        ifFalse c goto Lfin
        <corps>                   break -> Lfin, continue -> Lincr
   Lincr:
        <increment>
        goto Ltest
   Lfin:
   L'increment est ecrit AVANT le corps dans le source, mais grace a l'arbre
   on le traduit simplement APRES.                                 */
static void gen_for(Ast *s) {
    gen_assign(s->a);
    char *l_test = newlabel();
    char *l_incr = newlabel();
    char *l_end  = newlabel();
    emit('L', l_test, "", "");
    char *c = gen_expr(s->b);
    emit('F', l_end, c, "");

    break_label[nbreak++] = l_end;
    continue_label[ncontinue++] = l_incr;
    gen_stmt(s->d);                              /* le corps...       */
    nbreak--;
    ncontinue--;

    emit('L', l_incr, "", "");
    gen_assign(s->c);                            /* ...puis l'increment */
    emit('G', l_test, "", "");
    emit('L', l_end, "", "");
}

/*      t1 = x == 1 ; ifTrue t1 goto Lcase1      (un test par case)
        t2 = x == 2 ; ifTrue t2 goto Lcase2
        goto Ldefault                            (ou Lfin s'il n'y a pas de default)
   Lcase1: <corps 1>                             sans break, on continue
   Lcase2: <corps 2>                             dans le case suivant, comme en C
   Ldefault: <corps default>
   Lfin:                                         break -> Lfin             */
static void gen_switch(Ast *s) {
    char *x = gen_expr(s->a);
    char *l_end = newlabel();
    char *l_default = l_end;

    /* 1. les tests. Le label de chaque case est garde dans son noeud (champ text). */
    for (Ast *k = s->b; k; k = k->next) {
        k->text = newlabel();
        if (k->kind == AST_DEFAULT) {
            l_default = k->text;
        } else {
            char *t = newtemp();
            emit('e', t, x, num(k->value));
            emit('T', k->text, t, "");
        }
    }
    emit('G', l_default, "", "");

    /* 2. les corps, les uns a la suite des autres */
    break_label[nbreak++] = l_end;           /* pas de continue : il vise la boucle autour */
    for (Ast *k = s->b; k; k = k->next) {
        emit('L', k->text, "", "");
        gen_stmts(k->a);
    }
    nbreak--;
    emit('L', l_end, "", "");
}

static void gen_stmt(Ast *s) {
    char *v;
    switch (s->kind) {
    case AST_VARDECL:
    case AST_ARRDECL:   gen_decl(s, 0); break;
    case AST_ASSIGN:    gen_assign(s); break;
    case AST_CALL:      gen_call(s); break;
    case AST_PRINT:     v = gen_expr(s->a); emit('p', "", v, ""); break;
    case AST_PRINT_STR: emit('s', "", s->text, ""); break;
    case AST_READ:      emit('r', s->a->text, "", ""); break;
    case AST_RETURN:
        v = "";
        if (s->a) v = gen_expr(s->a);
        emit('R', cur_func, v, "");
        break;
    case AST_BREAK:     emit('G', break_label[nbreak - 1], "", ""); break;
    case AST_CONTINUE:  emit('G', continue_label[ncontinue - 1], "", ""); break;
    case AST_BLOCK:     gen_stmts(s->a); break;
    case AST_IF:        gen_if(s); break;
    case AST_WHILE:     gen_while(s); break;
    case AST_DO:        gen_do(s); break;
    case AST_FOR:       gen_for(s); break;
    case AST_SWITCH:    gen_switch(s); break;
    default: break;
    }
}

/* ---------- fonctions et programme ---------- */
static void gen_func(Ast *f) {
    int nparams = 0;
    for (Ast *p = f->a; p; p = p->next) nparams++;

    emit('f', f->text, "", "");                  /* func f              */
    int i = 0;
    for (Ast *p = f->a; p; p = p->next) {        /* param x (numero i)  */
        emit('A', p->text, num(i), num(nparams));
        i++;
    }
    cur_func = f->text;
    gen_stmts(f->b->a);                          /* le corps            */
    emit('E', f->text, "", "");                  /* endfunc f           */
}

void gen_ir(Ast *prog) {
    for (Ast *item = prog->a; item; item = item->next) {
        if (item->kind == AST_FUNC) gen_func(item);
        else                        gen_decl(item, 1);   /* variable globale */
    }
}
