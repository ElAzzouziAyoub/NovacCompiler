# Compilateur NovaC : Flex, Bison et C.
CC = gcc
CFLAGS ?= -Wall
BUILD = build
SOURCES = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)

.PHONY: test clean

novac: $(SOURCES) $(HEADERS) $(BUILD)/parser.tab.c $(BUILD)/lex.yy.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -I$(BUILD) $(LDFLAGS) -o $@ $(SOURCES) $(BUILD)/parser.tab.c $(BUILD)/lex.yy.c $(LDLIBS)

$(BUILD)/parser.tab.c $(BUILD)/parser.tab.h &: src/parser.y | $(BUILD)
	bison -d -o $(BUILD)/parser.tab.c $<

$(BUILD)/lex.yy.c: src/lexer.l $(BUILD)/parser.tab.h | $(BUILD)
	flex -o $@ $<

$(BUILD):
	mkdir -p $@

test: novac
	sh tests/check.sh

clean:
	rm -rf $(BUILD)
	rm -f novac out.s cfg.dot cfg.png
