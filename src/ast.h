/* ast.h: the abstract syntax tree of Anka (docs/LANGUAGE.md §3, §4, §9).
 *
 * Same shape as the lecture example (8-semantic-analysis-type-checking/ast.h): one
 * Node struct with a "kind" tag and a union that holds the fields of that kind.
 * The parser builds the tree, the checker fills in node->type, codegen reads both.
 */
#ifndef AST_H
#define AST_H

#include <stddef.h>

/* ---------- types (§4): int | bool | (T1, ..., Tn) -> T ---------- */

typedef enum { TY_INT, TY_BOOL, TY_FUNC, TY_ERROR } TypeKind;

typedef struct Type {
    TypeKind kind;
    int nparams;                /* TY_FUNC only: parameter count and types */
    struct Type **params;
    struct Type *ret;           /* TY_FUNC only: return type */
    struct Type *next_alloc;    /* every TY_FUNC is on one list, freed by types_free_all() */
} Type;

/* int, bool and the checker's internal error type exist once and are shared. */
Type *type_int(void);
Type *type_bool(void);
Type *type_error(void);
Type *type_func(int nparams, Type **params, Type *ret);   /* takes ownership of params */
int   type_equal(const Type *a, const Type *b);           /* same shape (structural) */
void  type_print(const Type *t, char *buf, size_t size);  /* "int", "(int, bool) -> int" */
void  types_free_all(void);

/* A growing array of types, used while parsing "(int, bool) -> int". */
typedef struct { Type **items; int count; } TypeList;
void typelist_add(TypeList *l, Type *t);

/* ---------- expressions ---------- */

typedef enum {
    N_INT, N_BOOL, N_VAR, N_UNARY, N_BINARY, N_IF, N_LET, N_FUN, N_CALL
} NodeKind;

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV,                 /* + - * /          */
    OP_EQ, OP_NEQ, OP_LT, OP_LE, OP_GT, OP_GE,      /* == != < <= > >=  */
    OP_AND, OP_OR,                                  /* && ||            */
    OP_NEG, OP_NOT                                  /* unary - and !    */
} Op;

const char *op_text(Op op);                         /* OP_ADD -> "+" */

/* A parameter "x: int" of an fn or a fun. */
typedef struct {
    char *name;
    Type *type;
    int line, col;
} Param;

typedef struct { Param *items; int count; } ParamList;
void paramlist_add(ParamList *l, Param p);

struct Node;
typedef struct { struct Node **items; int count; } NodeList;
void nodelist_add(NodeList *l, struct Node *n);

typedef struct Node {
    NodeKind kind;
    int line, col;              /* where to point in an error message (see ast.c) */
    Type *type;                 /* filled in by the checker; NULL until then */
    union {
        int int_value;                                          /* N_INT */
        int bool_value;                                         /* N_BOOL: 1 or 0 */
        char *name;                                             /* N_VAR */
        struct { Op op; struct Node *operand; } unary;          /* N_UNARY */
        struct { Op op; struct Node *left, *right; } binary;    /* N_BINARY */
        struct { struct Node *cond, *then_e, *else_e; } if_e;   /* N_IF */
        struct { char *name; Type *annot;                       /* N_LET (annot may be NULL) */
                 struct Node *value, *body; } let;
        struct { ParamList params; struct Node *body; } fun;    /* N_FUN */
        struct { struct Node *callee; NodeList args; } call;    /* N_CALL */
    } as;
} Node;

Node *node_int(int value, int line, int col);
Node *node_bool(int value, int line, int col);
Node *node_var(char *name, int line, int col);
Node *node_unary(Op op, Node *operand, int line, int col);
Node *node_binary(Op op, Node *left, Node *right, int line, int col);
Node *node_if(Node *cond, Node *then_e, Node *else_e, int line, int col);
Node *node_let(char *name, Type *annot, Node *value, Node *body, int line, int col);
Node *node_fun(ParamList params, Node *body, int line, int col);
Node *node_call(Node *callee, NodeList args);
void  node_free(Node *n);

/* ---------- top level ---------- */

/* fn name(params) -> ret = body */
typedef struct {
    char *name;
    int line, col;              /* position of the name */
    ParamList params;
    Type *ret;
    Node *body;
    Type *type;                 /* (param types) -> ret, built by the checker */
} FnDef;

typedef struct { FnDef **fns; int count; } Program;

FnDef *fndef_new(char *name, int line, int col, ParamList params, Type *ret, Node *body);
void   program_add(Program *p, FnDef *f);
void   program_free(Program *p);
void   paramlist_free(ParamList *l);

void ast_print(const Program *p);       /* the --emit-ast tree (§9) on stdout */

/* malloc/realloc that stop the compiler with a message instead of returning NULL. */
void *xmalloc(size_t size);
void *xrealloc(void *p, size_t size);

#endif
