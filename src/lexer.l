/* lexer.l: Flex lexer for Anka v1.0 (spec: docs/LANGUAGE.md §2).
 *
 * How Flex picks a rule (lecture 2, "Ambiguity"):
 *   1. maximal munch: the rule that matches the LONGEST text wins
 *   2. rule priority: on a tie in length, the rule listed FIRST wins
 * That is why the keywords come before IDENT, and the catch-all "." is last.
 *
 * Changes since Project 1: token codes now come from Bison's parser.tab.h; every token
 * gets a line AND a column (yylloc); errors use the "file:line:col: error:" format on
 * stderr; loops, assignment, floats, strings, %, braces and nested comments are gone.
 */

%option noyywrap nounput noinput yylineno

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "ast.h"
#include "diag.h"
#include "parser.tab.h"

/* ---- positions ----
 * yylineno (from %option yylineno) is the current line; we count the column ourselves.
 * YY_USER_ACTION is a hook that Flex runs before EVERY rule's action, so each token's
 * start position is stored in yylloc before the parser sees the token. */
static int column = 1;                  /* column of the next character to be read */

static void set_location(void)
{
    yylloc.first_line = yylineno;       /* yylineno already counts newlines inside yytext, */
    yylloc.first_column = column;       /* but only whitespace and comments contain one    */
    for (const char *p = yytext; *p != '\0'; p++) {
        if (*p == '\n') {
            column = 1;                 /* a new line starts at column 1 */
        } else {
            column++;                   /* one byte = one column, a tab too (§2.1) */
        }
    }
    yylloc.last_line = yylineno;
    yylloc.last_column = column - 1;
}
#define YY_USER_ACTION set_location();

/* Flex does NOT run YY_USER_ACTION for <<EOF>> rules, so without this the end-of-file
 * token would keep the position of the token before it (bug found on 2026-12-08:
 * END was reported at 2:33 instead of 2:1). */
static void set_eof_location(void)
{
    yylloc.first_line = yylloc.last_line = yylineno;
    yylloc.first_column = yylloc.last_column = column;
}

static int comment_line, comment_col;   /* where the open block comment started */

/* An integer literal: at most 2147483647 (§2.4). Up to 10 digits fit in a long long. */
static int int_value(const char *text)
{
    if (strlen(text) > 10 || strtoll(text, NULL, 10) > 2147483647LL) {
        error_at(yylloc.first_line, yylloc.first_column,
                 "integer literal '%s' is too large (max 2147483647)", text);
        return 0;
    }
    return (int)strtoll(text, NULL, 10);
}
%}

DIGIT       [0-9]
LETTER      [a-zA-Z_]

    /* COMMENT: inside a block comment. %x = exclusive: only <COMMENT> rules run. */
%x COMMENT

%%

    /* ---- whitespace and comments ---- */
[ \t\r\n]+              { /* skip; set_location() and yylineno follow the newlines */ }
"//"[^\n]*              { /* line comment: skip to the end of the line */ }

"/*"                    { comment_line = yylloc.first_line;
                          comment_col = yylloc.first_column;
                          BEGIN(COMMENT); }
<COMMENT>"*/"           { BEGIN(INITIAL);     /* no nesting: the FIRST star-slash ends it */ }
<COMMENT>[^*\n]+        { /* comment text, any bytes (non-ASCII is fine here): skip */ }
<COMMENT>"*"            { /* a lone star; a star followed by a slash is the longer match above */ }
<COMMENT>\n             { /* skip; yylineno still counts it */ }
<COMMENT><<EOF>>        { set_eof_location();
                          error_at(comment_line, comment_col, "unterminated comment");
                          BEGIN(INITIAL);
                          return END; }

    /* ---- keywords (11): BEFORE IDENT, so "then" is THEN and not IDENT ---- */
"fn"                    { return FN; }
"fun"                   { return FUN; }
"let"                   { return LET; }
"in"                    { return IN; }
"if"                    { return IF; }
"then"                  { return THEN; }
"else"                  { return ELSE; }
"int"                   { return TYPE_INT; }
"bool"                  { return TYPE_BOOL; }
"true"                  { return TRUE; }
"false"                 { return FALSE; }

    /* ---- identifiers: "iffy" is 4 chars, the keyword "if" only 2, so munch picks IDENT.
       print_int and print_bool are ordinary identifiers (built-in names, §2.3). ---- */
{LETTER}({LETTER}|{DIGIT})*     { yylval.sval = strdup(yytext);   /* the parser keeps it */
                                  if (yylval.sval == NULL) {
                                      fprintf(stderr, "fplc: out of memory\n");
                                      exit(1);
                                  }
                                  return IDENT; }

    /* ---- integers: "0" alone, or no leading zero ---- */
0|[1-9]{DIGIT}*         { yylval.ival = int_value(yytext); return INT_LIT; }
    /* "007" is longer than INT's "0", so munch picks this error rule. The literal is still
       returned (as 0), so the parser does not report a second error (§2.6). */
0{DIGIT}+               { error_at(yylloc.first_line, yylloc.first_column,
                                   "integer literal '%s' has leading zeros", yytext);
                          yylval.ival = 0;
                          return INT_LIT; }

    /* ---- operators: munch makes "==" one EQ (never two EQUALS) and "->" one ARROW ---- */
"+"                     { return PLUS; }
"-"                     { return MINUS; }
"*"                     { return STAR; }
"/"                     { return SLASH; }
"=="                    { return EQ; }
"!="                    { return NEQ; }
"<"                     { return LT; }
"<="                    { return LE; }
">"                     { return GT; }
">="                    { return GE; }
"&&"                    { return AND; }
"||"                    { return OR; }
"!"                     { return NOT; }
"->"                    { return ARROW; }
"="                     { return EQUALS; }

    /* ---- punctuation ---- */
"("                     { return LPAREN; }
")"                     { return RPAREN; }
","                     { return COMMA; }
":"                     { return COLON; }

<<EOF>>                 { set_eof_location(); return END; }

    /* ---- catch-all, LAST: any other single byte is an error; skip it and go on ---- */
.                       { unsigned char c = (unsigned char)yytext[0];
                          if (c >= 128 || !isprint(c)) {     /* not printable ASCII */
                              error_at(yylloc.first_line, yylloc.first_column,
                                       "unexpected byte '\\x%02X'", c);
                          } else {
                              error_at(yylloc.first_line, yylloc.first_column,
                                       "unexpected character '%c'", c);
                          } }

%%
