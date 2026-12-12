%{
/* =====================================================
   2. ANALYSE SYNTAXIQUE : la grammaire de NovaC
      Chaque regle appelle aussi :
        - l'analyse semantique (symtab.c : declare, use, check_type)
        - la generation du code intermediaire (ir.c : emit)
   ===================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "symtab.h"
#include "ir.h"

int yylex(void);
extern FILE *yyin;
void yyerror(const char *s) { error("Erreur syntaxique : %s", s); }

/* ---------- boucles et switch : piles des labels de break / continue ---------- */
char *brk[50], *cnt[50]; int nbrk = 0, ncnt = 0;
void push_loop(char *b, char *c) { brk[nbrk++] = b; cnt[ncnt++] = c; }
void pop_loop(void)              { nbrk--; ncnt--; }

char *sw_val[50], *sw_next[50]; int nsw = 0;   /* valeur testee, label du prochain test */

/* ---------- fonctions ---------- */
Symbol *cur_func = NULL;                        /* fonction en cours de compilation */
char *pname[10]; int ptype[10], np = 0;         /* parametres lus dans l'en-tete     */
int nargs[50], argt[50][10], ncall = 0;         /* appels (imbriques) en cours       */

/* ---------- aides ---------- */
Expr mk(char *s, int t) { Expr e = { s, t }; return e; }
char *num(int n)        { char *s = malloc(16); sprintf(s, "%d", n); return s; }

/* operation binaire : verifie le type des 2 operandes puis emet  t = a op b */
Expr op2(char op, Expr a, Expr b, int in, int out) {
    char where[32]; sprintf(where, "operateur %s", opname(op));
    check_type(a.t, in, where); check_type(b.t, in, where);
    Expr r = mk(newtemp(), out); emit(op, r.s, a.s, b.s); return r;
}
Expr op1(char op, Expr a, int t) {
    check_type(a.t, t, op == '!' ? "operateur !" : "moins unaire");
    Expr r = mk(newtemp(), t); emit(op, r.s, a.s, ""); return r;
}

void check_index(Symbol *s, Expr i) {
    check_type(i.t, T_INT, "indice de tableau");
    if (s && isdigit(i.s[0]) && atoi(i.s) >= s->size)
        error("Erreur semantique : indice %s hors limites pour '%s' (taille %d)", i.s, s->name, s->size);
}

void decl_var(char *name, int type, int kind, int size, Expr *init) {
    if (size < 1) error("Erreur semantique : taille de tableau invalide");
    declare(name, kind, type, size);
    if (init) check_type(init->t, type, "initialisation");
    if (level == 0) {                                           /* variable globale */
        if (init && !isdigit(init->s[0])) error("Erreur semantique : une globale doit etre initialisee par une constante");
        emit('g', name, num(size), init ? init->s : "0");
    } else {                                                    /* variable locale  */
        emit('D', name, num(size), "");
        if (kind == K_VAR) emit('=', name, init ? init->s : "0", "");
    }
}

void begin_func(char *name, int type) {
    cur_func = declare(name, K_FUNC, type, 0);
    cur_func->nparams = np; memcpy(cur_func->ptypes, ptype, sizeof ptype);
    emit('f', name, "", "");
    enter_scope();
    for (int i = 0; i < np; i++) { declare(pname[i], K_VAR, ptype[i], 1); emit('A', pname[i], num(i), num(np)); }
    np = 0;
}
void end_func(void) { emit('E', cur_func->name, "", ""); leave_scope(); cur_func = NULL; }

void do_return(Expr *e) {
    if (!cur_func) return;
    if (!e && cur_func->type != T_VOID) error("Erreur semantique : return sans valeur dans '%s'", cur_func->name);
    if (e) check_type(e->t, cur_func->type, "return");
    emit('R', cur_func->name, e ? e->s : "", "");
}

void call_arg(Expr e) {
    if (e.t == T_VOID) error("Erreur semantique : argument de type void");
    if (nargs[ncall-1] < 10) argt[ncall-1][nargs[ncall-1]] = e.t;
    nargs[ncall-1]++;
    emit('P', "", e.s, "");
}
Expr call_end(char *name) {
    int n = nargs[--ncall];
    Symbol *f = use(name, K_FUNC);
    Expr r = mk("", T_ERR);
    if (f) {
        if (n != f->nparams) error("Erreur semantique : '%s' attend %d argument(s), %d donne(s)", name, f->nparams, n);
        else for (int i = 0; i < n; i++) check_type(argt[ncall][i], f->ptypes[i], "argument");
        r.t = f->type;
    }
    if (r.t != T_VOID) r.s = newtemp();
    emit('C', r.s, name, num(n));
    return r;
}

void case_test(int v) {        /* case v :  saute au corps si (valeur == v) */
    char *body = newlabel(), *c = newtemp();
    emit('G', body, "", "");                         /* sans break, on "tombe" dans le corps */
    emit('L', sw_next[nsw-1], "", "");
    emit('e', c, sw_val[nsw-1], num(v));
    sw_next[nsw-1] = newlabel();
    emit('F', sw_next[nsw-1], c, "");
    emit('L', body, "", "");
}
void case_default(void) {
    char *body = newlabel();
    emit('G', body, "", "");
    emit('L', sw_next[nsw-1], "", "");
    sw_next[nsw-1] = newlabel();
    emit('L', body, "", "");
}
%}

