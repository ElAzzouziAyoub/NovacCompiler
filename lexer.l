%{
/* =====================================================
   1. ANALYSE LEXICALE : texte source -> tokens
   ===================================================== */
#include <string.h>
#include "parser.tab.h"
void lex_error(const char *msg) { error("Erreur lexicale : %s '%s'", msg, yytext); }
#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;   /* position pour l'AST */
%}
%option noyywrap nounput noinput yylineno

DIGIT   [0-9]
LETTER  [a-zA-Z]
ID      {LETTER}({LETTER}|{DIGIT}|_)*

%%
"//".*                              ;   /* commentaire sur une ligne */
"/*"([^*]|\*+[^*/])*\*+"/"          ;   /* commentaire multi-lignes  */

 /* ---- mots-cles ---- */
"int"       { return INT; }
"bool"      { return BOOL; }
"true"      { return TRUE; }
"false"     { return FALSE; }
"if"        { return IF; }
"else"      { return ELSE; }
"while"     { return WHILE; }
"return"    { return RETURN; }
"print"     { return PRINT; }
"read"      { return READ; }

 /* ---- operateurs ---- */
"=="        { return EQ; }
"!="        { return NE; }
"<="        { return LE; }
">="        { return GE; }
"&&"        { return AND; }
"||"        { return OR; }
[-+*/%=<>!(){};,]   { return yytext[0]; }

 /* ---- nombres, identificateurs ---- */
{DIGIT}+{LETTER}({LETTER}|{DIGIT}|_)*   { lex_error("identificateur invalide"); }
{DIGIT}+    { yylval.n = atoi(yytext); return NUM; }
{ID}        { if (yyleng > 31) lex_error("identificateur trop long");
              yylval.s = strdup(yytext); return ID; }
[ \t\r\n]+  ;
.           { lex_error("caractere inconnu"); }
%%
