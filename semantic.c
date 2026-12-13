/* =====================================================
   3. ANALYSE SEMANTIQUE : parcours de l'AST
   -----------------------------------------------------
   - resout chaque nom dans la table des symboles  -> champ binding
   - calcule le type de chaque expression           -> champ type
     (attribut synthetise : le type d'un noeud vient de ses enfants)
   - signale les erreurs avec la ligne du noeud
   En sortie : un AST annote, ou des diagnostics.
   ===================================================== */
#include <stdio.h>
#include "ast.h"
#include "ir.h"                                  /* opname */

static Symbol *cur_func = NULL;      /* fonction en cours (pour verifier les return)        */
static int in_loop = 0;              /* > 0 si on est dans une boucle   (continue permis)   */
static int in_loop_or_switch = 0;    /* > 0 dans une boucle ou un switch (break permis)     */

static int  check_expr(Ast *e);
static void check_stmt(Ast *s);
static void check_stmts(Ast *s) {    /* une liste d'instructions */
    while (s) {
        check_stmt(s);
        s = s->next;
    }
}

/* annote le noeud avec son type, et renvoie ce type */
static int set_type(Ast *e, int t) {
    e->type = t;
    return t;
}

static void check_cond(Ast *c, const char *where) {
    check_type(check_expr(c), T_BOOL, where, c->line);
}

static void check_index(Symbol *s, Ast *i) {
    check_type(check_expr(i), T_INT, "indice de tableau", i->line);
    if (s && i->kind == AST_NUM && i->value >= s->size)
        error_at(i->line, "Erreur semantique : indice %d hors limites pour '%s' (taille %d)", i->value, s->name, s->size);
}

/* appel : le nombre et le type des arguments doivent correspondre a la declaration */
static int check_call(Ast *e) {
    Symbol *f = use(e->text, K_FUNC, e->line);
    e->binding = f;

    int n = 0;                                    /* nombre d'arguments */
    for (Ast *arg = e->a; arg; arg = arg->next) {
        int t = check_expr(arg);
        if (f && n < f->nparams) check_type(t, f->ptypes[n], "argument", arg->line);
        n++;
    }
    if (!f) return set_type(e, T_ERR);
    if (n != f->nparams)
        error_at(e->line, "Erreur semantique : '%s' attend %d argument(s), %d donne(s)", e->text, f->nparams, n);
    return set_type(e, f->type);
}

static int check_expr(Ast *e) {
    switch (e->kind) {
    case AST_NUM:  return set_type(e, T_INT);
    case AST_BOOL: return set_type(e, T_BOOL);
    case AST_ID: {
        Symbol *s = use(e->text, K_VAR, e->line);
        e->binding = s;
        return set_type(e, s ? s->type : T_ERR);
    }
    case AST_INDEX: {
        Symbol *s = use(e->text, K_ARR, e->line);
        e->binding = s;
        check_index(s, e->a);
        return set_type(e, s ? s->type : T_ERR);
    }
    case AST_CALL:
        if (check_call(e) == T_VOID) {
            error_at(e->line, "Erreur semantique : fonction void utilisee comme valeur");
            return set_type(e, T_ERR);
        }
        return e->type;
    case AST_NOT:
        check_type(check_expr(e->a), T_BOOL, "operateur !", e->line);
        return set_type(e, T_BOOL);
    case AST_NEG:
        check_type(check_expr(e->a), T_INT, "moins unaire", e->line);
        return set_type(e, T_INT);
    case AST_BINOP: {
        int l = check_expr(e->a), r = check_expr(e->b), in, out;
        switch (e->value) {
            case '+': case '-': case '*': case '/': case '%': in = T_INT;  out = T_INT;  break;
            case '<': case '>': case 'l': case 'g':           in = T_INT;  out = T_BOOL; break;
            case 'e': case 'n':                               in = l;      out = T_BOOL; break;  /* memes types */
            default:  /* && || */                             in = T_BOOL; out = T_BOOL; break;
        }
        char where[32]; sprintf(where, "operateur %s", opname(e->value));
        check_type(l, in, where, e->line);
        check_type(r, in, where, e->line);
        return set_type(e, out);
    }
    default: return T_ERR;
    }
}

static void check_decl(Ast *d) {
    int kind = d->kind == AST_ARRDECL ? K_ARR : K_VAR;
    int size = kind == K_ARR ? d->value : 1;
    if (size < 1) error_at(d->line, "Erreur semantique : taille de tableau invalide");
    int t = d->a ? check_expr(d->a) : T_ERR;          /* l'initialisation avant la declaration */
    d->binding = declare(d->text, kind, d->decl_type, size, d->line);
    if (d->a) {
        check_type(t, d->decl_type, "initialisation", d->line);
        if (level == 0 && d->a->kind != AST_NUM && d->a->kind != AST_BOOL)
            error_at(d->line, "Erreur semantique : une globale doit etre initialisee par une constante");
    }
}

