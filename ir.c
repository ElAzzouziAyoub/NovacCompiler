#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ir.h"

Quad code[5000]; int ncode = 0;

void emit(char op, const char *res, const char *a, const char *b) {
    Quad *q = &code[ncode++]; q->op = op;
    strcpy(q->res, res); strcpy(q->a, a); strcpy(q->b, b);
}
char *newtemp(void)  { static int t = 0; char *s = malloc(16); sprintf(s, "_t%d", ++t); return s; }
char *newlabel(void) { static int l = 0; char *s = malloc(16); sprintf(s, "L%d", ++l); return s; }
int   here(void)     { return ncode; }

/* deplace code[start..end) a la fin (sert pour l'increment du for) */
void move_to_end(int start, int end) {
    int k = end - start; Quad tmp[200];
    memcpy(tmp, &code[start], k * sizeof(Quad));
    memmove(&code[start], &code[end], (ncode - end) * sizeof(Quad));
    memcpy(&code[ncode - k], tmp, k * sizeof(Quad));
}

const char *opname(char op) {
    switch (op) { case 'l': return "<="; case 'g': return ">="; case 'e': return "==";
                  case 'n': return "!="; case '&': return "&&"; case '|': return "||"; }
    static char s[2]; s[0] = op; return s;
}

void print_ir(void) {
    printf("--- Code intermediaire ---\n");
    for (int i = 0; i < ncode; i++) {
        Quad *q = &code[i];
        switch (q->op) {
            case 'g': printf("global %s[%s] = %s\n", q->res, q->a, q->b); break;
            case 'f': printf("\nfunc %s:\n", q->res); break;
            case 'E': printf("endfunc %s\n", q->res); break;
            case 'A': printf("    param %s\n", q->res); break;
            case 'D': printf("    local %s[%s]\n", q->res, q->a); break;
            case 'L': printf("  %s:\n", q->res); break;
            case 'G': printf("    goto %s\n", q->res); break;
            case 'F': printf("    ifFalse %s goto %s\n", q->a, q->res); break;
            case 'T': printf("    ifTrue %s goto %s\n", q->a, q->res); break;
            case 'p': case 's': printf("    print %s\n", q->a); break;
            case 'r': printf("    read %s\n", q->res); break;
            case 'P': printf("    arg %s\n", q->a); break;
            case 'C': printf("    %s%scall %s, %s\n", q->res, q->res[0] ? " = " : "", q->a, q->b); break;
            case 'R': printf("    return %s\n", q->a); break;
            case 'X': printf("    %s = %s[%s]\n", q->res, q->a, q->b); break;
            case 'Y': printf("    %s[%s] = %s\n", q->res, q->a, q->b); break;
            case '=': printf("    %s = %s\n", q->res, q->a); break;
            case '!': printf("    %s = !%s\n", q->res, q->a); break;
            case 'm': printf("    %s = -%s\n", q->res, q->a); break;
            default:  printf("    %s = %s %s %s\n", q->res, q->a, opname(q->op), q->b);
        }
    }
}
