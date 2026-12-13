#ifndef SYMTAB_H
#define SYMTAB_H
/* =====================================================
   3. ANALYSE SEMANTIQUE : table des symboles + types
   ===================================================== */
enum { T_ERR, T_INT, T_BOOL, T_VOID };     /* T_ERR : evite les erreurs en cascade */
enum { K_VAR, K_ARR, K_FUNC };             /* sortes de symboles                  */

typedef struct {
    char *name;
    int kind, type, size, level;           /* level 0 = global, 1 = local         */
    int nparams, ptypes[10];               /* pour les fonctions                  */
} Symbol;

extern int errors, level;
void    error(const char *fmt, ...);                 /* ligne courante du lexer */
void    error_at(int line, const char *fmt, ...);    /* ligne d'un noeud de l'AST */
void    warning_at(int line, const char *fmt, ...);
const char *type_name(int t);
Symbol *lookup(const char *name);
Symbol *declare(char *name, int kind, int type, int size, int line);
Symbol *use(const char *name, int kind, int line);
void    enter_scope(void);
void    leave_scope(void);
void    check_type(int got, int want, const char *where, int line);
#endif
