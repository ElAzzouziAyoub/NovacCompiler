/* =====================================================
   4. CODE INTERMEDIAIRE : quadruplets  (op, res, a, b)
   -----------------------------------------------------
   '='  res = a                 + - * / % < > l g e n & |   res = a op b
   '!'  res = !a                'm'  res = -a
   'X'  res = a[b]              'Y'  res[a] = b
   'L'  label res               'G'  goto res
   'F'  ifFalse a goto res      'T'  ifTrue a goto res
   'p'  print a (entier)        's'  print a (chaine)     'r'  read res
   'g'  globale res, taille a, valeur b
   'f'  debut fonction res      'E'  fin fonction res
   'A'  parametre res (numero a sur b)                    'D'  locale res, taille a
   'P'  empiler argument a      'C'  res = call a (b arguments)
   'R'  return a (fonction res)
   ===================================================== */
typedef struct { char op; char res[64], a[64], b[64]; } Quad;

extern Quad code[];
extern int  ncode;
void  emit(char op, const char *res, const char *a, const char *b);
char *newtemp(void);
char *newlabel(void);
int   here(void);
void  move_to_end(int start, int end);
const char *opname(char op);
void  print_ir(void);

void  gen_riscv(const char *filename);   /* 5. GENERATION RISC-V (codegen.c) */
