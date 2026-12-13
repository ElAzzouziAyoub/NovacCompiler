%{
/* =====================================================
   2. ANALYSE SYNTAXIQUE : la grammaire de NovaC
      Chaque regle construit un noeud de l'AST (ast.c).
      Aucune verification ni generation ici : elles se font
      ensuite, par des parcours de l'arbre (semantic.c, irgen.c).
   ===================================================== */
#include <stdio.h>
#include "ast.h"
#include "ir.h"

int yylex(void);
extern FILE *yyin;
void yyerror(const char *s) { error("Erreur syntaxique : %s", s); }
%}

%code requires { #include "ast.h" }
%define parse.error verbose
%locations                                   /* @n.first_line : ligne du n-ieme symbole */

%union { int n; char *s; Ast *node; }

%token <n> NUM
%token <s> ID STRING
%token INT BOOL VOID TRUE FALSE IF ELSE WHILE FOR DO SWITCH CASE DEFAULT
%token BREAK CONTINUE RETURN PRINT READ
%token EQ NE LE GE AND OR
%type  <n>    type
%type  <node> items item decl func params param_list param block stmts stmt assign
%type  <node> if_stmt else_part while_stmt do_stmt for_stmt switch_stmt cases default_opt
%type  <node> call args arg_list expr

/* priorites : de la plus faible a la plus forte */
%left  OR
%left  AND
%left  EQ NE
%left  '<' '>' LE GE
%left  '+' '-'
%left  '*' '/' '%'
%right '!' UMINUS

%%
/* ================= Programme ================= */
program   : items                           { ast_root = ast_node(AST_PROGRAM, 1, $1, NULL, NULL); }
          ;

items     : items item                      { $$ = ast_append($1, $2); }
          | /* vide */                      { $$ = NULL; }
          ;

item      : decl
          | func
          ;

type      : INT                             { $$ = T_INT; }
          | BOOL                            { $$ = T_BOOL; }
          ;

/* ================= Declarations ================= */
decl      : type ID ';'                     { $$ = ast_decl(AST_VARDECL, @2.first_line, $1, $2, 1, NULL); }
          | type ID '=' expr ';'            { $$ = ast_decl(AST_VARDECL, @2.first_line, $1, $2, 1, $4); }
          | type ID '[' NUM ']' ';'         { $$ = ast_decl(AST_ARRDECL, @2.first_line, $1, $2, $4, NULL); }
          ;

/* ================= Fonctions ================= */
func      : type ID '(' params ')' block    { $$ = ast_decl(AST_FUNC, @2.first_line, $1, $2, 0, $4); $$->b = $6; }
          | VOID ID '(' params ')' block    { $$ = ast_decl(AST_FUNC, @2.first_line, T_VOID, $2, 0, $4); $$->b = $6; }
          ;

params    : param_list
          | /* vide */                      { $$ = NULL; }
          ;

param_list: param_list ',' param            { $$ = ast_append($1, $3); }
          | param
          ;

param     : type ID                         { $$ = ast_decl(AST_PARAM, @2.first_line, $1, $2, 1, NULL); }
          ;

/* ================= Instructions ================= */
block     : '{' stmts '}'                   { $$ = ast_node(AST_BLOCK, @1.first_line, $2, NULL, NULL); }
          ;

stmts     : stmts stmt                      { $$ = ast_append($1, $2); }
          | /* vide */                      { $$ = NULL; }
          ;

stmt      : decl
          | assign ';'
          | call ';'
          | PRINT expr ';'                  { $$ = ast_node(AST_PRINT, @1.first_line, $2, NULL, NULL); }
          | PRINT STRING ';'                { $$ = ast_leaf(AST_PRINT_STR, @1.first_line, 0, $2); }
          | READ ID ';'                     { $$ = ast_node(AST_READ, @1.first_line,
                                                            ast_leaf(AST_ID, @2.first_line, 0, $2), NULL, NULL); }
          | RETURN ';'                      { $$ = ast_node(AST_RETURN, @1.first_line, NULL, NULL, NULL); }
          | RETURN expr ';'                 { $$ = ast_node(AST_RETURN, @1.first_line, $2, NULL, NULL); }
          | BREAK ';'                       { $$ = ast_new(AST_BREAK, @1.first_line); }
          | CONTINUE ';'                    { $$ = ast_new(AST_CONTINUE, @1.first_line); }
          | if_stmt
          | while_stmt
          | do_stmt
          | for_stmt
          | switch_stmt
          | block
          | error ';'                       { $$ = NULL; yyerrok; }      /* reprise apres une erreur */
          ;

assign    : ID '=' expr                     { $$ = ast_node(AST_ASSIGN, @1.first_line,
                                                            ast_leaf(AST_ID, @1.first_line, 0, $1), $3, NULL); }
          | ID '[' expr ']' '=' expr        { Ast *t = ast_leaf(AST_INDEX, @1.first_line, 0, $1); t->a = $3;
                                              $$ = ast_node(AST_ASSIGN, @1.first_line, t, $6, NULL); }
          ;

/* ---- if / else if / else ---- */
if_stmt   : IF '(' expr ')' block           { $$ = ast_node(AST_IF, @1.first_line, $3, $5, NULL); }
          | IF '(' expr ')' block ELSE else_part
                                            { $$ = ast_node(AST_IF, @1.first_line, $3, $5, $7); }
          ;

else_part : block
          | if_stmt
          ;

while_stmt: WHILE '(' expr ')' block        { $$ = ast_node(AST_WHILE, @1.first_line, $3, $5, NULL); }
          ;

do_stmt   : DO block WHILE '(' expr ')' ';' { $$ = ast_node(AST_DO, @1.first_line, $2, $5, NULL); }
          ;

for_stmt  : FOR '(' assign ';' expr ';' assign ')' block
                                            { $$ = ast_node(AST_FOR, @1.first_line, $3, $5, $7); $$->d = $9; }
          ;

/* ---- switch (x) { case 1: ... default: ... } ---- */
switch_stmt: SWITCH '(' expr ')' '{' cases default_opt '}'
                                            { $$ = ast_node(AST_SWITCH, @1.first_line, $3, ast_append($6, $7), NULL); }
           ;

cases     : cases CASE NUM ':' stmts        { Ast *c = ast_leaf(AST_CASE, @2.first_line, $3, NULL); c->a = $5;
                                              $$ = ast_append($1, c); }
          | /* vide */                      { $$ = NULL; }
          ;

default_opt: DEFAULT ':' stmts              { $$ = ast_node(AST_DEFAULT, @1.first_line, $3, NULL, NULL); }
           | /* vide */                     { $$ = NULL; }
           ;

/* ================= Expressions ================= */
call      : ID '(' args ')'                 { $$ = ast_leaf(AST_CALL, @1.first_line, 0, $1); $$->a = $3; }
          ;

args      : arg_list
          | /* vide */                      { $$ = NULL; }
          ;

arg_list  : arg_list ',' expr               { $$ = ast_append($1, $3); }
          | expr
          ;

expr      : expr '+' expr                   { $$ = ast_binop('+', @2.first_line, $1, $3); }
          | expr '-' expr                   { $$ = ast_binop('-', @2.first_line, $1, $3); }
          | expr '*' expr                   { $$ = ast_binop('*', @2.first_line, $1, $3); }
          | expr '/' expr                   { $$ = ast_binop('/', @2.first_line, $1, $3); }
          | expr '%' expr                   { $$ = ast_binop('%', @2.first_line, $1, $3); }
          | expr '<' expr                   { $$ = ast_binop('<', @2.first_line, $1, $3); }
          | expr '>' expr                   { $$ = ast_binop('>', @2.first_line, $1, $3); }
          | expr LE  expr                   { $$ = ast_binop('l', @2.first_line, $1, $3); }
          | expr GE  expr                   { $$ = ast_binop('g', @2.first_line, $1, $3); }
          | expr EQ  expr                   { $$ = ast_binop('e', @2.first_line, $1, $3); }
          | expr NE  expr                   { $$ = ast_binop('n', @2.first_line, $1, $3); }
          | expr AND expr                   { $$ = ast_binop('&', @2.first_line, $1, $3); }
          | expr OR  expr                   { $$ = ast_binop('|', @2.first_line, $1, $3); }
          | '!' expr                        { $$ = ast_node(AST_NOT, @1.first_line, $2, NULL, NULL); }
          | '-' expr %prec UMINUS           { $$ = ast_node(AST_NEG, @1.first_line, $2, NULL, NULL); }
          | '(' expr ')'                    { $$ = $2; }
          | NUM                             { $$ = ast_leaf(AST_NUM, @1.first_line, $1, NULL); }
          | TRUE                            { $$ = ast_leaf(AST_BOOL, @1.first_line, 1, NULL); }
          | FALSE                           { $$ = ast_leaf(AST_BOOL, @1.first_line, 0, NULL); }
          | ID                              { $$ = ast_leaf(AST_ID, @1.first_line, 0, $1); }
          | ID '[' expr ']'                 { $$ = ast_leaf(AST_INDEX, @1.first_line, 0, $1); $$->a = $3; }
          | call
          ;
%%

int main(int argc, char **argv) {
    if (argc < 2) { printf("Usage : %s fichier.nc\n", argv[0]); return 1; }
    if (!(yyin = fopen(argv[1], "r"))) { printf("Impossible d'ouvrir %s\n", argv[1]); return 1; }

    yyparse();                                  /* etapes 1 et 2 : tokens -> AST          */
    if (ast_root) check_program(ast_root);      /* etape 3 : AST -> AST annote            */
    if (errors) { printf("%d erreur(s), compilation arretee.\n", errors); return 1; }

    printf("--- Arbre syntaxique abstrait (annote) ---\n");
    ast_print(ast_root, 0);

    gen_ir(ast_root);                           /* etape 4 : AST annote -> quadruplets    */
    print_ir();
    build_cfg();                                /* etape 4b : blocs de base + CFG         */
    print_cfg();
    check_returns(ast_root);                    /* analyse sur le CFG                     */
    write_dot("cfg.dot");

    gen_riscv("out.s");                         /* etape 5 : quadruplets -> RISC-V        */
    printf("\n--- Code RISC-V ecrit dans out.s, graphe dans cfg.dot ---\n");
    ast_free(ast_root);
    return 0;
}
