/* check.c: the type checker (docs/LANGUAGE.md §4, §5; messages in §8.2).
 *
 * Gamma ("Γ" in the spec) is split in two:
 *   - globals: the built-ins and every top-level fn (Γ0), visible everywhere;
 *   - scope:   a stack of local bindings (parameters and lets). A new binding is
 *              pushed on top and popped when its scope ends; lookup searches from the
 *              top down, so the newest binding of a name wins. That is shadowing.
 *
 * Two passes over the program (§5.2): first collect every fn's signature, then check
 * the bodies. Because every signature is known before any body is checked, recursion
 * and mutual recursion (is_even <-> is_odd) need nothing special.
 *
 * Error recovery (§8.3): an expression that fails to check gets type "error", and
 * compatible() accepts "error" anywhere without a new message, so one mistake gives
 * one diagnostic instead of a cascade.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "check.h"
#include "diag.h"

/* ---------------------------- Γ0: globals ---------------------------- */

typedef struct {
    const char *name;
    Type *type;
    int line, col;              /* where it was defined (0:0 for a built-in) */
} Global;

static Global *globals = NULL;
static int nglobals = 0;

static void add_global(const char *name, Type *type, int line, int col)
{
    globals = xrealloc(globals, (nglobals + 1) * sizeof *globals);
    globals[nglobals++] = (Global){ name, type, line, col };
}

static Global *find_global(const char *name)
{
    for (int i = 0; i < nglobals; i++) {
        if (strcmp(globals[i].name, name) == 0) {
            return &globals[i];
        }
    }
    return NULL;
}

int is_builtin(const char *name)
{
    return strcmp(name, "print_int") == 0 || strcmp(name, "print_bool") == 0;
}

/* --------------------------- local scope stack --------------------------- */

typedef struct {
    const char *name;
    Type *type;
    int line, col;              /* where it was bound, for the capture message */
} Binding;

static Binding *scope = NULL;
static int scope_count = 0;

/* Capture rule (§5.3): inside "fun (...) -> body", the body may not use a binding of an
 * enclosing function. When we enter a fun, fun_floor is set to the current stack height:
 * a binding found BELOW the floor belongs to an outer function, so using it is an error. */
static int fun_floor = 0;

static void push(const char *name, Type *type, int line, int col)
{
    scope = xrealloc(scope, (scope_count + 1) * sizeof *scope);
    scope[scope_count++] = (Binding){ name, type, line, col };
}

static void pop(int n)
{
    scope_count -= n;
}

/* ------------------------------ helpers ------------------------------ */

/* Like type_equal(), but "error" matches anything (no cascades), at any depth. */
static int compatible(const Type *a, const Type *b)
{
    if (a->kind == TY_ERROR || b->kind == TY_ERROR) {
        return 1;
    }
    if (a->kind != b->kind) {
        return 0;
    }
    if (a->kind != TY_FUNC) {
        return 1;
    }
    if (a->nparams != b->nparams || !compatible(a->ret, b->ret)) {
        return 0;
    }
    for (int i = 0; i < a->nparams; i++) {
        if (!compatible(a->params[i], b->params[i])) {
            return 0;
        }
    }
    return 1;
}

/* The function type "(param types) -> ret" of a parameter list. */
static Type *params_type(const ParamList *ps, Type *ret)
{
    Type **types = NULL;
    if (ps->count > 0) {
        types = xmalloc(ps->count * sizeof *types);
        for (int i = 0; i < ps->count; i++) {
            types[i] = ps->items[i].type;
        }
    }
    return type_func(ps->count, types, ret);
}

/* Reports "duplicate parameter 'x'" for the second x in one parameter list. */
static void check_duplicate_params(const ParamList *ps)
{
    for (int i = 0; i < ps->count; i++) {
        for (int j = 0; j < i; j++) {
            if (strcmp(ps->items[i].name, ps->items[j].name) == 0) {
                error_at(ps->items[i].line, ps->items[i].col,
                         "duplicate parameter '%s'", ps->items[i].name);
                break;
            }
        }
    }
}

static void push_params(const ParamList *ps)
{
    for (int i = 0; i < ps->count; i++) {
        push(ps->items[i].name, ps->items[i].type, ps->items[i].line, ps->items[i].col);
    }
}

/* ---------------------------- expressions ---------------------------- */

static Type *check_expr(Node *n);

/* Checks one operand of an operator: "left operand of '+': expected int, found bool". */
static void expect_operand(Node *operand, Type *want, const char *which, Op op)
{
    Type *found = check_expr(operand);
    if (!compatible(found, want)) {
        char w[256], f[256];
        type_print(want, w, sizeof w);
        type_print(found, f, sizeof f);
        error_at(operand->line, operand->col, "%s of '%s': expected %s, found %s",
                 which, op_text(op), w, f);
    }
}

