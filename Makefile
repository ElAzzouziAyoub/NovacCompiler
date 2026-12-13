# Compilateur NovaC : flex + bison + C
SRC = parser.tab.c lex.yy.c ast.c symtab.c semantic.c ir.c irgen.c cfg.c codegen.c

novac: lexer.l parser.y ast.c ast.h symtab.c symtab.h semantic.c ir.c ir.h irgen.c cfg.c codegen.c
	bison -d parser.y
	flex lexer.l
	gcc -Wall -o novac $(SRC)

test: novac
	./novac test.nc

clean:
	rm -f parser.tab.* lex.yy.c novac out.s cfg.dot cfg.png
