# Makefile for fplc, the Anka compiler (final project, projects/final-project/directives/).
#   make          build build/fplc
#   make test     build, then run every test (./run_tests.sh)
#   make tools    print the tool versions (README.md must state the LLVM version)
#   make examples regenerate examples/*.ll from examples/*.fpl (the demo programs)
#   make hooks    use the repo's git hooks in .githooks/ (once per clone)
#   make clean    delete build/
# Generated files and binaries live in build/ and are never committed.

CC     ?= cc
# EXTRA_CFLAGS is empty here; CI sets it to -Werror so any warning fails the build.
CFLAGS  = -std=c11 -Wall -Wextra -pedantic -D_POSIX_C_SOURCE=200809L $(EXTRA_CFLAGS)
BUILD   = build

# Homebrew installs Bison 3 and LLVM "keg-only": they are NOT on the PATH, because macOS
# ships its own old bison (2.3) and Apple clang. $(wildcard X) is X if that file exists,
# else empty, so $(firstword ...) picks the Homebrew copy on a Mac and the plain name on
# Linux, where `apt install bison llvm clang` puts them on the PATH.
BREW   = /opt/homebrew/opt
FLEX   = flex
BISON  = $(firstword $(wildcard $(BREW)/bison/bin/bison) bison)
CLANG  = $(firstword $(wildcard $(BREW)/llvm/bin/clang) clang)
OPT    = $(firstword $(wildcard $(BREW)/llvm/bin/opt) opt)

# The compiler's C files (hand-written), and the two generated ones.
SRCS    = main.c ast.c check.c codegen.c diag.c
OBJS    = $(SRCS:%.c=$(BUILD)/%.o) $(BUILD)/parser.tab.o $(BUILD)/lex.yy.o
HEADERS = src/ast.h src/check.h src/codegen.h src/diag.h $(BUILD)/parser.tab.h

all: $(BUILD)/fplc

$(BUILD):
	mkdir -p $(BUILD)

# Bison turns parser.y into a C parser (parser.tab.c) and a header with the token codes
# (parser.tab.h), which the lexer and main.c include. -Wall shows every Bison warning;
# a grammar conflict stops the build because parser.y says %expect 0.
$(BUILD)/parser.tab.c $(BUILD)/parser.tab.h: src/parser.y | $(BUILD)
	$(BISON) -Wall -d -o $(BUILD)/parser.tab.c src/parser.y

# Flex turns lexer.l into a C scanner. Its generated code compares a signed and an
# unsigned int (-Wsign-compare, P1 bug #1); we silence only that, only for this file.
$(BUILD)/lex.yy.c: src/lexer.l | $(BUILD)
	$(FLEX) -o $@ src/lexer.l

$(BUILD)/lex.yy.o: $(BUILD)/lex.yy.c $(HEADERS)
	$(CC) $(CFLAGS) -Wno-sign-compare -Isrc -I$(BUILD) -c -o $@ $(BUILD)/lex.yy.c

$(BUILD)/parser.tab.o: $(BUILD)/parser.tab.c $(HEADERS)
	$(CC) $(CFLAGS) -Isrc -I$(BUILD) -c -o $@ $(BUILD)/parser.tab.c

# Every hand-written .c file: build/X.o from src/X.c
$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(CC) $(CFLAGS) -Isrc -I$(BUILD) -c -o $@ $<

$(BUILD)/fplc: $(OBJS)
	$(CC) -o $@ $(OBJS)

test: $(BUILD)/fplc
	./run_tests.sh

# The directive's examples/ folder: the .ll of 2-3 demo programs, committed so the grader
# can read them without building. Run from inside examples/ so each file names its
# source as "answer.fpl", not a path. Rerun after every change to the code generator.
examples: $(BUILD)/fplc
	cd examples && for f in *.fpl; do ../$(BUILD)/fplc $$f --emit-ll -o $${f%.fpl}.ll || exit 1; done
	for f in examples/*.ll; do $(OPT) -passes=verify -disable-output $$f || exit 1; done
	@echo "examples/*.ll regenerated and verified"

tools:
	@$(FLEX) --version
	@$(BISON) --version | head -1
	@$(CLANG) --version | head -1
	@$(OPT) --version | grep -i 'llvm version'

# Git only runs hooks from .git/hooks/, which is not versioned. This points it at the
# tracked .githooks/ folder instead (a local config change, not a commit).
hooks:
	git config core.hooksPath .githooks
	@echo "git hooks enabled: .githooks/commit-msg checks every commit message"

clean:
	rm -rf $(BUILD)

.PHONY: all test examples tools hooks clean
