/* diag.h: compile-time diagnostics in the directive's format (docs/LANGUAGE.md §8.1):
 *     <file>:<line>:<col>: error: <message>        on stderr
 * Every phase (lexer, parser, checker, codegen) reports through error_at(), which also
 * counts the errors so main.c can stop and exit with status 1.
 */
#ifndef DIAG_H
#define DIAG_H

extern const char *diag_file;   /* the source file name printed in front of each error */
extern int diag_errors;         /* how many errors have been reported so far */

/* printf-style: error_at(3, 7, "unbound variable '%s'", name); */
void error_at(int line, int col, const char *fmt, ...);

#endif
