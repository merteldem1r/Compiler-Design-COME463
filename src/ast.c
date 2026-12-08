/* ast.c: constructors, printer and free functions for the AST (see ast.h).
 *
 * Positions: each node remembers the line:col that an error about it should point at.
 *   literal / variable : the token itself
 *   unary / binary     : the operator ('-' in "-x", '+' in "a + b"); a division-by-zero
 *                        runtime error points at the '/' (LANGUAGE.md §6)
 *   if / fun           : the keyword
 *   let                : the bound name ("let x = ..." points at x)
 *   call               : the start of the callee ("f(1, 2)" points at f)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (p == NULL) {
        fprintf(stderr, "fplc: out of memory\n");
        exit(1);
    }
    return p;
}

void *xrealloc(void *p, size_t size)
{
    p = realloc(p, size);
    if (p == NULL) {
        fprintf(stderr, "fplc: out of memory\n");
        exit(1);
    }
    return p;
}

/* ================================ types ================================ */

/* int, bool and error have no fields worth copying, so one shared object each is enough. */
static Type int_type   = { TY_INT,   0, NULL, NULL, NULL };
static Type bool_type  = { TY_BOOL,  0, NULL, NULL, NULL };
static Type error_type = { TY_ERROR, 0, NULL, NULL, NULL };

Type *type_int(void)   { return &int_type; }
Type *type_bool(void)  { return &bool_type; }
Type *type_error(void) { return &error_type; }

/* Function types are shared too (a parameter's type is also part of its fn's type), so
 * nobody "owns" one. Instead every function type goes on this list when it is created,
 * and types_free_all() frees the whole list once, at the end of main(). */
static Type *all_func_types = NULL;

Type *type_func(int nparams, Type **params, Type *ret)
{
    Type *t = xmalloc(sizeof *t);
    t->kind = TY_FUNC;
    t->nparams = nparams;
    t->params = params;
    t->ret = ret;
    t->next_alloc = all_func_types;
    all_func_types = t;
    return t;
}

void types_free_all(void)
{
    while (all_func_types != NULL) {
        Type *next = all_func_types->next_alloc;
        free(all_func_types->params);
        free(all_func_types);
        all_func_types = next;
    }
}

/* Structural equality (§4): same kind, and for functions the same parameter and return types. */
int type_equal(const Type *a, const Type *b)
{
    if (a->kind != b->kind) {
        return 0;
    }
    if (a->kind != TY_FUNC) {
        return 1;
    }
    if (a->nparams != b->nparams || !type_equal(a->ret, b->ret)) {
        return 0;
    }
    for (int i = 0; i < a->nparams; i++) {
        if (!type_equal(a->params[i], b->params[i])) {
            return 0;
        }
    }
    return 1;
}

/* Append text to buf without ever writing past its end (a very long type is cut off). */
static void append(char *buf, size_t size, const char *text)
{
    size_t used = strlen(buf);
    if (used + 1 < size) {
        snprintf(buf + used, size - used, "%s", text);
    }
}

static void type_append(const Type *t, char *buf, size_t size)
{
    switch (t->kind) {
    case TY_INT:   append(buf, size, "int");   break;
    case TY_BOOL:  append(buf, size, "bool");  break;
    case TY_ERROR: append(buf, size, "error"); break;
    case TY_FUNC:
        /* One non-function parameter is written bare: "int -> int". Otherwise the
         * parameters go in parentheses: "() -> int", "(int, bool) -> int", and
         * "(int -> int) -> int" (without them it would read as int -> (int -> int)). */
        if (t->nparams == 1 && t->params[0]->kind != TY_FUNC) {
            type_append(t->params[0], buf, size);
        } else {
            append(buf, size, "(");
            for (int i = 0; i < t->nparams; i++) {
                if (i > 0) {
                    append(buf, size, ", ");
                }
                type_append(t->params[i], buf, size);
            }
            append(buf, size, ")");
        }
        append(buf, size, " -> ");
        type_append(t->ret, buf, size);   /* "->" is right-associative: no parentheses needed */
        break;
    }
}

void type_print(const Type *t, char *buf, size_t size)
{
    buf[0] = '\0';
    type_append(t, buf, size);
}

