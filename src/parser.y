/* parser.y: Bison grammar for Anka (docs/LANGUAGE.md §3.1, §3.2). Builds the AST.
 *
 * Precedence is expressed with grammar LAYERS, one nonterminal per level of the §3.2
 * table, like expression/term/factor in the lecture example:
 *     expr (let, if, fun)  >  or_expr  >  and_expr  >  cmp_expr  >  add_expr
 *     >  mul_expr  >  unary  >  call  >  atom
 * A lower layer binds tighter. Left-recursive rules (add_expr: add_expr '+' mul_expr)
 * make an operator left-associative; cmp_expr has no recursion, so a < b < c is an error.
 * %expect 0 makes Bison stop the build if the grammar ever gets a conflict.
 *
 * Panic-mode recovery (§8.3) uses Bison's built-in "error" token, in these rules:
 *     expr    : error        inside an expression: skip to 'in' 'then' 'else' ')' ','
 *     expr    : IF error ELSE expr   an 'if' that lost its 'then': skip to 'else'
 *     program : program error   at the top level:  skip to the next 'fn' or end of file
 * How Bison uses them after reporting a syntax error:
 *   1. it pops states off its stack until it is back in a state where "error" may come
 *      next (here: wherever an expr was expected, or between two fn definitions);
 *   2. it pretends an "error" token was read there, and shifts it;
 *   3. it throws away input tokens until one that is allowed after that error, for
 *      example 'then' after "if error", and carries on parsing from there.
 * Until 3 tokens have been read successfully, new errors are not reported: they are
 * almost always the same mistake seen again (a cascade). %destructor (below) frees
 * whatever is thrown away. main.c still rejects the program, because error_at() counted
 * the error: recovery improves the report, it never accepts a wrong program.
 */

%code requires {
    #include "ast.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"
#include "diag.h"

int yylex(void);
void yyerror(const char *msg);

Program parsed_program;         /* the result, read by main.c */

/* @1 is the location of the first symbol of a rule; POS(@1) passes its line and column. */
#define POS(loc) (loc).first_line, (loc).first_column
%}

%locations                      /* every symbol gets a line:col (yylloc), set by the lexer */
%define parse.error custom      /* our own message text: yyreport_syntax_error() below */
%define parse.lac full          /* "lookahead correction": makes the expected-token list exact */
%expect 0                       /* zero shift/reduce conflicts, or the build fails */

%union {
    int ival;
    char *sval;
    Node *node;
    Type *type;
    Op op;
    ParamList params;
    Param param;
    NodeList args;
    TypeList types;
    FnDef *fn;
}

/* The strings in quotes are the names used in syntax-error messages. */
%token END 0         "end of file"
%token FN            "'fn'"
%token FUN           "'fun'"
%token LET           "'let'"
%token IN            "'in'"
%token IF            "'if'"
%token THEN          "'then'"
%token ELSE          "'else'"
%token TYPE_INT      "'int'"
%token TYPE_BOOL     "'bool'"
%token TRUE          "'true'"
%token FALSE         "'false'"
%token <sval> IDENT  "identifier"
%token <ival> INT_LIT "integer"
%token PLUS "'+'"  MINUS "'-'"  STAR "'*'"  SLASH "'/'"
%token EQ "'=='"  NEQ "'!='"  LT "'<'"  LE "'<='"  GT "'>'"  GE "'>='"
%token AND "'&&'"  OR "'||'"  NOT "'!'"
%token ARROW "'->'"  EQUALS "'='"
%token LPAREN "'('"  RPAREN "')'"  COMMA "','"  COLON "':'"

%type <node>   expr or_expr and_expr cmp_expr add_expr mul_expr unary call atom
%type <type>   type atype opt_annot
%type <types>  type_list2
%type <op>     cmp_op
%type <params> opt_params params
%type <param>  param
%type <args>   opt_args args
%type <fn>     fndef

/* When Bison throws a value away (after a syntax error), free what it owns. Types are
 * not listed: they are all freed at the end by types_free_all(). */
%destructor { free($$); }               <sval>
%destructor { node_free($$); }          <node>
%destructor { paramlist_free(&$$); }    <params>
%destructor { free($$.name); }          <param>
%destructor { for (int i = 0; i < $$.count; i++) node_free($$.items[i]);
              free($$.items); }          <args>
%destructor { free($$.items); }         <types>
%destructor { free($$->name); paramlist_free(&$$->params);
              node_free($$->body); free($$); } <fn>

%%

/* ---------- program: one or more fn definitions (§5.5: one of them is main) ---------- */

program
    : fndef                 { program_add(&parsed_program, $1); }
    | program fndef         { program_add(&parsed_program, $2); }
    | error                 { /* recovery: skip to the next 'fn' (the broken fn is lost) */ }
    | program error         { /* same, after some good fns */ }
    ;

