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
 * Blocks: a function's code is split into basic blocks, each starting with a label.
 * "if", "&&", "||" and "/" jump between blocks with "br"; where two paths meet again,
 * "phi" picks the value of the path we actually came from (see gen_if).
 *
 * Names: everything the compiler invents contains a dot (temporaries %t.1, labels
 * L.entry / L.then.1, user functions @anka.f, lifted lambdas @anka.fun.0). Anka
 * identifiers can never contain a dot, so they can never clash with these, and a
 * parameter x is simply %x. Built-ins and runtime helpers keep their C names
 * (@print_int, @anka_div_by_zero), because runtime.c defines them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "codegen.h"
#include "check.h"

static FILE *out;
static int next_temp;                   /* the N of the next %t.N in this function */
static int next_label;                  /* the N of the next L.then.N, L.rhs.N, ... */
static char cur_label[32];              /* the block we are writing into right now */

/* ------------------------------ values ------------------------------ */

/* What an expression produced: a constant, a temporary, a parameter, or a function. */
typedef enum { V_INT, V_BOOL, V_TEMP, V_LOCAL, V_FN, V_BUILTIN, V_LAMBDA } ValueKind;

typedef struct {
    ValueKind kind;
    int num;                    /* V_INT: the value; V_BOOL: 0/1; V_TEMP: N of %t.N;
                                   V_LAMBDA: N of @anka.fun.N */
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
    case V_LAMBDA:  fprintf(out, "@anka.fun.%d", v.num); break;
    }
}