/* ================================ lists ================================ */
/* Each list grows by one element at a time with realloc, as in the lecture's parser.y. */

void typelist_add(TypeList *l, Type *t)
{
    l->items = xrealloc(l->items, (l->count + 1) * sizeof *l->items);
    l->items[l->count++] = t;
}

void paramlist_add(ParamList *l, Param p)
{
    l->items = xrealloc(l->items, (l->count + 1) * sizeof *l->items);
    l->items[l->count++] = p;
}

void nodelist_add(NodeList *l, Node *n)
{
    l->items = xrealloc(l->items, (l->count + 1) * sizeof *l->items);
    l->items[l->count++] = n;
}

void paramlist_free(ParamList *l)
{
    for (int i = 0; i < l->count; i++) {
        free(l->items[i].name);         /* the types are freed by types_free_all() */
    }
    free(l->items);
    l->items = NULL;
    l->count = 0;
}

/* ================================ nodes ================================ */

static Node *new_node(NodeKind kind, int line, int col)
{
    Node *n = xmalloc(sizeof *n);
    memset(n, 0, sizeof *n);
    n->kind = kind;
    n->line = line;
    n->col = col;
    n->type = NULL;
    return n;
}

Node *node_int(int value, int line, int col)
{
    Node *n = new_node(N_INT, line, col);
    n->as.int_value = value;
    return n;
}

Node *node_bool(int value, int line, int col)
{
    Node *n = new_node(N_BOOL, line, col);
    n->as.bool_value = value;
    return n;
}

Node *node_var(char *name, int line, int col)
{
    Node *n = new_node(N_VAR, line, col);
    n->as.name = name;                  /* the node now owns the string from the lexer */
    return n;
}

Node *node_unary(Op op, Node *operand, int line, int col)
{
    Node *n = new_node(N_UNARY, line, col);
    n->as.unary.op = op;
    n->as.unary.operand = operand;
    return n;
}

Node *node_binary(Op op, Node *left, Node *right, int line, int col)
{
    Node *n = new_node(N_BINARY, line, col);
    n->as.binary.op = op;
    n->as.binary.left = left;
    n->as.binary.right = right;
    return n;
}

Node *node_if(Node *cond, Node *then_e, Node *else_e, int line, int col)
{
    Node *n = new_node(N_IF, line, col);
    n->as.if_e.cond = cond;
    n->as.if_e.then_e = then_e;
    n->as.if_e.else_e = else_e;
    return n;
}

Node *node_let(char *name, Type *annot, Node *value, Node *body, int line, int col)
{
    Node *n = new_node(N_LET, line, col);
    n->as.let.name = name;
    n->as.let.annot = annot;
    n->as.let.value = value;
    n->as.let.body = body;
    return n;
}

Node *node_fun(ParamList params, Node *body, int line, int col)
{
    Node *n = new_node(N_FUN, line, col);
    n->as.fun.params = params;
    n->as.fun.body = body;
    return n;
}

Node *node_call(Node *callee, NodeList args)
{
    Node *n = new_node(N_CALL, callee->line, callee->col);
    n->as.call.callee = callee;
    n->as.call.args = args;
    return n;
}

void node_free(Node *n)
{
    if (n == NULL) {
        return;
    }
    switch (n->kind) {
    case N_INT:
    case N_BOOL:
        break;
    case N_VAR:
        free(n->as.name);
        break;
    case N_UNARY:
        node_free(n->as.unary.operand);
        break;
    case N_BINARY:
        node_free(n->as.binary.left);
        node_free(n->as.binary.right);
        break;
    case N_IF:
        node_free(n->as.if_e.cond);
        node_free(n->as.if_e.then_e);
        node_free(n->as.if_e.else_e);
        break;
    case N_LET:
        free(n->as.let.name);
        node_free(n->as.let.value);
        node_free(n->as.let.body);
        break;
    case N_FUN:
        paramlist_free(&n->as.fun.params);
        node_free(n->as.fun.body);
        break;
    case N_CALL:
        node_free(n->as.call.callee);
        for (int i = 0; i < n->as.call.args.count; i++) {
            node_free(n->as.call.args.items[i]);
        }
        free(n->as.call.args.items);
        break;
    }
    free(n);
}

