/* =====================================================
   4. CODE INTERMEDIAIRE : traduction de l'AST annote en quadruplets
   -----------------------------------------------------
   gen_expr(e) emet le code de e et renvoie l'operande qui contient
   sa valeur : une constante, un nom de variable ou un temporaire _tN.
   Chaque instruction de controle reserve ses propres labels.
   Comme on dispose de l'arbre entier, les enfants sont traduits
   dans l'ordre voulu (ex. : l'increment du for apres le corps).
   ===================================================== */
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"
#include "ir.h"

static const char *cur_func;
static char *brk[50], *cnt[50]; static int nbrk = 0, ncnt = 0;   /* cibles de break / continue */

static char *num(int n) { char *s = malloc(16); sprintf(s, "%d", n); return s; }

static void gen_stmt(Ast *s);
static void gen_stmts(Ast *s) { for (; s; s = s->next) gen_stmt(s); }

static const char *gen_expr(Ast *e);

static const char *gen_call(Ast *e) {
    int n = 0;
    for (Ast *x = e->a; x; x = x->next, n++) {
        const char *v = gen_expr(x);
        emit('P', "", v, "");                         /* empiler l'argument */
    }
    const char *t = e->type == T_VOID ? "" : newtemp();
    emit('C', t, e->text, num(n));
    return t;
}

static const char *gen_expr(Ast *e) {
    const char *l, *r; char *t;
    switch (e->kind) {
    case AST_NUM:   return num(e->value);
    case AST_BOOL:  return e->value ? "1" : "0";
    case AST_ID:    return e->text;
    case AST_INDEX: l = gen_expr(e->a); t = newtemp(); emit('X', t, e->text, l); return t;
    case AST_CALL:  return gen_call(e);
    case AST_NOT:   l = gen_expr(e->a); t = newtemp(); emit('!', t, l, ""); return t;
    case AST_NEG:   l = gen_expr(e->a); t = newtemp(); emit('m', t, l, ""); return t;
    case AST_BINOP: l = gen_expr(e->a); r = gen_expr(e->b);
                    t = newtemp(); emit(e->value, t, l, r); return t;
    default:        return "";
    }
}

static void gen_decl(Ast *d, int global) {
    const char *size = num(d->kind == AST_ARRDECL ? d->value : 1);
    const char *init = d->a ? gen_expr(d->a) : "0";
    if (global) emit('g', d->text, size, init);          /* constante, verifie en semantique */
    else {
        emit('D', d->text, size, "");
        if (d->kind == AST_VARDECL) emit('=', d->text, init, "");
    }
}

static void gen_assign(Ast *s) {
    Ast *t = s->a;
    if (t->kind == AST_ID) { const char *v = gen_expr(s->b); emit('=', t->text, v, ""); }
    else { const char *i = gen_expr(t->a), *v = gen_expr(s->b); emit('Y', t->text, i, v); }
}

static void gen_stmt(Ast *s) {
    const char *c; char *l1, *l2, *l3;
    switch (s->kind) {
    case AST_VARDECL: case AST_ARRDECL: gen_decl(s, 0); break;
    case AST_ASSIGN:    gen_assign(s); break;
    case AST_CALL:      gen_call(s); break;
    case AST_PRINT:     c = gen_expr(s->a); emit('p', "", c, ""); break;
    case AST_PRINT_STR: emit('s', "", s->text, ""); break;
    case AST_READ:      emit('r', s->a->text, "", ""); break;
    case AST_RETURN:    c = s->a ? gen_expr(s->a) : ""; emit('R', cur_func, c, ""); break;
    case AST_BREAK:     emit('G', brk[nbrk-1], "", ""); break;
    case AST_CONTINUE:  emit('G', cnt[ncnt-1], "", ""); break;
    case AST_BLOCK:     gen_stmts(s->a); break;

    case AST_IF:        /* ifFalse c goto L1 ; alors ; [goto L2 ; L1: sinon ; L2:] */
        c = gen_expr(s->a);
        l1 = newlabel(); emit('F', l1, c, "");
        gen_stmt(s->b);
        if (!s->c) { emit('L', l1, "", ""); break; }
        l2 = newlabel(); emit('G', l2, "", "");
        emit('L', l1, "", "");
        gen_stmt(s->c);
        emit('L', l2, "", "");
        break;

    case AST_WHILE:     /* L1: ifFalse c goto L2 ; corps ; goto L1 ; L2: */
        l1 = newlabel(); l2 = newlabel();
        emit('L', l1, "", "");
        c = gen_expr(s->a); emit('F', l2, c, "");
        brk[nbrk++] = l2; cnt[ncnt++] = l1;
        gen_stmt(s->b);
        nbrk--; ncnt--;
        emit('G', l1, "", ""); emit('L', l2, "", "");
        break;

    case AST_DO:        /* L1: corps ; L2: ifTrue c goto L1 ; L3: */
        l1 = newlabel(); l2 = newlabel(); l3 = newlabel();
        emit('L', l1, "", "");
        brk[nbrk++] = l3; cnt[ncnt++] = l2;
        gen_stmt(s->a);
        nbrk--; ncnt--;
        emit('L', l2, "", "");
        c = gen_expr(s->b); emit('T', l1, c, "");
        emit('L', l3, "", "");
        break;

    case AST_FOR:       /* init ; L1: ifFalse c goto L3 ; corps ; L2: incr ; goto L1 ; L3: */
        gen_assign(s->a);
        l1 = newlabel(); l2 = newlabel(); l3 = newlabel();
        emit('L', l1, "", "");
        c = gen_expr(s->b); emit('F', l3, c, "");
        brk[nbrk++] = l3; cnt[ncnt++] = l2;
        gen_stmt(s->d);
        nbrk--; ncnt--;
        emit('L', l2, "", "");
        gen_assign(s->c);
        emit('G', l1, "", ""); emit('L', l3, "", "");
        break;

    case AST_SWITCH: {  /* tous les tests d'abord, puis les corps a la suite (on "tombe" sans break) */
        int n = 0, i;
        for (Ast *k = s->b; k; k = k->next) n++;
        char **lab = malloc((n + 1) * sizeof *lab);
        char *end = newlabel();
        const char *dflt = end;
        c = gen_expr(s->a);
        i = 0;
        for (Ast *k = s->b; k; k = k->next, i++) {
            lab[i] = newlabel();
            if (k->kind == AST_DEFAULT) { dflt = lab[i]; continue; }
            char *t = newtemp();
            emit('e', t, c, num(k->value));
            emit('T', lab[i], t, "");
        }
        emit('G', dflt, "", "");
        brk[nbrk++] = end;                        /* continue garde la cible de la boucle */
        i = 0;
        for (Ast *k = s->b; k; k = k->next, i++) { emit('L', lab[i], "", ""); gen_stmts(k->a); }
        nbrk--;
        emit('L', end, "", "");
        free(lab);
        break;
    }
    default: break;
    }
}

static void gen_func(Ast *f) {
    int np = 0, i = 0;
    for (Ast *p = f->a; p; p = p->next) np++;
    emit('f', f->text, "", "");
    for (Ast *p = f->a; p; p = p->next, i++) emit('A', p->text, num(i), num(np));
    cur_func = f->text;
    gen_stmts(f->b->a);
    emit('E', f->text, "", "");
}

void gen_ir(Ast *prog) {
    for (Ast *it = prog->a; it; it = it->next)
        if (it->kind == AST_FUNC) gen_func(it); else gen_decl(it, 1);
}
