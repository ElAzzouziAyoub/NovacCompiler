#ifndef SYMTAB_H
#define SYMTAB_H
/* =====================================================
   3. ANALYSE SEMANTIQUE : table des symboles + types
   ===================================================== */
enum { T_ERR, T_INT, T_BOOL, T_VOID };     /* T_ERR : evite les erreurs en cascade */
enum { K_VAR, K_ARR, K_FUNC };             /* sortes de symboles                  */

typedef struct { char *s; int t; } Expr;   /* expression : nom du resultat + type */

typedef struct {
    char *name;
    int kind, type, size, level;           /* level 0 = global, 1 = local         */
    int nparams, ptypes[10];               /* pour les fonctions                  */
} Symbol;

extern int errors, level;
void    error(const char *fmt, ...);
Symbol *lookup(const char *name);
Symbol *declare(char *name, int kind, int type, int size);
Symbol *use(const char *name, int kind);
void    enter_scope(void);
void    leave_scope(void);
void    check_type(int got, int want, const char *where);
#endif
