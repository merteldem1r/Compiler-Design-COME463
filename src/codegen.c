/* codegen.c: turns the checked AST into LLVM IR text (a .ll file).
 *
 * Representation (§4, .claude/rules/c-flex.md):  int -> i32 (wraps),  bool -> i1,
 * any function value -> ptr. Since LLVM 15 every pointer is just "ptr", so a function
 * value is simply the address of a function, and calling one is "call i32 %f(i32 %x)".
 *
 * SSA (static single assignment): every LLVM local is assigned exactly once. Anka has
 * no mutation, so this fits: "let x = e in body" does NOT emit an instruction; it only
 * remembers "x means the value of e" while generating body.
 *
 * Names: everything the compiler invents contains a dot (temporaries %t.1, %t.2, ...,
 * the block label L.entry, user functions @anka.f). Anka identifiers can never contain
 * a dot, so they can never clash with these, and a parameter x is simply %x.
 * Built-ins keep their C names (@print_int), because runtime.c defines them.
 *
 * Done so far (walking skeleton): literals, variables, let, unary - and !, + - *,
 * comparisons, calls (direct and through function values).
 * Still to do (Phase 3): if (br + phi), && || (short-circuit), / (div-by-zero check),
 * fun (lambda lifting). These report "not implemented yet" for now.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "codegen.h"
#include "check.h"
#include "diag.h"

static FILE *out;
static int next_temp;                   /* the N of the next %t.N in this function */

/* ------------------------------ values ------------------------------ */

/* What an expression produced: a constant, a temporary, a parameter, or a function. */
typedef enum { V_INT, V_BOOL, V_TEMP, V_LOCAL, V_FN, V_BUILTIN } ValueKind;

typedef struct {
    ValueKind kind;
    int num;                    /* V_INT: the value; V_BOOL: 0/1; V_TEMP: N of %t.N */
    const char *name;           /* V_LOCAL, V_FN, V_BUILTIN */
} Value;

static void put_value(Value v)
{
    switch (v.kind) {
    case V_INT:     fprintf(out, "%d", v.num); break;
    case V_BOOL:    fprintf(out, "%s", v.num ? "true" : "false"); break;
    case V_TEMP:    fprintf(out, "%%t.%d", v.num); break;      /* "%%" prints one '%' */
    case V_LOCAL:   fprintf(out, "%%%s", v.name); break;
    case V_FN:      fprintf(out, "@anka.%s", v.name); break;
    case V_BUILTIN: fprintf(out, "@%s", v.name); break;
    }
}

static Value new_temp(void)
{
    Value v = { V_TEMP, next_temp++, NULL };
    return v;
}

/* The LLVM type of an Anka type. */
static const char *lltype(const Type *t)
{
    switch (t->kind) {
    case TY_INT:  return "i32";
    case TY_BOOL: return "i1";
    default:      return "ptr";         /* TY_FUNC (TY_ERROR never reaches codegen) */
    }
}

/* A parameter or argument of type i1 is marked zeroext: the C calling convention says
 * a bool is passed widened to a full register with zeros, and runtime.c's print_bool
 * is a C function. Marking it everywhere keeps direct and indirect calls consistent. */
static const char *param_attr(const Type *t)
{
    return t->kind == TY_BOOL ? " zeroext" : "";
}

/* ---------------------- environment: name -> Value ---------------------- */

typedef struct { const char *name; Value value; } Entry;

static Entry *env = NULL;
static int env_count = 0;

static void env_push(const char *name, Value v)
{
    env = xrealloc(env, (env_count + 1) * sizeof *env);
    env[env_count++] = (Entry){ name, v };
}

/* Newest binding first (shadowing), then top-level functions, then built-ins. The
 * checker already proved that the name exists. */
static Value lookup(const char *name)
{
    for (int i = env_count - 1; i >= 0; i--) {
        if (strcmp(env[i].name, name) == 0) {
            return env[i].value;
        }
    }
    Value v = { is_builtin(name) ? V_BUILTIN : V_FN, 0, name };
    return v;
}

/* ---------------------------- expressions ---------------------------- */

static Value gen_expr(const Node *n);

static Value not_yet(const Node *n, const char *what)
{
    error_at(n->line, n->col, "code generation for %s is not implemented yet", what);
    Value v = { V_INT, 0, NULL };
    return v;
}

