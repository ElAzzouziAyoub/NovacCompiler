#ifndef IR_H
#define IR_H
/* =====================================================
   4. CODE INTERMEDIAIRE : quadruplets  (op, res, a, b)
   -----------------------------------------------------
   '='  res = a                 + - * / % < > l g e n & |   res = a op b
   '!'  res = !a                'm'  res = -a
   'L'  label res               'G'  goto res
   'F'  ifFalse a goto res
   'p'  print a (entier)        'r'  read res
   'g'  globale res, valeur a
   'f'  debut fonction res      'E'  fin fonction res
   'A'  parametre res (numero a sur b)                    'D'  locale res
   'P'  empiler argument a      'C'  res = call a (b arguments)
   'R'  return a (fonction res)
   ===================================================== */
typedef struct { char op; char res[64], a[64], b[64]; } Quad;

extern Quad code[];
extern int  ncode;
void  emit(char op, const char *res, const char *a, const char *b);
char *newtemp(void);
char *newlabel(void);
const char *opname(char op);
void  format_quad(int i, char *buf);      /* texte lisible du quadruplet i */
void  print_ir(void);

/* ---------- 4b. BLOCS DE BASE ET GRAPHE DE FLOT DE CONTROLE (cfg.c) ---------- */
void  build_cfg(void);
void  print_cfg(void);
int   write_dot(const char *filename);
int   quad_reachable(int i);              /* faux si le quadruplet est du code mort  */
int   func_falls_off(const char *func);   /* la fonction peut finir sans return ?    */

int   gen_riscv(const char *filename);   /* 5. GENERATION RISC-V (codegen.c) */
#endif