static Type *check_var(Node *n)
{
    const char *name = n->as.name;

    for (int i = scope_count - 1; i >= 0; i--) {        /* newest binding first */
        if (strcmp(scope[i].name, name) == 0) {
            if (i < fun_floor) {
                error_at(n->line, n->col,
                         "anonymous function cannot capture '%s' (bound at %d:%d); "
                         "pass it as a parameter instead",
                         name, scope[i].line, scope[i].col);
            }
            return scope[i].type;   /* the type is known, so no cascade after a capture */
        }
    }
    Global *g = find_global(name);
    if (g != NULL) {
        return g->type;
    }
    error_at(n->line, n->col, "unbound variable '%s'", name);
    return type_error();
}

static Type *check_binary(Node *n)
{
    Op op = n->as.binary.op;
    Node *left = n->as.binary.left, *right = n->as.binary.right;

    switch (op) {
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:         /* int, int -> int */
        expect_operand(left, type_int(), "left operand", op);
        expect_operand(right, type_int(), "right operand", op);
        return type_int();
    case OP_LT: case OP_LE: case OP_GT: case OP_GE:             /* int, int -> bool */
        expect_operand(left, type_int(), "left operand", op);
        expect_operand(right, type_int(), "right operand", op);
        return type_bool();
    case OP_AND: case OP_OR:                                    /* bool, bool -> bool */
        expect_operand(left, type_bool(), "left operand", op);
        expect_operand(right, type_bool(), "right operand", op);
        return type_bool();
    case OP_EQ: case OP_NEQ: {                                  /* T, T -> bool, T int or bool */
        Type *l = check_expr(left);
        Type *r = check_expr(right);
        if (l->kind == TY_ERROR || r->kind == TY_ERROR) {
            return type_bool();
        }
        if (l->kind == TY_FUNC || r->kind == TY_FUNC) {
            error_at(n->line, n->col, "cannot compare functions with '%s'", op_text(op));
        } else if (!type_equal(l, r)) {
            char a[256], b[256];
            type_print(l, a, sizeof a);
            type_print(r, b, sizeof b);
            error_at(n->line, n->col, "'%s' needs two values of the same type: found %s and %s",
                     op_text(op), a, b);
        }
        return type_bool();
    }
    default:
        return type_error();                /* OP_NEG / OP_NOT are unary, never here */
    }
}

static Type *check_if(Node *n)
{
    Node *cond = n->as.if_e.cond;
    Type *c = check_expr(cond);
    if (!compatible(c, type_bool())) {
        char f[256];
        type_print(c, f, sizeof f);
        error_at(cond->line, cond->col, "condition of 'if': expected bool, found %s", f);
    }
    Type *t1 = check_expr(n->as.if_e.then_e);
    Type *t2 = check_expr(n->as.if_e.else_e);
    if (t1->kind == TY_ERROR) {
        return t2;
    }
    if (t2->kind == TY_ERROR) {
        return t1;
    }
    if (!compatible(t1, t2)) {
        char a[256], b[256];
        type_print(t1, a, sizeof a);
        type_print(t2, b, sizeof b);
        error_at(n->line, n->col,
                 "branches of 'if' have different types: 'then' is %s, 'else' is %s", a, b);
        return type_error();
    }
    return t1;
}

static Type *check_let(Node *n)
{
    Type *value = check_expr(n->as.let.value);
    Type *bound = value;
    if (n->as.let.annot != NULL) {
        if (!compatible(value, n->as.let.annot)) {
            char a[256], v[256];
            type_print(n->as.let.annot, a, sizeof a);
            type_print(value, v, sizeof v);
            error_at(n->line, n->col, "'%s' is declared %s, but its value has type %s",
                     n->as.let.name, a, v);
        }
        bound = n->as.let.annot;        /* trust the annotation from here on */
    }
    push(n->as.let.name, bound, n->line, n->col);
    Type *body = check_expr(n->as.let.body);    /* x is visible only in the body */
    pop(1);
    return body;
}

static Type *check_fun(Node *n)
{
    ParamList *ps = &n->as.fun.params;
    check_duplicate_params(ps);

    int saved_floor = fun_floor;
    fun_floor = scope_count;            /* everything below this is the enclosing function's */
    push_params(ps);
    Type *body = check_expr(n->as.fun.body);
    pop(ps->count);
    fun_floor = saved_floor;

    return params_type(ps, body);
}

