#include <stdio.h>
#include <stdlib.h>
#include "ast.h"
#include "ir.h"

Ast *ast_root = NULL;

Ast *ast_new(AstKind kind, int line) {
    Ast *n = calloc(1, sizeof *n);
    n->kind = kind; n->line = line;
    n->type = T_ERR; n->binding = NULL;          /* pas encore annote */
    return n;
}

Ast *ast_node(AstKind kind, int line, Ast *a, Ast *b, Ast *c) {
    Ast *n = ast_new(kind, line);
    n->a = a; n->b = b; n->c = c;
    return n;
}

Ast *ast_leaf(AstKind kind, int line, int value, char *text) {
    Ast *n = ast_new(kind, line);
    n->value = value; n->text = text;
    return n;
}

Ast *ast_decl(AstKind kind, int line, int type, char *name, int size, Ast *init) {
    Ast *n = ast_leaf(kind, line, size, name);
    n->decl_type = type; n->a = init;
    return n;
}

Ast *ast_binop(char op, int line, Ast *a, Ast *b) {
    Ast *n = ast_node(AST_BINOP, line, a, b, NULL);
    n->value = op;
    return n;
}

Ast *ast_append(Ast *list, Ast *x) {
    if (!x)    return list;                      /* instruction perdue (reprise d'erreur) */
    if (!list) return x;
    Ast *p = list;
    while (p->next) p = p->next;
    p->next = x;
    return list;
}

int ast_is_expr(const Ast *n) { return n->kind >= AST_NUM; }

/* ---------- affichage de l'arbre annote ---------- */
static const char *kind_names[] = {
    "PROGRAM", "VARDECL", "ARRDECL", "FUNC", "PARAM",
    "BLOCK", "ASSIGN", "PRINT", "PRINT", "READ", "RETURN",
    "BREAK", "CONTINUE", "IF", "WHILE", "DO", "FOR",
    "SWITCH", "CASE", "DEFAULT",
    "NUM", "BOOL", "ID", "INDEX", "CALL", "BINOP", "NOT", "NEG"
};

void ast_print(const Ast *n, int depth) {
    for (; n; n = n->next) {
        printf("%*s%s", 2 * depth, "", kind_names[n->kind]);
        switch (n->kind) {
            case AST_VARDECL: case AST_FUNC: case AST_PARAM:
                printf(" %s %s", type_name(n->decl_type), n->text); break;
            case AST_ARRDECL:
                printf(" %s %s[%d]", type_name(n->decl_type), n->text, n->value); break;
            case AST_NUM: case AST_CASE: printf(" %d", n->value); break;
            case AST_BOOL:  printf(" %s", n->value ? "true" : "false"); break;
            case AST_ID: case AST_INDEX: case AST_CALL: case AST_PRINT_STR:
                printf(" %s", n->text); break;
            case AST_BINOP: printf(" %s", opname(n->value)); break;
            default: break;
        }
        if (ast_is_expr(n)) printf("  : %s", type_name(n->type));            /* type infere   */
        if (n->binding && (n->kind == AST_ID || n->kind == AST_INDEX))      /* symbole lie   */
            printf("  -> %s", n->binding->level ? "locale" : "globale");
        printf("\n");
        ast_print(n->a, depth + 1); ast_print(n->b, depth + 1);
        ast_print(n->c, depth + 1); ast_print(n->d, depth + 1);
    }
}

void ast_free(Ast *n) {
    while (n) {
        Ast *next = n->next;
        ast_free(n->a); ast_free(n->b); ast_free(n->c); ast_free(n->d);
        free(n);                         /* text appartient a la table des symboles */
        n = next;
    }
}
