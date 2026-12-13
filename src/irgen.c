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

static char *num(int n) {                /* entier -> texte */
    char *s = malloc(16);
    sprintf(s, "%d", n);
    return s;
}

/* Le prefixe rend les globales distinctes des locales portant le meme nom. */
static char *variable(const Ast *node) {
    return node->binding->level ? node->text : node->binding->ir_name;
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
    char *t = newtemp();
    emit('C', t, e->text, num(n));
    return t;
}

static char *gen_expr(Ast *e) {
    char *a, *b, *t;
    switch (e->kind) {
    case AST_NUM:  return num(e->value);
    case AST_BOOL: return num(e->value);        /* true = 1, false = 0 */
    case AST_ID:   return variable(e);
    case AST_CALL: return gen_call(e);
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
        if (a[0] == '@') {
            /* L'operande droit peut appeler une fonction qui modifie la globale. */
            t = newtemp();
            emit('=', t, a, "");
            a = t;
        }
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
    char *init = d->a ? gen_expr(d->a) : "0";
    if (global) {
        emit('g', d->text, init, "");
    } else {
        emit('D', d->text, "", "");
        emit('=', d->text, init, "");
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
        <corps>
        goto Ldebut
   Lfin:                                                           */
static void gen_while(Ast *s) {
    char *l_start = newlabel();
    char *l_end   = newlabel();
    emit('L', l_start, "", "");
    char *c = gen_expr(s->a);
    emit('F', l_end, c, "");

    gen_stmt(s->b);
    emit('G', l_start, "", "");
    emit('L', l_end, "", "");
}

static void gen_stmt(Ast *s) {
    char *v;
    switch (s->kind) {
    case AST_VARDECL:   gen_decl(s, 0); break;
    case AST_ASSIGN:    v = gen_expr(s->b); emit('=', variable(s->a), v, ""); break;
    case AST_CALL:      gen_call(s); break;
    case AST_PRINT:     v = gen_expr(s->a); emit('p', "", v, ""); break;
    case AST_READ:      emit('r', variable(s->a), "", ""); break;
    case AST_RETURN:
        v = gen_expr(s->a);
        emit('R', cur_func, v, "");
        break;
    case AST_BLOCK:     gen_stmts(s->a); break;
    case AST_IF:        gen_if(s); break;
    case AST_WHILE:     gen_while(s); break;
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
