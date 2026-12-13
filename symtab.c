#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "symtab.h"

extern int yylineno;
int errors = 0, level = 0;

/* la table contient des pointeurs : un symbole sorti de portee reste valide,
   car l'AST annote (champ binding) continue de pointer dessus */
static Symbol *table[500]; static int nsym = 0, mark = 0;
static const char *type_names[] = { "?", "int", "bool", "void" };
static const char *kind_names[] = { "une variable", "un tableau", "une fonction" };

const char *type_name(int t) { return type_names[t]; }

static void report(int line, const char *fmt, va_list ap) {
    printf("Ligne %d : ", line); vprintf(fmt, ap); printf("\n");
}
void error(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); report(yylineno, fmt, ap); va_end(ap); errors++;
}
void error_at(int line, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); report(line, fmt, ap); va_end(ap); errors++;
}
void warning_at(int line, const char *fmt, ...) {          /* ne bloque pas la compilation */
    va_list ap; va_start(ap, fmt); printf("Attention : "); report(line, fmt, ap); va_end(ap);
}

/* cherche depuis la fin : les locales cachent les globales */
Symbol *lookup(const char *name) {
    for (int i = nsym - 1; i >= 0; i--) if (!strcmp(table[i]->name, name)) return table[i];
    return NULL;
}

Symbol *declare(char *name, int kind, int type, int size, int line) {
    Symbol *s = lookup(name);
    if (s && s->level == level) { error_at(line, "Erreur semantique : '%s' deja declare", name); return s; }
    if (type == T_VOID && kind != K_FUNC) error_at(line, "Erreur semantique : '%s' ne peut pas etre void", name);
    s = calloc(1, sizeof *s);
    s->name = name; s->kind = kind; s->type = type; s->size = size; s->level = level;
    table[nsym++] = s;
    return s;
}

/* utilisation d'un nom : il doit exister et etre de la bonne sorte */
Symbol *use(const char *name, int kind, int line) {
    Symbol *s = lookup(name);
    if (!s)              { error_at(line, "Erreur semantique : '%s' non declare", name); return NULL; }
    if (s->kind != kind) { error_at(line, "Erreur semantique : '%s' n'est pas %s", name, kind_names[kind]); return NULL; }
    return s;
}

void enter_scope(void) { level = 1; mark = nsym; }
void leave_scope(void) { level = 0; nsym = mark; }     /* les locales ne sont plus visibles */

void check_type(int got, int want, const char *where, int line) {
    if (got != T_ERR && want != T_ERR && got != want)
        error_at(line, "Erreur semantique : %s : type %s attendu, %s trouve", where, type_names[want], type_names[got]);
}