static void check_assign(Ast *s) {
    Ast *t = s->a;
    int vt = check_expr(s->b);                        /* verifie la droite meme si la cible manque */
    Symbol *v;
    if (t->kind == AST_ID) v = use(t->text, K_VAR, t->line);
    else                 { v = use(t->text, K_ARR, t->line); check_index(v, t->a); }
    t->binding = v;
    t->type = v ? v->type : T_ERR;
    if (v) check_type(vt, v->type, "affectation", s->line);
}

static void check_stmt(Ast *s) {
    switch (s->kind) {
    case AST_VARDECL: case AST_ARRDECL: check_decl(s);   break;
    case AST_ASSIGN:                    check_assign(s); break;
    case AST_CALL:                      check_call(s);   break;   /* un appel void est permis ici */
    case AST_PRINT:                     check_expr(s->a); break;
    case AST_PRINT_STR:                 break;
    case AST_READ: {
        Symbol *v = use(s->a->text, K_VAR, s->line);
        s->a->binding = v;
        if (v) { s->a->type = v->type; check_type(v->type, T_INT, "read", s->line); }
        break;
    }
    case AST_RETURN:
        if (!cur_func) break;
        if (!s->a) {
            if (cur_func->type != T_VOID)
                error_at(s->line, "Erreur semantique : return sans valeur dans '%s'", cur_func->name);
        } else
            check_type(check_expr(s->a), cur_func->type, "return", s->line);
        break;
    case AST_BREAK:
        if (!in_loop_or_switch) error_at(s->line, "Erreur semantique : break hors d'une boucle ou d'un switch");
        break;
    case AST_CONTINUE:
        if (!in_loop) error_at(s->line, "Erreur semantique : continue hors d'une boucle");
        break;
    case AST_IF:
        check_cond(s->a, "condition du if");
        check_stmt(s->b);
        if (s->c) check_stmt(s->c);
        break;
    case AST_WHILE:
        check_cond(s->a, "condition du while");
        in_loop++; in_loop_or_switch++;
        check_stmt(s->b);
        in_loop--; in_loop_or_switch--;
        break;
    case AST_DO:
        in_loop++; in_loop_or_switch++;
        check_stmt(s->a);
        in_loop--; in_loop_or_switch--;
        check_cond(s->b, "condition du do-while");
        break;
    case AST_FOR:
        check_assign(s->a);
        check_cond(s->b, "condition du for");
        check_assign(s->c);
        in_loop++; in_loop_or_switch++;
        check_stmt(s->d);
        in_loop--; in_loop_or_switch--;
        break;
    case AST_SWITCH:
        check_type(check_expr(s->a), T_INT, "switch", s->line);
        in_loop_or_switch++;
        for (Ast *c = s->b; c; c = c->next) {
            /* on compare ce case avec tous ceux d'avant */
            for (Ast *before = s->b; before != c; before = before->next) {
                if (c->kind == AST_CASE && before->kind == AST_CASE && before->value == c->value)
                    error_at(c->line, "Erreur semantique : case %d en double", c->value);
            }
            check_stmts(c->a);
        }
        in_loop_or_switch--;
        break;
    case AST_BLOCK: check_stmts(s->a); break;
    default: break;
    }
}

static void check_func(Ast *f) {
    Symbol *s = declare(f->text, K_FUNC, f->decl_type, 0, f->line);
    f->binding = s;
    int n = 0;
    for (Ast *p = f->a; p; p = p->next) {
        if (n == 10) { error_at(p->line, "Erreur semantique : trop de parametres"); break; }
        s->ptypes[n++] = p->decl_type;
    }
    s->nparams = n;                         /* declaree avant le corps : la recursivite marche */

    cur_func = s;
    enter_scope();
    for (Ast *p = f->a; p; p = p->next) p->binding = declare(p->text, K_VAR, p->decl_type, 1, p->line);
    check_stmts(f->b->a);
    leave_scope();
    cur_func = NULL;
}

void check_program(Ast *prog) {
    for (Ast *it = prog->a; it; it = it->next)
        if (it->kind == AST_FUNC) check_func(it); else check_decl(it);

    Symbol *m = lookup("main");
    if (!m || m->kind != K_FUNC) error("Erreur semantique : fonction main manquante");
    else if (m->nparams)         error("Erreur semantique : main ne prend pas de parametres");
}

/* apres la construction du CFG (cfg.c) : une fonction non void
   ne doit pas pouvoir atteindre sa fin sans return */
void check_returns(Ast *prog) {
    for (Ast *it = prog->a; it; it = it->next)
        if (it->kind == AST_FUNC && it->decl_type != T_VOID && func_falls_off(it->text))
            warning_at(it->line, "la fonction '%s' peut se terminer sans return", it->text);
}
