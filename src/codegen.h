/* codegen.h: LLVM IR text generation (docs/LANGUAGE.md §6). Runs only on a program that
 * type checked without errors, because it relies on node->type everywhere. */
#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdio.h>
#include "ast.h"

/* Writes the whole module to out. Reports (through error_at) any construct it cannot
 * translate yet; main.c then deletes the half-written output file. */
void codegen_program(const Program *p, FILE *out, const char *source_name);

#endif
