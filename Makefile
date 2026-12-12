# Compilateur NovaC : flex + bison + C
SRC = parser.tab.c lex.yy.c symtab.c ir.c codegen.c

novac: lexer.l parser.y symtab.c symtab.h ir.c ir.h codegen.c
	bison -d parser.y
	flex lexer.l
	gcc -Wall -o novac $(SRC)

test: novac
	./novac test.nc

clean:
	rm -f parser.tab.* lex.yy.c novac out.s
