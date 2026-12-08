/* check.h: the type checker (docs/LANGUAGE.md §4, §5, messages §8.2). */
#ifndef CHECK_H
#define CHECK_H

#include "ast.h"

/* Checks the whole program, reports every type error through error_at(), and fills in
 * node->type for every expression and f->type for every function. */
void check_program(Program *p);

/* 1 if name is a built-in (print_int, print_bool). Codegen uses it too. */
int is_builtin(const char *name);

#endif
