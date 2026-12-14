# Anka v1.0: Language Specification (summary)

Anka is a small, strict, statically typed **functional** language. Every construct is an expression, functions are values, nothing is mutated. `fplc` compiles `.fpl` files to LLVM IR. Full reference: `docs/LANGUAGE.md`.

```anka
fn fact(n: int) -> int = if n <= 1 then 1 else n * fact(n - 1)
fn main() -> int = print_int(fact(5))          // prints 120
```

## 1. Tokens

- **Keywords (11):** `fn fun let in if then else int bool true false`. `print_int`, `print_bool` are predefined names, not keywords.
- **Identifiers:** `[a-zA-Z_][a-zA-Z0-9_]*` · **Integers:** `0|[1-9][0-9]*`, at most `2147483647`. No negative literals (`-5` is unary minus), no leading zeros.
- **Operators:** `+ - * /` `== != < <= > >=` `&& || !` `->` `=` · **Punctuation:** `( ) , :`
- **Comments:** `// to end of line` and `/* block */` (does not nest). Whitespace and layout have no meaning.
- **Not in Anka:** `%`, `;`, `{ }`, loops, assignment, strings, floats. Longest match wins (`==` is one token); keywords beat identifiers.

## 2. Grammar (EBNF, LALR(1), 0 conflicts)

```ebnf
program  = fndef { fndef } ;                          (* must contain fn main() -> int *)
fndef    = "fn" IDENT "(" [ params ] ")" "->" type "=" expr ;
params   = IDENT ":" type { "," IDENT ":" type } ;
type     = atype [ "->" type ] | "(" ")" "->" type
         | "(" type "," type { "," type } ")" "->" type ;
atype    = "int" | "bool" | "(" type ")" ;
expr     = "let" IDENT [ ":" type ] "=" expr "in" expr
         | "if" expr "then" expr "else" expr
         | "fun" "(" [ params ] ")" "->" expr
         | or_expr ;
or_expr  = and_expr { "||" and_expr } ;
and_expr = cmp_expr { "&&" cmp_expr } ;
cmp_expr = add_expr [ ( "==" | "!=" | "<" | "<=" | ">" | ">=" ) add_expr ] ;
add_expr = mul_expr { ( "+" | "-" ) mul_expr } ;
mul_expr = unary { ( "*" | "/" ) unary } ;
unary    = ( "-" | "!" ) unary | call ;
call     = atom { "(" [ expr { "," expr } ] ")" } ;
atom     = INT | "true" | "false" | IDENT | "(" expr ")" ;
```

## 3. Precedence (lowest to highest)

| Level | Operators | Assoc. | Example |
|---|---|---|---|
| 1 | `let … in`, `if … else`, `fun … ->` | extend right | `if c then 1 else 2 + 3`: else-branch is `2 + 3` |
| 2 · 3 | `\|\|` · `&&` | left | `a \|\| b && c` = `a \|\| (b && c)` |
| 4 | `== != < <= > >=` | **none** | `a < b < c` is a syntax error |
| 5 · 6 | `+ -` · `* /` | left | `10 - 3 - 2` = 5 · `a / b * b` = `(a / b) * b` |
| 7 · 8 | unary `- !` · call `f(…)` | prefix · postfix | `-f(2)` = `-(f(2))`; `pick(b)(7)` |

Level-1 forms are not operands: write `1 + (if c then 2 else 3)`.

## 4. Types and type rules

`T ::= int | bool | S -> T | (S1, …, Sn) -> T | () -> T`. `->` is right-associative; equality is structural. Every `fn` parameter, `fn` return type and `fun` parameter is annotated (no inference); a `let` annotation is optional.

| Construct | Rule |
|---|---|
| `n` · `true`/`false` · `x` | `int` · `bool` · the type of `x` in scope (else: unbound) |
| `-e` · `!e` | `e : int` ⇒ `int` · `e : bool` ⇒ `bool` |
| `e1 + - * / e2` · `e1 < <= > >= e2` | both `int` ⇒ `int` · both `int` ⇒ `bool` |
| `e1 == != e2` | same type, `int` or `bool` ⇒ `bool` (functions cannot be compared) |
| `e1 && \|\| e2` | both `bool` ⇒ `bool` |
| `if e1 then e2 else e3` | `e1 : bool`, `e2 : T`, `e3 : T` ⇒ `T` |
| `let x [: A] = e1 in e2` | `e1 : S` (`S = A` if annotated); `e2 : T` with `x : S` ⇒ `T` |
| `fun (x1: S1, …) -> e` | `e : T` using **only** its parameters + globals ⇒ `(S1, …) -> T` |
| `f(a1, …, an)` | `f : (S1, …, Sn) -> T`, **exactly n** args, `ai : Si` ⇒ `T` |
| `fn f(x: S, …) -> T = e` | `e : T` with the parameters in scope |