/* ============================== top level ============================== */

FnDef *fndef_new(char *name, int line, int col, ParamList params, Type *ret, Node *body)
{
    FnDef *f = xmalloc(sizeof *f);
    f->name = name;
    f->line = line;
    f->col = col;
    f->params = params;
    f->ret = ret;
    f->body = body;
    f->type = NULL;
    return f;
}

void program_add(Program *p, FnDef *f)
{
    p->fns = xrealloc(p->fns, (p->count + 1) * sizeof *p->fns);
    p->fns[p->count++] = f;
}

void program_free(Program *p)
{
    for (int i = 0; i < p->count; i++) {
        FnDef *f = p->fns[i];
        free(f->name);
        paramlist_free(&f->params);
        node_free(f->body);
        free(f);
    }
    free(p->fns);
    p->fns = NULL;
    p->count = 0;
}

/* ============================ --emit-ast (§9) ============================ */

const char *op_text(Op op)
{
    switch (op) {
    case OP_ADD: return "+";
    case OP_SUB: return "-";
    case OP_MUL: return "*";
    case OP_DIV: return "/";
    case OP_EQ:  return "==";
    case OP_NEQ: return "!=";
    case OP_LT:  return "<";
    case OP_LE:  return "<=";
    case OP_GT:  return ">";
    case OP_GE:  return ">=";
    case OP_AND: return "&&";
    case OP_OR:  return "||";
    case OP_NEG: return "-";
    case OP_NOT: return "!";
    }
    return "?";
}

/* "(x: int, f: int -> int)" */
static void print_params(const ParamList *l)
{
    char buf[256];
    printf("(");
    for (int i = 0; i < l->count; i++) {
        type_print(l->items[i].type, buf, sizeof buf);
        printf("%s%s: %s", i > 0 ? ", " : "", l->items[i].name, buf);
    }
    printf(")");
}

/* One node per line; children are indented two more spaces than their parent. */
static void print_node(const Node *n, int indent)
{
    char buf[256];
    printf("%*s", indent, "");          /* print `indent` spaces */
    switch (n->kind) {
    case N_INT:
        printf("Int %d\n", n->as.int_value);
        break;
    case N_BOOL:
        printf("Bool %s\n", n->as.bool_value ? "true" : "false");
        break;
    case N_VAR:
        printf("Var %s\n", n->as.name);
        break;
    case N_UNARY:
        printf("Unary %s\n", op_text(n->as.unary.op));
        print_node(n->as.unary.operand, indent + 2);
        break;
    case N_BINARY:
        printf("Binary %s\n", op_text(n->as.binary.op));
        print_node(n->as.binary.left, indent + 2);
        print_node(n->as.binary.right, indent + 2);
        break;
    case N_IF:
        printf("If\n");
        print_node(n->as.if_e.cond, indent + 2);
        print_node(n->as.if_e.then_e, indent + 2);
        print_node(n->as.if_e.else_e, indent + 2);
        break;
    case N_LET:
        if (n->as.let.annot != NULL) {
            type_print(n->as.let.annot, buf, sizeof buf);
            printf("Let %s: %s\n", n->as.let.name, buf);
        } else {
            printf("Let %s\n", n->as.let.name);
        }
        print_node(n->as.let.value, indent + 2);
        print_node(n->as.let.body, indent + 2);
        break;
    case N_FUN:
        printf("Fun ");
        print_params(&n->as.fun.params);
        printf("\n");
        print_node(n->as.fun.body, indent + 2);
        break;
    case N_CALL:
        printf("Call\n");
        print_node(n->as.call.callee, indent + 2);
        for (int i = 0; i < n->as.call.args.count; i++) {
            print_node(n->as.call.args.items[i], indent + 2);
        }
        break;
    }
}

void ast_print(const Program *p)
{
    char buf[256];
    printf("Program\n");
    for (int i = 0; i < p->count; i++) {
        const FnDef *f = p->fns[i];
        type_print(f->ret, buf, sizeof buf);
        printf("  Fn %s", f->name);
        print_params(&f->params);
        printf(" -> %s\n", buf);
        print_node(f->body, 4);
    }
}
