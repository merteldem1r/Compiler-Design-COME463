/* main.c: the driver of fplc, the Anka compiler (CLI: docs/LANGUAGE.md §7).
 *
 *   fplc prog.fpl --tokens               the token stream (debugging)
 *   fplc prog.fpl --emit-ast             parse, print the AST
 *   fplc prog.fpl --check                parse + type check, no output on success
 *   fplc prog.fpl --emit-ll [-o out.ll]  parse + check + LLVM IR (stdout without -o)
 *
 * The phases run in order and each one stops the compiler if it found errors:
 * lexer+parser -> checker -> codegen. Exit status 0 on success, 1 on any error,
 * and on error nothing is printed or written except the diagnostics (§7).
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "check.h"
#include "codegen.h"
#include "diag.h"
#include "parser.tab.h"

/* Defined in the Flex-generated lexer (lexer.l) and the Bison-generated parser. */
extern FILE *yyin;
extern char *yytext;
int yylex(void);
int yylex_destroy(void);
extern Program parsed_program;

static int usage(void)
{
    fprintf(stderr, "usage: fplc <file.fpl> --emit-ast | --check | --emit-ll [-o out.ll]"
                    " | --tokens\n");
    return 1;
}

/* Token names for --tokens, as in the token table (§2.4). */
static const char *token_name(int t)
{
    switch (t) {
    case FN:        return "FN";
    case FUN:       return "FUN";
    case LET:       return "LET";
    case IN:        return "IN";
    case IF:        return "IF";
    case THEN:      return "THEN";
    case ELSE:      return "ELSE";
    case TYPE_INT:  return "TYPE_INT";
    case TYPE_BOOL: return "TYPE_BOOL";
    case TRUE:      return "TRUE";
    case FALSE:     return "FALSE";
    case IDENT:     return "IDENT";
    case INT_LIT:   return "INT_LIT";
    case PLUS:      return "PLUS";
    case MINUS:     return "MINUS";
    case STAR:      return "STAR";
    case SLASH:     return "SLASH";
    case EQ:        return "EQ";
    case NEQ:       return "NEQ";
    case LT:        return "LT";
    case LE:        return "LE";
    case GT:        return "GT";
    case GE:        return "GE";
    case AND:       return "AND";
    case OR:        return "OR";
    case NOT:       return "NOT";
    case ARROW:     return "ARROW";
    case EQUALS:    return "EQUALS";
    case LPAREN:    return "LPAREN";
    case RPAREN:    return "RPAREN";
    case COMMA:     return "COMMA";
    case COLON:     return "COLON";
    default:        return "UNKNOWN";
    }
}

/* --tokens: one line per token, "line:col NAME 'text'", then END. */
static void dump_tokens(void)
{
    int t;
    while ((t = yylex()) != END) {
        printf("%d:%d %-9s '%s'\n", yylloc.first_line, yylloc.first_column,
               token_name(t), yytext);
        if (t == IDENT) {
            free(yylval.sval);          /* no parser here to take the string */
        }
    }
    printf("%d:%d END\n", yylloc.first_line, yylloc.first_column);
}

int main(int argc, char *argv[])
{
    const char *file = NULL, *mode = NULL, *out_path = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc && out_path == NULL) {
            out_path = argv[++i];
        } else if (strncmp(argv[i], "--", 2) == 0 && mode == NULL) {
            mode = argv[i];
        } else if (argv[i][0] != '-' && file == NULL) {
            file = argv[i];
        } else {
            return usage();
        }
    }
    if (file == NULL || mode == NULL
        || (strcmp(mode, "--tokens") != 0 && strcmp(mode, "--emit-ast") != 0
            && strcmp(mode, "--check") != 0 && strcmp(mode, "--emit-ll") != 0)
        || (out_path != NULL && strcmp(mode, "--emit-ll") != 0)) {
        return usage();
    }

    FILE *in = fopen(file, "r");
    if (in == NULL) {
        fprintf(stderr, "fplc: cannot open '%s': %s\n", file, strerror(errno));
        return 1;
    }
    yyin = in;
    diag_file = file;

    int failed = 0;
    if (strcmp(mode, "--tokens") == 0) {
        dump_tokens();
        failed = diag_errors > 0;
    } else if (yyparse() != 0 || diag_errors > 0) {
        failed = 1;                     /* lexical or syntax errors: no AST to work on */
    } else if (strcmp(mode, "--emit-ast") == 0) {
        ast_print(&parsed_program);
    } else {
        check_program(&parsed_program);
        if (diag_errors > 0) {
            failed = 1;                 /* type errors: stop before codegen */
        } else if (strcmp(mode, "--emit-ll") == 0) {
            FILE *out = stdout;
            if (out_path != NULL) {
                out = fopen(out_path, "w");
                if (out == NULL) {
                    fprintf(stderr, "fplc: cannot write '%s': %s\n", out_path,
                            strerror(errno));
                    failed = 1;
                }
            }
            if (out != NULL) {
                codegen_program(&parsed_program, out, file);
                if (out != stdout) {
                    fclose(out);
                }
                if (diag_errors > 0) {
                    failed = 1;
                    if (out_path != NULL) {
                        remove(out_path);   /* never leave a broken .ll behind (§7) */
                    }
                }
            }
        }
    }

    program_free(&parsed_program);
    types_free_all();
    fclose(in);
    yylex_destroy();
    return failed ? 1 : 0;
}