%code requires { #include "symtab.h" }
%define parse.error verbose

%union { int n; char *s; Expr e; }

%token <n> NUM
%token <s> ID STRING
%token INT BOOL VOID TRUE FALSE IF ELSE WHILE FOR DO SWITCH CASE DEFAULT
%token BREAK CONTINUE RETURN PRINT READ
%token EQ NE LE GE AND OR
%type  <n> type
%type  <e> expr call
%type  <s> if_head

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
program   : items       { Symbol *m = lookup("main");
                          if (!m || m->kind != K_FUNC) error("Erreur semantique : fonction main manquante");
                          else if (m->nparams) error("Erreur semantique : main ne prend pas de parametres"); }
          ;

items     : items item
          | /* vide */
          ;

item      : decl
          | func
          ;

type      : INT                             { $$ = T_INT; }
          | BOOL                            { $$ = T_BOOL; }
          ;

/* ================= Declarations ================= */
decl      : type ID ';'                     { decl_var($2, $1, K_VAR, 1, NULL); }
          | type ID '=' expr ';'            { decl_var($2, $1, K_VAR, 1, &$4); }
          | type ID '[' NUM ']' ';'         { decl_var($2, $1, K_ARR, $4, NULL); }
          ;

/* ================= Fonctions ================= */
func      : func_head block                 { end_func(); } ;

func_head : type ID '(' params ')'          { begin_func($2, $1); }
          | VOID ID '(' params ')'          { begin_func($2, T_VOID); }
          ;

params    : param_list
          | /* vide */
          ;

param_list: param_list ',' param
          | param
          ;

param     : type ID                         { if (np < 10) { pname[np] = $2; ptype[np] = $1; np++; }
                                              else error("Erreur semantique : trop de parametres"); }
          ;

/* ================= Instructions ================= */
block     : '{' stmts '}' ;

stmts     : stmts stmt
          | /* vide */
          ;

stmt      : decl
          | assign ';'
          | call ';'
          | PRINT expr ';'                  { if ($2.t == T_VOID) error("Erreur semantique : print d'une valeur void");
                                              emit('p', "", $2.s, ""); }
          | PRINT STRING ';'                { emit('s', "", $2, ""); }
          | READ ID ';'                     { Symbol *s = use($2, K_VAR); if (s) check_type(s->type, T_INT, "read");
                                              emit('r', $2, "", ""); }
          | RETURN ';'                      { do_return(NULL); }
          | RETURN expr ';'                 { do_return(&$2); }
          | BREAK ';'                       { if (!nbrk) error("Erreur semantique : break hors d'une boucle ou d'un switch");
                                              else emit('G', brk[nbrk-1], "", ""); }
          | CONTINUE ';'                    { if (!ncnt) error("Erreur semantique : continue hors d'une boucle");
                                              else emit('G', cnt[ncnt-1], "", ""); }
          | if_stmt
          | while_stmt
          | do_stmt
          | for_stmt
          | switch_stmt
          | block
          | error ';'                       { yyerrok; }      /* reprise apres une erreur */
          ;

assign    : ID '=' expr                     { Symbol *s = use($1, K_VAR);
                                              if (s) check_type($3.t, s->type, "affectation");
                                              emit('=', $1, $3.s, ""); }
          | ID '[' expr ']' '=' expr        { Symbol *s = use($1, K_ARR); check_index(s, $3);
                                              if (s) check_type($6.t, s->type, "affectation");
                                              emit('Y', $1, $3.s, $6.s); }
          ;

/* ---- if / else if / else ---- */
if_head   : IF '(' expr ')'                 { check_type($3.t, T_BOOL, "condition du if");
                                              $$ = newlabel(); emit('F', $$, $3.s, ""); }
          ;

if_stmt   : if_head block                   { emit('L', $1, "", ""); }
          | if_head block ELSE              { $<s>$ = newlabel(); emit('G', $<s>$, "", ""); emit('L', $1, "", ""); }
            else_part                       { emit('L', $<s>4, "", ""); }
          ;

else_part : block
          | if_stmt
          ;

/* ---- while (cond) { ... } ---- */
while_stmt: WHILE                           { $<s>$ = newlabel(); emit('L', $<s>$, "", ""); }
            '(' expr ')'                    { check_type($4.t, T_BOOL, "condition du while");
                                              $<s>$ = newlabel(); emit('F', $<s>$, $4.s, "");
                                              push_loop($<s>$, $<s>2); }
            block                           { emit('G', $<s>2, "", ""); emit('L', $<s>6, "", ""); pop_loop(); }
          ;

/* ---- do { ... } while (cond); ---- */
do_stmt   : DO                              { $<s>$ = newlabel(); emit('L', $<s>$, "", "");
                                              push_loop(newlabel(), newlabel()); }
            block WHILE                     { emit('L', cnt[ncnt-1], "", ""); }
            '(' expr ')' ';'                { check_type($7.t, T_BOOL, "condition du do-while");
                                              emit('T', $<s>2, $7.s, ""); emit('L', brk[nbrk-1], "", ""); pop_loop(); }
          ;

/* ---- for (init; cond; incr) { ... } : le code de incr est deplace apres le corps ---- */
for_stmt  : FOR '(' assign ';'              { $<s>$ = newlabel(); emit('L', $<s>$, "", ""); }
            expr ';'                        { check_type($6.t, T_BOOL, "condition du for");
                                              $<s>$ = newlabel(); emit('F', $<s>$, $6.s, ""); }
                                            { $<n>$ = here(); }
            assign ')'                      { $<n>$ = here(); push_loop($<s>8, newlabel()); }
            block                           { emit('L', cnt[ncnt-1], "", "");
                                              move_to_end($<n>9, $<n>12);
                                              emit('G', $<s>5, "", ""); emit('L', $<s>8, "", ""); pop_loop(); }
          ;

/* ---- switch (x) { case 1: ... default: ... } ---- */
switch_stmt: SWITCH '(' expr ')'            { check_type($3.t, T_INT, "switch");
                                              sw_val[nsw] = newtemp(); emit('=', sw_val[nsw], $3.s, "");
                                              sw_next[nsw] = newlabel(); emit('G', sw_next[nsw], "", ""); nsw++;
                                              brk[nbrk++] = newlabel(); }
             '{' cases default_opt '}'      { emit('L', sw_next[nsw-1], "", ""); emit('L', brk[nbrk-1], "", "");
                                              nsw--; nbrk--; }
           ;

cases     : cases CASE NUM ':'              { case_test($3); }
            stmts
          | /* vide */
          ;

default_opt: DEFAULT ':'                    { case_default(); }
             stmts
           | /* vide */
           ;

/* ================= Expressions ================= */
call      : ID '('                          { nargs[ncall++] = 0; }
            args ')'                        { $$ = call_end($1); }
          ;

args      : arg_list
          | /* vide */
          ;

arg_list  : arg_list ',' expr               { call_arg($3); }
          | expr                            { call_arg($1); }
          ;

expr      : expr '+' expr                   { $$ = op2('+', $1, $3, T_INT, T_INT); }
          | expr '-' expr                   { $$ = op2('-', $1, $3, T_INT, T_INT); }
          | expr '*' expr                   { $$ = op2('*', $1, $3, T_INT, T_INT); }
          | expr '/' expr                   { $$ = op2('/', $1, $3, T_INT, T_INT); }
          | expr '%' expr                   { $$ = op2('%', $1, $3, T_INT, T_INT); }
          | expr '<' expr                   { $$ = op2('<', $1, $3, T_INT, T_BOOL); }
          | expr '>' expr                   { $$ = op2('>', $1, $3, T_INT, T_BOOL); }
          | expr LE  expr                   { $$ = op2('l', $1, $3, T_INT, T_BOOL); }
          | expr GE  expr                   { $$ = op2('g', $1, $3, T_INT, T_BOOL); }
          | expr EQ  expr                   { $$ = op2('e', $1, $3, $1.t, T_BOOL); }
          | expr NE  expr                   { $$ = op2('n', $1, $3, $1.t, T_BOOL); }
          | expr AND expr                   { $$ = op2('&', $1, $3, T_BOOL, T_BOOL); }
          | expr OR  expr                   { $$ = op2('|', $1, $3, T_BOOL, T_BOOL); }
          | '!' expr                        { $$ = op1('!', $2, T_BOOL); }
          | '-' expr %prec UMINUS           { $$ = op1('m', $2, T_INT); }
          | '(' expr ')'                    { $$ = $2; }
          | NUM                             { $$ = mk(num($1), T_INT); }
          | TRUE                            { $$ = mk("1", T_BOOL); }
          | FALSE                           { $$ = mk("0", T_BOOL); }
          | ID                              { Symbol *s = use($1, K_VAR); $$ = mk($1, s ? s->type : T_ERR); }
          | ID '[' expr ']'                 { Symbol *s = use($1, K_ARR); check_index(s, $3);
                                              $$ = mk(newtemp(), s ? s->type : T_ERR); emit('X', $$.s, $1, $3.s); }
          | call                            { $$ = $1;
                                              if ($1.t == T_VOID) { error("Erreur semantique : fonction void utilisee comme valeur"); $$.t = T_ERR; } }
          ;
%%

int main(int argc, char **argv) {
    if (argc < 2) { printf("Usage : %s fichier.nc\n", argv[0]); return 1; }
    if (!(yyin = fopen(argv[1], "r"))) { printf("Impossible d'ouvrir %s\n", argv[1]); return 1; }

    yyparse();                                  /* etapes 1, 2, 3 et 4 */
    if (errors) { printf("%d erreur(s), compilation arretee.\n", errors); return 1; }

    print_ir();                                 /* affiche le code intermediaire */
    gen_riscv("out.s");                         /* etape 5 */
    printf("\n--- Code RISC-V ecrit dans out.s ---\n");
    return 0;
}