fndef
    : FN IDENT LPAREN opt_params RPAREN ARROW type EQUALS expr
                            { $$ = fndef_new($2, POS(@2), $4, $7, $9); }
    ;

opt_params
    : %empty                { $$ = (ParamList){ NULL, 0 }; }
    | params                { $$ = $1; }
    ;

params
    : param                 { $$ = (ParamList){ NULL, 0 }; paramlist_add(&$$, $1); }
    | params COMMA param    { $$ = $1; paramlist_add(&$$, $3); }
    ;

param
    : IDENT COLON type      { $$ = (Param){ $1, $3, POS(@1) }; }
    ;

/* ---------- types (§4); "->" is right-associative because the rule is right-recursive ---------- */

type
    : atype                                     { $$ = $1; }
    | atype ARROW type                          { Type **ps = xmalloc(sizeof *ps);
                                                  ps[0] = $1;
                                                  $$ = type_func(1, ps, $3); }
    | LPAREN RPAREN ARROW type                  { $$ = type_func(0, NULL, $4); }
    | LPAREN type_list2 RPAREN ARROW type       { $$ = type_func($2.count, $2.items, $5); }
    ;

/* two or more types separated by commas: the parameters of "(int, bool) -> int" */
type_list2
    : type COMMA type       { $$ = (TypeList){ NULL, 0 };
                              typelist_add(&$$, $1);
                              typelist_add(&$$, $3); }
    | type_list2 COMMA type { $$ = $1; typelist_add(&$$, $3); }
    ;

atype
    : TYPE_INT              { $$ = type_int(); }
    | TYPE_BOOL             { $$ = type_bool(); }
    | LPAREN type RPAREN    { $$ = $2; }
    ;

/* ---------- expressions, lowest precedence first (§3.2) ---------- */

/* Level 1: let / if / fun. Their last part is a full expr, so they extend as far right
 * as possible: "if c then 1 else 2 + 3" puts "2 + 3" in the else branch. */
expr
    : LET IDENT opt_annot EQUALS expr IN expr
                            { $$ = node_let($2, $3, $5, $7, POS(@2)); }
    | IF expr THEN expr ELSE expr
                            { $$ = node_if($2, $4, $6, POS(@1)); }
    | IF error ELSE expr    { node_free($4); $$ = node_int(0, POS(@1)); }
        /* recovery for "if c 1 else 2" (no 'then'): skip to 'else' and keep parsing.
         * Without this rule the parser would skip ahead looking for a 'then', maybe up
         * to the end of the file, and miss every later error. */
    | FUN LPAREN opt_params RPAREN ARROW expr
                            { $$ = node_fun($3, $6, POS(@1)); }
    | or_expr               { $$ = $1; }
    | error                 { $$ = node_int(0, POS(@1)); }
    ;
    /* "error" = recovery (see the top of this file). The value is a placeholder 0, so the
     * tree has no holes (no NULL for later code to trip over). It is never checked or
     * compiled: after a syntax error fplc stops right after parsing (§7). */

opt_annot
    : %empty                { $$ = NULL; }
    | COLON type            { $$ = $2; }
    ;

or_expr                                         /* level 2, left-associative */
    : or_expr OR and_expr   { $$ = node_binary(OP_OR, $1, $3, POS(@2)); }
    | and_expr              { $$ = $1; }
    ;

and_expr                                        /* level 3, left-associative */
    : and_expr AND cmp_expr { $$ = node_binary(OP_AND, $1, $3, POS(@2)); }
    | cmp_expr              { $$ = $1; }
    ;

cmp_expr                                        /* level 4, NOT associative */
    : add_expr cmp_op add_expr  { $$ = node_binary($2, $1, $3, POS(@2)); }
    | add_expr                  { $$ = $1; }
    ;

cmp_op
    : EQ    { $$ = OP_EQ; }
    | NEQ   { $$ = OP_NEQ; }
    | LT    { $$ = OP_LT; }
    | LE    { $$ = OP_LE; }
    | GT    { $$ = OP_GT; }
    | GE    { $$ = OP_GE; }
    ;

add_expr                                        /* level 5, left-associative */
    : add_expr PLUS mul_expr    { $$ = node_binary(OP_ADD, $1, $3, POS(@2)); }
    | add_expr MINUS mul_expr   { $$ = node_binary(OP_SUB, $1, $3, POS(@2)); }
    | mul_expr                  { $$ = $1; }
    ;

