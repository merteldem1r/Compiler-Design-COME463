/* runtime.c: the Anka run-time library, linked with every compiled program:
 *     clang prog.ll runtime.c -o prog
 * It defines the built-ins of docs/LANGUAGE.md §5.4. The generated IR declares them as
 *     declare i32 @print_int(i32)
 *     declare i32 @print_bool(i1 zeroext)
 * An Anka int is a C int (32 bits on every platform we build for), an Anka bool is a
 * C bool. Both functions return 0, as the spec says.
 * To come in Phase 3: the division-by-zero handler (§6).
 */
#include <stdbool.h>
#include <stdio.h>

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