**Scopes:** all top-level `fn`s and built-ins are global and visible everywhere (recursion and mutual recursion work). Each `let` scopes over its body; shadowing is allowed. **No capture:** a `fun` body may not use an enclosing parameter or `let` (error; pass it as a parameter). Built-ins: `print_int : int -> int`, `print_bool : bool -> int` (print + newline, return 0). A program needs `fn main() -> int`; its result is ignored, exit status 0.

## 5. Semantics

Strict, left-to-right, call-by-value. `&&`/`||` short-circuit; `if` evaluates only the chosen branch. `int` is 32-bit and wraps; `/` truncates toward zero. **Division by zero** prints `file:line:col: runtime error: division by zero` to stderr and exits 1. No partial application. Sequencing: `let _ = print_int(a) in print_int(b)`. Remainder helper: `fn rem(a: int, b: int) -> int = a - a / b * b`.

## 6. CLI and diagnostics

`./fplc prog.fpl --emit-ast` · `--check` · `--emit-ll -o prog.ll` · `--tokens`; then `clang prog.ll runtime.c -o prog`. Errors go to stderr as `<file>:<line>:<col>: error: <message>`, exit 1, no output written. Messages name expected and found: `unexpected 'else', expected 'then'`, `right operand of '+': expected int, found bool`, `'f' expects 2 arguments, found 1 (Anka has no partial application)`, `anonymous function cannot capture 'k' (bound at 1:15); pass it as a parameter instead`. Syntax recovery restarts at `in then else ) ,`, `fn` or EOF; type errors use an internal `error` type, so one mistake gives one message.

## 7. Examples (outputs computed by hand)

```anka
// 1. Higher-order + if as an expression. Output: 10
fn double(x: int) -> int = x * 2
fn apply(f: int -> int, x: int) -> int = f(x)
fn fact(n: int) -> int = if n <= 1 then 1 else n * fact(n - 1)
fn main() -> int =
  let y = apply(double, 5) in
  print_int(if y > fact(3) then y else fact(3))
```
```anka
// 2. Mutual recursion, sequencing. Output: true, true
fn is_even(n: int) -> bool = if n == 0 then true else is_odd(n - 1)
fn is_odd(n: int) -> bool = if n == 0 then false else is_even(n - 1)
fn main() -> int = let _ = print_bool(is_even(10)) in print_bool(is_odd(7))
```
```anka
// 3. Anonymous functions, returning a function. Output: 81, 70
fn twice(f: int -> int, x: int) -> int = f(f(x))
fn pick(b: bool) -> int -> int =
  if b then fun (x: int) -> x + 1 else fun (x: int) -> x * 10
fn main() -> int =
  let _ = print_int(twice(fun (n: int) -> n * n, 3)) in
  print_int(pick(false)(7))
```
```anka
// 4. Shadowing, precedence, let annotation. Output: 5, -17
fn main() -> int =
  let x = 2 in
  let y: int = x + 3 * 4 in          // 14
  let x = x * 10 in                  // new x = 20
  let _ = print_int(x - y - 1) in    // 5
  print_int(-x + y / 4)              // -20 + 3
```
```anka
// 5. gcd with a remainder helper, short-circuit guard. Output: 6, false
fn rem(a: int, b: int) -> int = a - a / b * b
fn gcd(a: int, b: int) -> int = if b == 0 then a else gcd(b, rem(a, b))
fn main() -> int =
  let _ = print_int(gcd(48, 18)) in
  print_bool(0 != 0 && 100 / 0 > 1)  // / never runs
```
```anka
// 6. Runtime error, exit 1. stderr: prog.fpl:3:16: runtime error: division by zero
fn main() -> int =
  print_int(10 / (5 - 5))
```
