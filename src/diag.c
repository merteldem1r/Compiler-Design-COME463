/* diag.c: see diag.h. */
#include <stdarg.h>
#include <stdio.h>
#include "diag.h"

const char *diag_file = "<input>";
int diag_errors = 0;

void error_at(int line, int col, const char *fmt, ...)
{
    va_list args;                   /* the "..." arguments, passed on to vfprintf */

    fprintf(stderr, "%s:%d:%d: error: ", diag_file, line, col);
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
    diag_errors++;
}