mul_expr                                        /* level 6, left-associative */
    : mul_expr STAR unary       { $$ = node_binary(OP_MUL, $1, $3, POS(@2)); }
    | mul_expr SLASH unary      { $$ = node_binary(OP_DIV, $1, $3, POS(@2)); }
    | unary                     { $$ = $1; }
    ;

unary                                           /* level 7, prefix */
    : MINUS unary               { $$ = node_unary(OP_NEG, $2, POS(@1)); }
    | NOT unary                 { $$ = node_unary(OP_NOT, $2, POS(@1)); }
    | call                      { $$ = $1; }
    ;

call                                            /* level 8, postfix: f(x)(y) = (f(x))(y) */
    : call LPAREN opt_args RPAREN   { $$ = node_call($1, $3); }
    | atom                          { $$ = $1; }
    ;

opt_args
    : %empty                { $$ = (NodeList){ NULL, 0 }; }
    | args                  { $$ = $1; }
    ;

args
    : expr                  { $$ = (NodeList){ NULL, 0 }; nodelist_add(&$$, $1); }
    | args COMMA expr       { $$ = $1; nodelist_add(&$$, $3); }
    ;

atom
    : INT_LIT               { $$ = node_int($1, POS(@1)); }
    | TRUE                  { $$ = node_bool(1, POS(@1)); }
    | FALSE                 { $$ = node_bool(0, POS(@1)); }
    | IDENT                 { $$ = node_var($1, POS(@1)); }
    | LPAREN expr RPAREN    { $$ = $2; }
    ;

%%

/* Operators (and '(' of a call) can follow almost any expression, so an "expected"
 * list full of them helps nobody: after "if true" we want "expected 'then'", not
 * "expected 'then', '+', '-', '*', ...". */
static int is_operator(yysymbol_kind_t k)
{
    switch (k) {
    case YYSYMBOL_PLUS: case YYSYMBOL_MINUS: case YYSYMBOL_STAR: case YYSYMBOL_SLASH:
    case YYSYMBOL_EQ: case YYSYMBOL_NEQ: case YYSYMBOL_LT: case YYSYMBOL_LE:
    case YYSYMBOL_GT: case YYSYMBOL_GE: case YYSYMBOL_AND: case YYSYMBOL_OR:
    case YYSYMBOL_LPAREN:
        return 1;
    default:
        return 0;
    }
}

/* Called by Bison on a syntax error, because of "%define parse.error custom".
 * Prints  "unexpected <found>, expected <what>"  (§8.2) at the unexpected token. */
static int yyreport_syntax_error(const yypcontext_t *ctx)
{
    yysymbol_kind_t found = yypcontext_token(ctx);
    const YYLTYPE *loc = yypcontext_location(ctx);
    yysymbol_kind_t all[YYNTOKENS], expected[YYNTOKENS];
    int total = yypcontext_expected_tokens(ctx, all, YYNTOKENS);
    int n = 0;
    char what[160] = "";

    for (int i = 0; i < total; i++) {           /* keep the non-operators */
        if (!is_operator(all[i])) {
            expected[n++] = all[i];
        }
    }
    if (n == 0) {                               /* only operators: keep them all */
        for (int i = 0; i < total; i++) {
            expected[n++] = all[i];
        }
    }

    /* Describe the expected tokens briefly: if an integer could come next, then any
     * expression could, so say that instead of listing a dozen tokens. */
    for (int i = 0; i < n; i++) {
        if (expected[i] == YYSYMBOL_INT_LIT) {
            snprintf(what, sizeof what, ", expected an expression");
        } else if (expected[i] == YYSYMBOL_TYPE_INT && what[0] == '\0') {
            snprintf(what, sizeof what, ", expected a type");
        }
    }
    if (what[0] == '\0' && n >= 1 && n <= 3) {          /* a short list: name them all */
        snprintf(what, sizeof what, ", expected %s", yysymbol_name(expected[0]));
        for (int i = 1; i < n; i++) {
            size_t used = strlen(what);
            snprintf(what + used, sizeof what - used, "%s%s",
                     i == n - 1 ? " or " : ", ", yysymbol_name(expected[i]));
        }
    }

    if (found == YYSYMBOL_IDENT) {
        error_at(loc->first_line, loc->first_column,
                 "unexpected identifier '%s'%s", yylval.sval, what);
    } else if (found == YYSYMBOL_INT_LIT) {
        error_at(loc->first_line, loc->first_column,
                 "unexpected integer '%d'%s", yylval.ival, what);
    } else {
        error_at(loc->first_line, loc->first_column,
                 "unexpected %s%s", yysymbol_name(found), what);
    }
    return 0;
}

/* Bison still calls yyerror for the one message it writes itself ("memory exhausted"). */
void yyerror(const char *msg)
{
    error_at(yylloc.first_line, yylloc.first_column, "%s", msg);
}