static Value int_const(int x)
{
    Value v = { V_INT, x, NULL };
    return v;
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

/* -------------------------- small emit helpers -------------------------- */

/* Writes "  %t.N = op ty a, b" and returns %t.N.   e.g.  %t.2 = add i32 %t.1, 2 */
static Value emit_op(const char *op, const char *ty, Value a, Value b)
{
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = %s %s ", op, ty);
    put_value(a);
    fprintf(out, ", ");
    put_value(b);
    fprintf(out, "\n");
    return t;
}

/* Writes "  %t.N = select i1 c, i32 a, i32 b": a if c is true, else b (no jump). */
static Value emit_select(Value c, Value a, Value b)
{
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = select i1 ");
    put_value(c);
    fprintf(out, ", i32 ");
    put_value(a);
    fprintf(out, ", i32 ");
    put_value(b);
    fprintf(out, "\n");
    return t;
}

/* Writes "  br i1 c, label %L.<yes>.k, label %L.<no>.k": jump to yes if c is true. */
static void emit_branch(Value c, const char *yes, const char *no, int k)
{
    fprintf(out, "  br i1 ");
    put_value(c);
    fprintf(out, ", label %%L.%s.%d, label %%L.%s.%d\n", yes, k, no, k);
}

/* Starts a new block "L.<what>.k:" and remembers that we are now writing into it. */
static void start_block(const char *what, int k)
{
    snprintf(cur_label, sizeof cur_label, "L.%s.%d", what, k);
    fprintf(out, "%s:\n", cur_label);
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

/* ---------------------- lambdas waiting to be written ---------------------- */

/* A "fun" can't be written in the middle of the function that contains it. So when we
 * meet one, we only give it a number N and use its address @anka.fun.N as the value;
 * the function itself is written later, after the top-level functions (lambda lifting).
 * This works because a lambda may not capture anything (§5.3): it needs nothing from
 * the function around it. */
static const Node **lambdas = NULL;
static int nlambdas = 0;

/* ---------------------------- expressions ---------------------------- */

static Value gen_expr(const Node *n);

/* if c then a else b:
 *
 *       br i1 %c, label %L.then.1, label %L.else.1
 *   L.then.1:   ...a...   br label %L.join.1
 *   L.else.1:   ...b...   br label %L.join.1
 *   L.join.1:   %t.5 = phi i32 [ a, %L.then.1 ], [ b, %L.else.1 ]
 *
 * phi = "a if we arrived from the then-side, b if from the else-side". The labels in
 * the phi must be the blocks that actually jump to join, which are not always L.then.1
 * and L.else.1: a branch containing its own if or / ends in a later block. So we read
 * cur_label at the END of each branch. */
static Value gen_if(const Node *n)
{
    char then_end[32], else_end[32];
    Value c = gen_expr(n->as.if_e.cond);
    int k = next_label++;
    emit_branch(c, "then", "else", k);

    start_block("then", k);
    Value a = gen_expr(n->as.if_e.then_e);
    strcpy(then_end, cur_label);
    fprintf(out, "  br label %%L.join.%d\n", k);

    start_block("else", k);
    Value b = gen_expr(n->as.if_e.else_e);
    strcpy(else_end, cur_label);
    fprintf(out, "  br label %%L.join.%d\n", k);

    start_block("join", k);
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = phi %s [ ", lltype(n->type));
    put_value(a);
    fprintf(out, ", %%%s ], [ ", then_end);
    put_value(b);
    fprintf(out, ", %%%s ]\n", else_end);
    return t;
}

/* a && b, a || b with short-circuit (§6): b is computed only when it decides the result.
 *
 *   a && b:   br i1 a, label %L.rhs.k, label %L.end.k      (a false: skip b)
 *   a || b:   br i1 a, label %L.end.k, label %L.rhs.k      (a true:  skip b)
 *   L.rhs.k:  ...b...   br label %L.end.k
 *   L.end.k:  %t = phi i1 [ false (&&) / true (||), <block of a> ], [ b, <block of b> ]
 */
static Value gen_logic(const Node *n)
{
    int is_and = (n->as.binary.op == OP_AND);
    char left_end[32], rhs_end[32];

    Value l = gen_expr(n->as.binary.left);
    strcpy(left_end, cur_label);
    int k = next_label++;
    if (is_and) {
        emit_branch(l, "rhs", "end", k);
    } else {
        emit_branch(l, "end", "rhs", k);
    }

    start_block("rhs", k);
    Value r = gen_expr(n->as.binary.right);
    strcpy(rhs_end, cur_label);
    fprintf(out, "  br label %%L.end.%d\n", k);

    start_block("end", k);
    Value t = new_temp();
    fprintf(out, "  ");
    put_value(t);
    fprintf(out, " = phi i1 [ %s, %%%s ], [ ", is_and ? "false" : "true", left_end);
    put_value(r);
    fprintf(out, ", %%%s ]\n", rhs_end);
    return t;
}

/* a / b (§6):
 *  1. b == 0: call the runtime, which prints "file:line:col: runtime error: division by
 *     zero" and exits with status 1. The position is the '/' token.
 *  2. b == -1: LLVM's sdiv is undefined for INT_MIN / -1 (the true answer doesn't fit
 *     in 32 bits). But x / -1 is just -x, and "sub i32 0, x" wraps INT_MIN to INT_MIN,
 *     as the spec wants. So for -1 we divide by 1 instead (never -1) and then pick -x.
 */
static Value gen_div(const Node *n)
{
    Value l = gen_expr(n->as.binary.left);      /* left operand first (§6) */
    Value r = gen_expr(n->as.binary.right);
    int k = next_label++;

    Value is_zero = emit_op("icmp eq", "i32", r, int_const(0));
    emit_branch(is_zero, "divzero", "divok", k);

    start_block("divzero", k);
    fprintf(out, "  call void @anka_div_by_zero(ptr @anka.src, i32 %d, i32 %d)\n",
            n->line, n->col);
    fprintf(out, "  unreachable\n");            /* the runtime never returns here */

    start_block("divok", k);
    Value is_m1 = emit_op("icmp eq", "i32", r, int_const(-1));
    Value safe = emit_select(is_m1, int_const(1), r);   /* never divide by -1 */
    Value quot = emit_op("sdiv", "i32", l, safe);       /* sdiv rounds toward zero */
    Value neg = emit_op("sub", "i32", int_const(0), l); /* -x, wraps for INT_MIN */
    return emit_select(is_m1, neg, quot);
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
    case OP_DIV: return gen_div(n);
    case OP_AND:
    case OP_OR:  return gen_logic(n);
    default:     instr = "add"; break;          /* OP_NEG/OP_NOT are unary, never here */
    }
    Value l = gen_expr(n->as.binary.left);      /* left operand first (§6) */
    Value r = gen_expr(n->as.binary.right);
    return emit_op(instr, lltype(n->as.binary.left->type), l, r);
}

static Value gen_unary(const Node *n)
{
    Value x = gen_expr(n->as.unary.operand);
    if (n->as.unary.op == OP_NEG) {
        return emit_op("sub", "i32", int_const(0), x);     /* -x is 0 - x (wraps) */
    }
    Value yes = { V_BOOL, 1, NULL };
    return emit_op("xor", "i1", x, yes);                    /* !b is b xor true */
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

/* fun (...) -> body: queue it for later and use its address as the value. */
static Value gen_fun(const Node *n)
{
    lambdas = xrealloc(lambdas, (nlambdas + 1) * sizeof *lambdas);
    lambdas[nlambdas] = n;
    Value v = { V_LAMBDA, nlambdas, NULL };
    nlambdas++;
    return v;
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
    case N_IF:
        return gen_if(n);
    case N_LET: {
        Value value = gen_expr(n->as.let.value);
        env_push(n->as.let.name, value);        /* no instruction: x just names the value */
        Value body = gen_expr(n->as.let.body);
        env_count--;
        return body;
    }
    case N_FUN:
        return gen_fun(n);
    case N_CALL:
        return gen_call(n);
    }
    return v;
}

/* ------------------------------ program ------------------------------ */

/* One LLVM function: "define <ret> <self>(<params>) { L.entry: ... ret <ret> <value> }".
 * Used for every top-level fn and for every lifted lambda. */
static void emit_function(Value self, const ParamList *ps, const Type *ret, const Node *body)
{
    next_temp = 1;                      /* temporaries and labels restart per function */
    next_label = 1;
    env_count = 0;                      /* nothing is visible from another function */
    strcpy(cur_label, "L.entry");

    fprintf(out, "define %s ", lltype(ret));
    put_value(self);
    fprintf(out, "(");
    for (int i = 0; i < ps->count; i++) {
        const Param *p = &ps->items[i];
        fprintf(out, "%s%s%s %%%s", i > 0 ? ", " : "", lltype(p->type),
                param_attr(p->type), p->name);
        Value v = { V_LOCAL, 0, p->name };
        env_push(p->name, v);
    }
    fprintf(out, ") {\nL.entry:\n");

    Value result = gen_expr(body);
    fprintf(out, "  ret %s ", lltype(ret));
    put_value(result);
    fprintf(out, "\n}\n\n");
}

/* The source file name as a C string inside the module, for the runtime error message.
 * Characters that can't appear inside c"..." are written as \XX (hex). */
static void emit_source_name(const char *name)
{
    fprintf(out, "@anka.src = private constant [%zu x i8] c\"", strlen(name) + 1);
    for (const char *p = name; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c >= 32 && c < 127 && c != '"' && c != '\\') {
            fputc(c, out);
        } else {
            fprintf(out, "\\%02X", c);
        }
    }
    fprintf(out, "\\00\"\n\n");                 /* C strings end with a zero byte */
}

void codegen_program(const Program *p, FILE *o, const char *source_name)
{
    out = o;
    nlambdas = 0;

    fprintf(out, "; generated by fplc from %s\n\n", source_name);

    /* The built-ins and the division-by-zero handler live in runtime.c (§5.4, §6). */
    fprintf(out, "declare i32 @print_int(i32)\n");
    fprintf(out, "declare i32 @print_bool(i1 zeroext)\n");
    fprintf(out, "declare void @anka_div_by_zero(ptr, i32, i32)\n\n");
    emit_source_name(source_name);

    for (int i = 0; i < p->count; i++) {
        Value self = { V_FN, 0, p->fns[i]->name };
        emit_function(self, &p->fns[i]->params, p->fns[i]->ret, p->fns[i]->body);
    }

    /* Now the lambdas met on the way, as hidden top-level functions. Writing one can
     * find more (a fun inside a fun), which are added to the end of the list, so this
     * loop simply runs until it reaches the end. */
    for (int i = 0; i < nlambdas; i++) {
        const Node *f = lambdas[i];
        Value self = { V_LAMBDA, i, NULL };
        fprintf(out, "; fun at %d:%d\n", f->line, f->col);
        emit_function(self, &f->as.fun.params, f->type->ret, f->as.fun.body);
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
    free(lambdas);
    lambdas = NULL;
    nlambdas = 0;
}
