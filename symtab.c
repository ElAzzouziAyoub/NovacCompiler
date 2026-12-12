#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "symtab.h"

extern int yylineno;
int errors = 0, level = 0;
static Symbol table[500]; static int nsym = 0, mark = 0;
static const char *type_names[] = { "?", "int", "bool", "void" };
static const char *kind_names[] = { "une variable", "un tableau", "une fonction" };

void error(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    printf("Ligne %d : ", yylineno); vprintf(fmt, ap); printf("\n");
    va_end(ap); errors++;
}

/* cherche depuis la fin : les locales cachent les globales */
Symbol *lookup(const char *name) {
    for (int i = nsym - 1; i >= 0; i--) if (!strcmp(table[i].name, name)) return &table[i];
    return NULL;
}

Symbol *declare(char *name, int kind, int type, int size) {
    Symbol *s = lookup(name);
    if (s && s->level == level) { error("Erreur semantique : '%s' deja declare", name); return s; }
    if (type == T_VOID && kind != K_FUNC) error("Erreur semantique : '%s' ne peut pas etre void", name);
    s = &table[nsym++];
    s->name = name; s->kind = kind; s->type = type; s->size = size; s->level = level; s->nparams = 0;
    return s;
}

/* utilisation d'un nom : il doit exister et etre de la bonne sorte */
Symbol *use(const char *name, int kind) {
    Symbol *s = lookup(name);
    if (!s)               { error("Erreur semantique : '%s' non declare", name); return NULL; }
    if (s->kind != kind)  { error("Erreur semantique : '%s' n'est pas %s", name, kind_names[kind]); return NULL; }
    return s;
}

void enter_scope(void) { level = 1; mark = nsym; }
void leave_scope(void) { level = 0; nsym = mark; }     /* on oublie les locales */

void check_type(int got, int want, const char *where) {
    if (got != T_ERR && want != T_ERR && got != want)
        error("Erreur semantique : %s : type %s attendu, %s trouve", where, type_names[want], type_names[got]);
}