static Type *check_call(Node *n)
{
    Node *callee = n->as.call.callee;
    NodeList *args = &n->as.call.args;
    Type *f = check_expr(callee);
    char what[300];                     /* how the messages name the callee */

    if (callee->kind == N_VAR) {
        snprintf(what, sizeof what, "'%s'", callee->as.name);
    } else {
        snprintf(what, sizeof what, "the function");
    }

    if (f->kind != TY_FUNC) {
        if (f->kind != TY_ERROR) {      /* a callee that already failed was reported */
            char t[256];
            type_print(f, t, sizeof t);
            error_at(n->line, n->col, "%s is not a function, it has type %s", what, t);
        }
        for (int i = 0; i < args->count; i++) {
            check_expr(args->items[i]);         /* still find the errors inside the args */
        }
        return type_error();
    }

    if (args->count != f->nparams) {
        error_at(n->line, n->col,
                 "%s expects %d argument%s, found %d (Anka has no partial application)",
                 what, f->nparams, f->nparams == 1 ? "" : "s", args->count);
        for (int i = 0; i < args->count; i++) {
            check_expr(args->items[i]);
        }
        return f->ret;                  /* the result type is still known */
    }

    for (int i = 0; i < args->count; i++) {
        Node *arg = args->items[i];
        Type *a = check_expr(arg);
        if (!compatible(a, f->params[i])) {
            char want[256], found[256];
            type_print(f->params[i], want, sizeof want);
            type_print(a, found, sizeof found);
            error_at(arg->line, arg->col, "argument %d of %s: expected %s, found %s",
                     i + 1, what, want, found);
        }
    }
    return f->ret;
}

/* Computes the type of n (Γ ⊢ n : T), reports errors, and stores the type in n->type. */
static Type *check_expr(Node *n)
{
    Type *t = type_error();

    switch (n->kind) {
    case N_INT:    t = type_int();  break;
    case N_BOOL:   t = type_bool(); break;
    case N_VAR:    t = check_var(n); break;
    case N_UNARY: {
        Op op = n->as.unary.op;
        t = (op == OP_NEG) ? type_int() : type_bool();     /* -int : int,  !bool : bool */
        expect_operand(n->as.unary.operand, t, "operand", op);
        break;
    }
    case N_BINARY: t = check_binary(n); break;
    case N_IF:     t = check_if(n);     break;
    case N_LET:    t = check_let(n);    break;
    case N_FUN:    t = check_fun(n);    break;
    case N_CALL:   t = check_call(n);   break;
    }
    n->type = t;
    return t;
}

/* ------------------------------ program ------------------------------ */

void check_program(Program *p)
{
    /* Γ0 starts with the built-ins (§5.4). */
    Type **one_int = xmalloc(sizeof *one_int);
    Type **one_bool = xmalloc(sizeof *one_bool);
    one_int[0] = type_int();
    one_bool[0] = type_bool();
    add_global("print_int", type_func(1, one_int, type_int()), 0, 0);
    add_global("print_bool", type_func(1, one_bool, type_int()), 0, 0);

    /* Pass 1: collect every signature, so bodies may call functions defined later. */
    for (int i = 0; i < p->count; i++) {
        FnDef *f = p->fns[i];
        f->type = params_type(&f->params, f->ret);
        check_duplicate_params(&f->params);

        Global *g = find_global(f->name);
        if (g != NULL && is_builtin(f->name)) {
            error_at(f->line, f->col, "cannot redefine built-in '%s'", f->name);
        } else if (g != NULL) {
            error_at(f->line, f->col, "duplicate function '%s' (first defined at %d:%d)",
                     f->name, g->line, g->col);
        } else {
            add_global(f->name, f->type, f->line, f->col);
        }
    }

    /* The program must have fn main() -> int (§5.5). */
    Global *m = find_global("main");
    if (m == NULL) {
        error_at(1, 1, "missing 'fn main() -> int'");
    } else if (m->type->nparams != 0 || m->type->ret->kind != TY_INT) {
        char t[256];
        type_print(m->type, t, sizeof t);
        error_at(m->line, m->col, "'main' must have type () -> int, found %s", t);
    }

    /* Pass 2: check each body against its declared return type. */
    for (int i = 0; i < p->count; i++) {
        FnDef *f = p->fns[i];
        scope_count = 0;
        fun_floor = 0;
        push_params(&f->params);
        Type *body = check_expr(f->body);
        if (!compatible(body, f->ret)) {
            char want[256], found[256];
            type_print(f->ret, want, sizeof want);
            type_print(body, found, sizeof found);
            error_at(f->body->line, f->body->col,
                     "body of '%s': expected %s (the declared return type), found %s",
                     f->name, want, found);
        }
        pop(f->params.count);
    }

    free(globals);
    globals = NULL;
    nglobals = 0;
    free(scope);
    scope = NULL;
    scope_count = 0;
}
