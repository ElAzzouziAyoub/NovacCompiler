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
"void"      { return VOID; }
"true"      { return TRUE; }
"false"     { return FALSE; }
"if"        { return IF; }
"else"      { return ELSE; }
"while"     { return WHILE; }
"for"       { return FOR; }
"do"        { return DO; }
"switch"    { return SWITCH; }
"case"      { return CASE; }
"default"   { return DEFAULT; }
"break"     { return BREAK; }
"continue"  { return CONTINUE; }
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
[-+*/%=<>!(){}\[\];:,]   { return yytext[0]; }

 /* ---- nombres, identificateurs, chaines ---- */
{DIGIT}+{LETTER}({LETTER}|{DIGIT}|_)*   { lex_error("identificateur invalide"); }
{DIGIT}+    { yylval.n = atoi(yytext); return NUM; }
{ID}        { if (yyleng > 31) lex_error("identificateur trop long");
              yylval.s = strdup(yytext); return ID; }
\"[^"\n]*\" { yylval.s = strdup(yytext); return STRING; }
\"[^"\n]*   { lex_error("chaine non fermee"); }

[ \t\r\n]+  ;
.           { lex_error("caractere inconnu"); }
%%
