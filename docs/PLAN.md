# Current Plan — Final Project: Anka, a functional language compiled to LLVM

> The working plan for the **current** milestone. When it ships, summarize it in `ROADMAP.md` and rewrite this file.

**Directive:** `projects/final-project/directives/final_project.md` (the professor's text, verbatim)
**Demo: Tue 2026-12-15** (class, 10 minutes). **Submission:** "end of week 14". Working deadline **Sun 2026-12-13** until the exact date/format is confirmed.
**Solo** (confirmed by the professor). Graded as **two projects**. **Path A:** C11 + Flex + Bison, emitting `.ll` text.
**Tools:** Flex 2.6.4 · Bison 3.8.2 and LLVM/clang 23.1.6 from Homebrew (keg-only, the Makefile finds them) · `make tools` prints the versions.

## What is graded

| Phase | Weight | Content |
|---|---|---|
| 1 Spec + parser + AST | 30 | SPEC.md (≤ 2 pages, 5+ examples), lexer, parser, real AST, `--emit-ast`, located syntax errors, panic-mode recovery, tests |
| 2 Type checker | 30 | Scopes + shadowing, all type rules, (mutual) recursion, lambda capture errors, expected/found diagnostics, `error` type so errors don't cascade, tests |
| 3 LLVM codegen | 40 | `--emit-ll` valid IR, `br`+`phi`, SSA lets, calls/recursion/function values, div-by-zero check, `runtime.c`, `run_tests.sh`, no crashes |

The report (3 pages) and the demo count inside the phase grades, mostly Phase 3. Bonus +10%: later, if there is time (`--diagnostics=json` is the cheapest).

## Deliverable layout (the repo root mirrors it)

```
README.md   SPEC.md   src/   runtime.c   tests/{valid,errors,recovery}/   examples/   run_tests.sh   REPORT.pdf
```
Interface fixed by the directive: `./fplc prog.fpl --emit-ast`, `./fplc prog.fpl --emit-ll -o prog.ll`, diagnostics `<file>:<line>:<col>: error: <message>` on stderr, exit 0/1, no `.ll` written on error.

## Schedule

| Dates | Work | Phase |
|---|---|---|
| Fri 11-27 | Done: analysis, toolchain, repo reorganized and P1 frozen, CI, spec v1.0 | — |
| **Tue 12-08** | **Re-planned** (no work 11-28 to 12-07). Done in one long session (into 12-09): walking skeleton, lexer, parser, AST, checker, **full codegen**, runtime, **panic-mode recovery**, 25 tests (all directive minimums), `examples/`. The code side is finished | all |
| Next session (12-10) | Truncation check inside `run_tests.sh`; `SPEC.md` v1; start the LLM experiment (10 tasks) | 1, report |
| Fri 12-11 | LLM experiment (repair loop, one change, re-measure), BPE comparison | report |
| Sat 12-12 – Sun 12-13 | `REPORT.pdf`, README, package, dry run, **submit** | report |
| Mon 12-14 | Slide, rehearse (mutation test) | demo |

The original schedule, kept for the record:

| Dates | Work | Phase |
|---|---|---|
| Sat 11-28 – Sun 11-29 | `docs/LANGUAGE.md` v1.0 (student review) → `SPEC.md` v1 · **walking skeleton**: `print_int(42)` through lexer → parser → AST → checker → `.ll` → clang → `42` | setup |
| Mon 11-30 – Wed 12-02 | Lexer update (new tokens, columns), `parser.y`, AST, `--emit-ast`, panic-mode recovery, syntax-error + recovery tests | 1 |
| Thu 12-03 – Sun 12-06 | Type checker + type-error and recovery tests | 2 |
| Mon 12-07 – Thu 12-10 | Code generator, `runtime.c`, `run_tests.sh`, valid tests, 30+ line program, `examples/` | 3 |
| Thu 12-10 – Sat 12-12 | LLM experiment, BPE comparison | report |
| Sat 12-12 – Sun 12-13 | `REPORT.pdf`, README, package + dry run from an empty folder, **submit** | report |
| Mon 12-14 | One slide, rehearse the demo (incl. the professor's mutation test) | demo |

## Checklist

### Setup
- [x] Toolchain: `brew install bison llvm`; checked a hand-written `.ll` with `opt -passes=verify`, linked with clang, it printed `120` (2026-11-27)
- [x] Repo reorganized: P1 frozen in `projects/project-1/code/` (still 8/8), root = final project (2026-11-27)
- [x] `.githooks/commit-msg` + `make hooks`; `.github/workflows/ci.yml` (commit messages, gcc + clang `-Werror`, P1 tests, `run_tests.sh` when it exists) (2026-11-27)
- [x] `make hooks` enabled; first CI runs green on Ubuntu 24.04 (gcc + clang `-Werror`, P1 8/8, Flex 2.6.4, Bison 3.8.2, LLVM 18.1.3) (2026-11-27)
- [x] Repo visibility: **stays public**, the student's decision (2026-12-14), see the decisions log
- [x] `docs/LANGUAGE.md` v1.0 **draft**: tokens, grammar (Bison-checked, 0 conflicts), precedence, type rules, semantics, CLI, messages, AST dump, 6 examples with hand-computed output, design decisions (2026-11-27)
- [x] Student review of `docs/LANGUAGE.md` → **v1.0 final** (§12 review outcome) (2026-11-27)
- [x] `SPEC.md` v1 (≤ 2 pages, 6 example programs, all compiled and run), made from LANGUAGE.md. Kept as the LLM experiment's baseline (2026-12-14)
- [x] Walking skeleton `print_int(42)` end to end: tokens, AST, `.ll` passes `opt -passes=verify`, clang links it with `runtime.c`, prints `42` (2026-12-08)

### Phase 1: parser + AST
- [x] (2026-12-08) Lexer: remove P1-only tokens (loops, assignment ops, float, string, `**`, `..`, braces/`;`, `%`) and the nested-comment depth counter; add `then`, `fun`, `print_int`/`print_bool` as built-in names; track **columns** (`yylloc`); diagnostics in the new format on stderr
- [x] `tokens.h` replaced by Bison's generated header (2026-12-08)
- [x] (2026-12-08, 0 conflicts, `%expect 0`, custom error messages with `parse.lac full`) `src/parser.y` (Bison 3): grammar + precedence; `let…in` / `if…else` / `fun` extend as far right as possible
- [x] `src/ast.{c,h}`: AST node types, constructors, `free`, `--emit-ast` printer (2026-12-08; matches §9 exactly; 0 leaks)
- [x] Panic-mode recovery with `error` rules (2026-12-08): `expr: error` (restarts at `in` `then` `else` `)` `,`), `IF error ELSE expr`, `program: program error` (restarts at `fn` / EOF). `fn` replaces `let`, see the decisions log. 16,456 truncation runs + 300 random-token files: 0 crashes, 0 leaks
- [x] Tests: ≥ 5 syntax errors in `tests/errors/` (5 syntax + 1 lexical, 2026-12-08), recovery cases in `tests/recovery/`

### Phase 2: type checker
- [x] Symbol table with nested scopes + shadowing (scope stack, 2026-12-08)
- [x] Two passes: collect every top-level signature first, then check bodies (mutual recursion)
- [x] (written 2026-12-08, needs more tests) All type rules; call arity and argument types; `if` condition is `bool` and both branches have the same type
- [x] (`fun_floor`, 2026-12-08) Lambda capture detection: a `fun` body may use only its parameter, top-level functions and built-ins
- [x] (2026-12-08) Diagnostics: location + expected type + found type; internal `error` type that matches anything silently (no cascades)
- [x] Tests: ≥ 5 type errors (5), ≥ 3 recovery files in total (3: type errors, syntax errors, lexical + syntax mixed) (2026-12-08)

### Phase 3: LLVM code generation
- [x] `--emit-ll -o`: `add/sub/mul/sdiv/icmp`, `if` → `br` + `phi`, `let` → SSA values, calls, recursion (all done 2026-12-08; `fact` matches the directive's §3 IR)
- [x] `&&` / `||` short-circuit (branches + `phi`, not `and`/`or`) (2026-12-08, test `valid/short_circuit`)
- [x] Function values as `ptr`; lambdas lifted to hidden top-level functions `@anka.fun.N` (2026-12-08, test `valid/lambdas`)
- [x] Division by zero: check before `sdiv`, call a runtime function that prints to stderr and exits nonzero. Also `INT_MIN / -1` (UB in LLVM, but our ints wrap) (2026-12-08, tests `valid/division`, `runtime/div_by_zero`)
- [x] `runtime.c`: `print_int`, `print_bool`, `anka_div_by_zero` (2026-12-08)
- [x] `-Woverride-module`: decided 2026-12-08, see the decisions log
- [x] (2026-12-08, 22/22 PASS) `run_tests.sh`: builds, runs valid/errors/recovery, `opt -passes=verify` on every `.ll`, prints PASS/FAIL
- [x] (2026-12-14: 300 cuts, ~2 s) Truncation test inside `run_tests.sh` (by hand 2026-12-08: 16,456 runs on all tests, 0 crashes). Cutting every valid test at **every** byte takes ~40 s, too slow for each run: cut each valid file at ~30 evenly spaced points instead (~1-2 s), one PASS/FAIL line, fail if fplc exits with anything but 0 or 1
- [x] ≥ 10 valid tests (10, 2026-12-08: + `scopes`, `higher_order`, `primes`), 1 runtime div-by-zero test, one 30+ line program (`valid/primes`, 51 lines)
- [x] Expected outputs hand-computed (or from a reference interpreter), **never generated by `fplc` itself**
- [x] (2026-12-14, dry-run copy: 7 of 26 fail) Check that the suite catches a mutation (`add` → `sub` in codegen) before the demo (2026-12-08, 25 tests: 7 fail, some compiled programs segfault from runaway recursion; repeat at the end)
- [x] `examples/`: `.ll` for 2–3 demo programs (2026-12-08: `answer`, `lambdas`, `div_by_zero` = spec examples 1, 3, 6; `make examples` regenerates + verifies; **rerun it after any codegen change** and before submitting)

### Report, LLM experiment, demo
- [x] (2026-12-14, Claude Haiku 5.5 as subagents; 20/20 correct, see `projects/final-project/solution/llm-experiment/tasks.md`) LLM experiment: 10 small tasks (2 use function values); a **fresh** LLM chat that sees only `SPEC.md`, one task at a time; record compiles / correct / error category; feed our error message back once; change one thing in spec/grammar/messages; re-measure
- [x] (2026-12-14: Anka 341, Python 272, OCaml 340) BPE (tiktoken) counts of our examples vs equivalent Python and OCaml
- [x] (2026-12-14, source `projects/final-project/solution/report/REPORT.html`, printed with headless Chrome) `REPORT.pdf` (3 pages): design (3 decisions + rejected alternatives, humans + LLMs), architecture + recovery + **3 real bugs** + test counts, LLM results + the change + conclusion; AI disclosure (2–3 prompts verbatim, one AI mistake)
- [x] `README.md` first version: purpose, language taste, pipeline, status, requirements, build/run, tests, structure, workflow (2026-11-27)
- [x] (2026-12-14) `README.md` final: update status, the real CLI, test counts and LLVM version at submission
- [x] `make package` + dry run from an empty folder: 26/26, LLM check 10/10 (2026-12-14; real gcc not checked locally, CI covers it)
- [ ] Submit `dist/final-project.zip` · `git tag final-submission` (student)
- [x] (2026-12-14: `demo/demo.sh` 8 steps, `demo/README.md` cheat sheet, `demo/Anka-presentation.pdf` 5 + 5 backup slides built from real output by `demo/slides/build.sh`) Demo: one slide, valid program → output, errors → diagnostics, AST/IR dump, hardest bug, LLM results
- [ ] Rehearse the demo once, including the mutation test (student)

## Bugs log (raw material for REPORT §2, needs 3)

| Date | What failed | Why | Fix |
|---|---|---|---|
| 2026-12-08 | `--tokens` printed `END` at `2:33` for a 1-line file (line 2 has no column 33) | Flex does **not** run `YY_USER_ACTION` for `<<EOF>>` rules, so the END token kept the position of the newline before it. Every "unexpected end of file" error would have pointed at a wrong column | `set_eof_location()` in both `<<EOF>>` rules. Test `errors/syntax_eof` (expects `3:1`) |
| 2026-12-08 | (found by tracing Bison's recovery by hand, before any test) `if b 1 else 0` (missing `then`) would make the parser skip input looking for a `then`, possibly to the end of the file, so every later error is lost | After `IF error`, only `then` may follow; Bison discards every other token, and at end of file it gives up (YYABORT) | Extra rule `IF error ELSE expr`, so `else` is a restart point too. Test `recovery/mixed_errors` line 6 |
| 2026-12-08 | (design, caught before it shipped) an `error` rule returning `NULL` would crash on `(1 +)(2)` | `node_call` reads the callee's line and column; the callee would be the `NULL` from the broken `(...)` | `expr: error` returns a placeholder `node_int(0)`; never checked, since checking is skipped after syntax errors |
| 2026-12-08 | (AI's own test procedure) after the mutation test, the suite still failed 10/2 with the source restored | `mv` gave the restored `codegen.c` its old timestamp, older than the mutated `codegen.o`, so `make` did not rebuild | `touch` + rebuild. Lesson for the demo's mutation test: rebuild with `make clean` first |
| 2026-11-27 | **Spec bug:** the directive-style program shape `{ fndef } expr` gave Bison **3 shift/reduce conflicts** (on `(` and `-`) | With C-style calls, after `fn f() -> int = g` the next token `(5)` or `-5` can continue the body (`g(5)`, `g - 5`) *or* start the main expression. Bison's default (shift) would silently glue them | Program = only `fn` definitions + required `fn main() -> int`. Same grammar → 0 conflicts (checked with Bison 3.8.2, `-Wcounterexamples`). LANGUAGE.md §11 decision 3 |

## Open questions
- [ ] Exact submission date and format (still unknown on 2026-12-14; `dist/final-project.zip` is ready) (Classroom zip?) for "end of week 14"
- [ ] Reference interpreter: an `fplc --interp` mode in C over the same AST, or only hand-computed outputs? (Decide before Phase 3 tests)
- [x] Which LLM runs the experiment: Claude Haiku 5.5, one fresh subagent per task (2026-12-14)
- [ ] Bonus: decide after Phase 3 works

## Decisions log

| Date | Decision | Why |
|---|---|---|
| 2026-10-14 | Path A: C + Flex (+ Bison) | Lectures and examples are Flex/Bison-first; C is a prerequisite |
| 2026-10-14 | The repo is the agent memory (`PLAN.md`, `SESSION_LOG.md`, `AI_USAGE.md`); the agent never runs git write commands | Solo, multi-session work; the student keeps control of history |
| 2026-10-14 | Close every session with `/wrap-up` → student runs the git block → `/exit`; a hook flags missed wrap-ups | A session log was lost once |
| 2026-11-27 | **Evolve the existing repo, don't restart.** Anka keeps its name, but its grammar is redesigned as functional (v1.0) | The directive asks for one codebase; the lexer structure, Makefile, test method and docs workflow carry over. The P1 statement grammar (loops, mutation, floats, strings) is forbidden by the new rules |
| 2026-11-27 | **C-style calls `f(x, y)`**, not ML-style `f x` | Familiar to humans and LLMs (Python/JS/Rust); avoids the `fact n - 1` = `(fact n) - 1` trap; reuses `(`, `)`, `,` from P1 |
| 2026-11-27 | Top-level functions start with `fn`, local bindings are `let … in`; a program is `{ fn-def } expr` | The parser knows from the first token whether it sees a definition or the main expression |
| 2026-11-27 | Source extension `.fpl`, binary `fplc` | Matches the professor's fixed CLI and test harness |
| 2026-11-27 | P1 frozen as a buildable snapshot in `projects/project-1/code/`; the root `src/lexer.l` is the copy that evolves | P1 stays reproducible; `git diff` shows how the lexer changed for the final project |
| 2026-11-27 | Commit-message hook in a tracked `.githooks/` (enabled by `make hooks`), and the same script in CI, which checks only newly pushed commits | `.git/hooks/` is not versioned. One script means the local and CI rules can't drift. Old commits (`last updates`, `testing with own .anka code`) are history and are not rewritten |
| 2026-11-27 | CI on GitHub Actions, Ubuntu 24.04, gcc + clang with `-Werror` | Linux + gcc is the grading environment; apt's LLVM 18 also checks that our IR isn't tied to LLVM 23 |
| 2026-11-27 | **Spec v1.0 review:** `main`'s result ignored (exit 0); `print_int`/`print_bool` return 0; `fun` takes any number of parameters; optional `let x: int`; one non-associative comparison level; integer literals > 2147483647 are lexical errors; runtime error `file:line:col: runtime error: division by zero`, exit 1; extra modes `--check` + `--tokens`; indented-tree AST dump | Student's answers to the §12 checklist (LANGUAGE.md §12) |
| 2026-11-27 | **Remove `%` and nested comments; keep `!`** | Student's choice: a smaller lexer, grammar and codegen. Remainder becomes a helper `rem(a, b) = a - a / b * b`. Whether the LLM keeps writing `%` is something to watch in the experiment |
| 2026-12-08 | **Build all three phases thin first**, then fill them in (instead of finishing Phase 1 first) | 11 days were lost; partial credit is per phase and Phase 3 weighs most, so an end-to-end compiler early is the safer bet. The full grammar was written at once because it was already designed and conflict-checked |
| 2026-12-08 | Generated names all contain a dot (`%t.1`, `L.entry`, `@anka.f`); parameters keep their own name (`%x`) | Anka identifiers cannot contain `.`, so compiler names never clash with user names. The `anka.` prefix also keeps a user `fn printf` from clashing with C. C's `@main` calls `@anka.main` and returns 0 (§5.5) |
| 2026-12-08 | No target triple in the `.ll`; link with `clang -Wno-override-module` | Without a triple the IR is the same on macOS and Linux. Tested: clang warns even when the triple is missing, and the flag silences only that warning |
| 2026-12-08 | Every `i1` parameter is `zeroext`, in definitions, declarations and calls | C passes `bool` widened with zeros; `print_bool` is C. Using it everywhere keeps direct and indirect calls (through `ptr`) consistent |
| 2026-12-08 | A bad integer literal is reported, then passed on as `INT_LIT 0` (LANGUAGE.md §2.6 updated first) | Skipping it would add a second, misleading syntax error |
| 2026-12-08 | Syntax messages drop operators from the "expected" list (fall back to the full list if nothing else is left); an expected integer means "expected an expression" | Gives the §8.2 wording `unexpected 'else', expected 'then'` instead of a list of 12 operators |
| 2026-12-08 | Panic-mode recovery restarts at `fn` instead of `let` (LANGUAGE.md §8.3, §11.8) | The directive's list fits its example grammar, where definitions start with `let`; ours start with `fn`. An Anka `let` never follows an expression, so it can't be a restart point; trying it made `let x = 1` without `in` produce a second, fake error. **Ask the professor if unsure** |
| 2026-12-08 | `examples/*.ll` are committed, made by `make examples` from inside `examples/` | The directive wants readable `.ll` in the package; running inside the folder makes the file name in the IR and in the runtime message short (`answer.fpl`) |
| 2026-12-08 | Extra recovery rule `IF error ELSE expr` | Without it, an `if` missing its `then` makes the parser skip to the next `then`, possibly to the end of the file, losing every later error |
| 2026-12-08 | `x / -1` is computed as `0 - x`: divide by `select(b == -1, 1, b)`, then pick `-x` with a second `select` | `sdiv INT_MIN, -1` is undefined behaviour in LLVM; `sub` wraps. No extra blocks, and `sdiv` never sees -1 |
| 2026-12-08 | Lambda lifting: each `fun` becomes `@anka.fun.N`, written after the top-level functions | Lambdas can't capture (§5.3), so a lifted function needs nothing from its surroundings; `fun` is a keyword, so no user function can be called `fun` |
| 2026-12-08 | New test folder `tests/runtime/` (program compiles, must exit 1 with an exact stderr) | The directive requires a division-by-zero test but its 3 folders don't fit it: `valid/` checks stdout + exit 0, `errors/` checks compile-time messages |
| 2026-12-14 | **The GitHub repo stays public** | The student's decision; it overrides the earlier "make it private" item |
| 2026-12-14 | LLM experiment run with Claude Haiku 5.5 as Claude Code subagents (one empty-context agent per task, reads only its prompt file) | No time to open 10 chats by hand; an empty context is the "fresh chat" the directive asks for. Disclosed in the report |
| 2026-12-14 | "Change one thing" = remove spec hints (`rem` helper, then the `%` warning) and re-measure; the `%` error message was **not** changed | Round 1 had 0 failures. The ablations showed the hints were not needed (20/20), so there was no evidence for a compiler change the night before the demo |
| 2026-11-27 | Verify IR with `opt -passes=verify -disable-output` | LLVM 23 rejects the directive's `opt -verify` (old pass-manager syntax). Same check, new spelling |
