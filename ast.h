#ifndef AST_H
#define AST_H
/* =====================================================
   2. ARBRE SYNTAXIQUE ABSTRAIT (AST)
   -----------------------------------------------------
   Le parser (parser.y) ne fait que construire cet arbre.
   L'analyse semantique (semantic.c) le parcourt et l'ANNOTE
   (champs type et binding), puis irgen.c le traduit en quadruplets.

   Enfants de chaque sorte de noeud (next chaine les listes) :
     PROGRAM          a = premier element (declaration ou fonction)
     VARDECL          text = nom, decl_type, a = initialisation ou NULL
     ARRDECL          text = nom, decl_type, value = taille
     FUNC             text = nom, decl_type = type de retour, a = 1er PARAM, b = BLOCK
     PARAM            text = nom, decl_type
     BLOCK            a = premiere instruction
     ASSIGN           a = cible (ID ou INDEX), b = expression
     PRINT            a = expression          PRINT_STR   text = chaine
     READ             a = ID                  RETURN      a = expression ou NULL
     BREAK, CONTINUE  -
     IF               a = condition, b = alors, c = sinon ou NULL
     WHILE            a = condition, b = corps
     DO               a = corps, b = condition
     FOR              a = init, b = condition, c = increment, d = corps
     SWITCH           a = expression, b = premier CASE / DEFAULT
     CASE             value = constante, a = premiere instruction
     DEFAULT          a = premiere instruction
     NUM, BOOL        value
     ID               text
     INDEX            text = tableau, a = indice
     CALL             text = fonction, a = premier argument
     BINOP            value = operateur (+ - * / % < > l g e n & |), a, b
     NOT, NEG         a
   ===================================================== */
#include "symtab.h"

typedef enum {
    /* programme et declarations */
    AST_PROGRAM, AST_VARDECL, AST_ARRDECL, AST_FUNC, AST_PARAM,
    /* instructions */
    AST_BLOCK, AST_ASSIGN, AST_PRINT, AST_PRINT_STR, AST_READ, AST_RETURN,
    AST_BREAK, AST_CONTINUE, AST_IF, AST_WHILE, AST_DO, AST_FOR,
    AST_SWITCH, AST_CASE, AST_DEFAULT,
    /* expressions (toujours en dernier : voir ast_is_expr) */
    AST_NUM, AST_BOOL, AST_ID, AST_INDEX, AST_CALL, AST_BINOP, AST_NOT, AST_NEG
} AstKind;

typedef struct Ast {
    AstKind kind;
    int     value;                       /* constante, operateur, taille, valeur du case */
    char   *text;                        /* nom ou chaine                                */
    int     decl_type;                   /* type ecrit dans une declaration              */
    struct Ast *a, *b, *c, *d, *next;
    int     line;                        /* position dans le source                      */

    /* annotations ajoutees par l'analyse semantique */
    int     type;                        /* type infere (T_ERR au depart)                */
    Symbol *binding;                     /* symbole auquel le nom est lie                */
} Ast;

Ast *ast_new(AstKind kind, int line);
Ast *ast_node(AstKind kind, int line, Ast *a, Ast *b, Ast *c);
Ast *ast_leaf(AstKind kind, int line, int value, char *text);
Ast *ast_decl(AstKind kind, int line, int type, char *name, int size, Ast *init);
Ast *ast_binop(char op, int line, Ast *a, Ast *b);
Ast *ast_append(Ast *list, Ast *x);      /* ajoute x a la fin de la liste chainee */
int  ast_is_expr(const Ast *n);
void ast_print(const Ast *n, int depth);
void ast_free(Ast *n);

extern Ast *ast_root;                    /* rempli par yyparse()                   */

void check_program(Ast *prog);           /* 3. ANALYSE SEMANTIQUE  (semantic.c)    */
void gen_ir(Ast *prog);                  /* 4. CODE INTERMEDIAIRE  (irgen.c)       */
void check_returns(Ast *prog);           /* apres le CFG : return manquant ?       */
#endif