static Value gen_binary(const Node *n)
{
    const char *instr;
    switch (n->as.binary.op) {
    case OP_ADD: instr = "add"; break;          /* plain add/sub/mul wrap around (§6) */
    case OP_SUB: instr = "sub"; break;
    case OP_MUL: instr = "mul"; break;
    case OP_EQ:  instr = "icmp eq"; break;      /* icmp gives an i1 */
    case OP_NEQ: instr = "icmp ne"; break;
    case OP_LT:  instr = "icmp slt"; break;     /* s = signed comparison */
    case OP_LE:  instr = "icmp sle"; break;
    case OP_GT:  instr = "icmp sgt"; break;
    case OP_GE:  instr = "icmp sge"; break;
    case OP_DIV: return not_yet(n, "'/'");
    case OP_AND: return not_yet(n, "'&&'");
    case OP_OR:  return not_yet(n, "'||'");
    default:     return not_yet(n, "this operator");
    }
    Value l = gen_expr(n->as.binary.left);      /* left operand first (§6) */
    Value r = gen_expr(n->as.binary.right);
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = %s %s ", instr, lltype(n->as.binary.left->type));
    put_value(l);
    fprintf(out, ", ");
    put_value(r);
    fprintf(out, "\n");
    return t;
}

static Value gen_unary(const Node *n)
{
    Value x = gen_expr(n->as.unary.operand);
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    if (n->as.unary.op == OP_NEG) {
        fprintf(out, " = sub i32 0, ");         /* -x is 0 - x (wraps for INT_MIN) */
    } else {
        fprintf(out, " = xor i1 ");             /* !b is b xor true */
    }
    put_value(x);
    fprintf(out, n->as.unary.op == OP_NEG ? "\n" : ", true\n");
    return t;
}

/* f(a1, ..., an): callee first, then the arguments left to right (§6), then the call. */
static Value gen_call(const Node *n)
{
    const Node *callee = n->as.call.callee;
    const NodeList *args = &n->as.call.args;
    const Type *ft = callee->type;

    Value f = gen_expr(callee);
    Value *vals = xmalloc((args->count + 1) * sizeof *vals);    /* +1: never malloc(0) */
    for (int i = 0; i < args->count; i++) {
        vals[i] = gen_expr(args->items[i]);
    }

    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = call %s ", lltype(ft->ret));
    put_value(f);
    fprintf(out, "(");
    for (int i = 0; i < args->count; i++) {
        fprintf(out, "%s%s%s ", i > 0 ? ", " : "", lltype(ft->params[i]),
                param_attr(ft->params[i]));
        put_value(vals[i]);
    }
    fprintf(out, ")\n");
    free(vals);
    return t;
}

static Value gen_expr(const Node *n)
{
    Value v = { V_INT, 0, NULL };

    switch (n->kind) {
    case N_INT:
        v.kind = V_INT;
        v.num = n->as.int_value;
        return v;
    case N_BOOL:
        v.kind = V_BOOL;
        v.num = n->as.bool_value;
        return v;
    case N_VAR:
        return lookup(n->as.name);
    case N_UNARY:
        return gen_unary(n);
    case N_BINARY:
        return gen_binary(n);
    case N_LET: {
        Value value = gen_expr(n->as.let.value);
        env_push(n->as.let.name, value);        /* no instruction: x just names the value */
        Value body = gen_expr(n->as.let.body);
        env_count--;
        return body;
    }
    case N_CALL:
        return gen_call(n);
    case N_IF:
        return not_yet(n, "'if'");
    case N_FUN:
        return not_yet(n, "'fun'");
    }
    return v;
}

/* ------------------------------ program ------------------------------ */

static void gen_fn(const FnDef *f)
{
    next_temp = 1;
    env_count = 0;

    fprintf(out, "define %s @anka.%s(", lltype(f->ret), f->name);
    for (int i = 0; i < f->params.count; i++) {
        const Param *p = &f->params.items[i];
        fprintf(out, "%s%s%s %%%s", i > 0 ? ", " : "", lltype(p->type),
                param_attr(p->type), p->name);
        Value v = { V_LOCAL, 0, p->name };
        env_push(p->name, v);
    }
    fprintf(out, ") {\nL.entry:\n");

    Value result = gen_expr(f->body);
    fprintf(out, "  ret %s ", lltype(f->ret));
    put_value(result);
    fprintf(out, "\n}\n\n");
}

void codegen_program(const Program *p, FILE *o, const char *source_name)
{
    out = o;

    fprintf(out, "; generated by fplc from %s\n\n", source_name);

    /* The built-ins live in runtime.c (§5.4). */
    fprintf(out, "declare i32 @print_int(i32)\n");
    fprintf(out, "declare i32 @print_bool(i1 zeroext)\n\n");

    for (int i = 0; i < p->count; i++) {
        gen_fn(p->fns[i]);
    }

    /* The process starts in C's main, which runs Anka's main and ignores its result:
     * the exit status is 0 (§5.5). */
    fprintf(out, "define i32 @main() {\n");
    fprintf(out, "L.entry:\n");
    fprintf(out, "  %%t.1 = call i32 @anka.main()\n");
    fprintf(out, "  ret i32 0\n");
    fprintf(out, "}\n");

    free(env);
    env = NULL;
    env_count = 0;
}
