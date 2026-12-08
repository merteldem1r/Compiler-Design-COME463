/* runtime.c: the Anka run-time library, linked with every compiled program:
 *     clang prog.ll runtime.c -o prog
 * It defines the built-ins of docs/LANGUAGE.md §5.4 and the division-by-zero handler
 * of §6. The generated IR declares them as
 *     declare i32 @print_int(i32)
 *     declare i32 @print_bool(i1 zeroext)
 *     declare void @anka_div_by_zero(ptr, i32, i32)
 * An Anka int is a C int (32 bits on every platform we build for), an Anka bool is a
 * C bool. The print functions return 0, as the spec says.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

int print_int(int n)
{
    printf("%d\n", n);
    return 0;
}

int print_bool(bool b)
{
    printf("%s\n", b ? "true" : "false");
    return 0;
}

/* Called by the generated code just before a division whose divisor is 0. The position
 * is that of the '/' in the source file. Never returns. */
void anka_div_by_zero(const char *file, int line, int col)
{
    fflush(stdout);         /* show what the program printed so far before the error */
    fprintf(stderr, "%s:%d:%d: runtime error: division by zero\n", file, line, col);
    exit(1);
}
