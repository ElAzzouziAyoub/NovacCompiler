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

const char *opname(char op) {
    switch (op) { case 'l': return "<="; case 'g': return ">="; case 'e': return "==";
                  case 'n': return "!="; case '&': return "&&"; case '|': return "||"; }
    static char s[2]; s[0] = op; return s;
}

void format_quad(int i, char *buf) {
    Quad *q = &code[i];
    switch (q->op) {
        case 'g': sprintf(buf, "global %s[%s] = %s", q->res, q->a, q->b); break;
        case 'f': sprintf(buf, "func %s", q->res); break;
        case 'E': sprintf(buf, "endfunc %s", q->res); break;
        case 'A': sprintf(buf, "param %s", q->res); break;
        case 'D': sprintf(buf, "local %s[%s]", q->res, q->a); break;
        case 'L': sprintf(buf, "%s:", q->res); break;
        case 'G': sprintf(buf, "goto %s", q->res); break;
        case 'F': sprintf(buf, "ifFalse %s goto %s", q->a, q->res); break;
        case 'T': sprintf(buf, "ifTrue %s goto %s", q->a, q->res); break;
        case 'p': case 's': sprintf(buf, "print %s", q->a); break;
        case 'r': sprintf(buf, "read %s", q->res); break;
        case 'P': sprintf(buf, "arg %s", q->a); break;
        case 'C': sprintf(buf, "%s%scall %s, %s", q->res, q->res[0] ? " = " : "", q->a, q->b); break;
        case 'R': sprintf(buf, "return %s", q->a); break;
        case 'X': sprintf(buf, "%s = %s[%s]", q->res, q->a, q->b); break;
        case 'Y': sprintf(buf, "%s[%s] = %s", q->res, q->a, q->b); break;
        case '=': sprintf(buf, "%s = %s", q->res, q->a); break;
        case '!': sprintf(buf, "%s = !%s", q->res, q->a); break;
        case 'm': sprintf(buf, "%s = -%s", q->res, q->a); break;
        default:  sprintf(buf, "%s = %s %s %s", q->res, q->a, opname(q->op), q->b);
    }
}

void print_ir(void) {
    char buf[256];
    printf("\n--- Code intermediaire (quadruplets) ---\n");
    for (int i = 0; i < ncode; i++) {
        format_quad(i, buf);
        char op = code[i].op;
        if (op == 'f')                  printf("\n%4d  %s\n", i, buf);
        else if (op == 'g' || op == 'E' || op == 'L') printf("%4d  %s\n", i, buf);
        else                            printf("%4d      %s\n", i, buf);
    }
}
