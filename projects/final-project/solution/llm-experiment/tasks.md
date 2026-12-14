# LLM experiment: 10 tasks

The model sees only `SPEC.md` (root) and one task at a time, in a **new chat for every task**.
Expected outputs were worked out by hand (column "Why"), not produced by `fplc`.

| # | Task text (given to the model verbatim) | Expected stdout | Why (hand computation) |
|---|---|---|---|
| 01 | Write a function `gcd(a, b)` (Euclid's algorithm). The program prints `gcd(1071, 462)`. | `21` | 1071 = 2·462 + 147; 462 = 3·147 + 21; 147 = 7·21 + 0 |
| 02 | Write a recursive function `fib(n)` with `fib(0) = 0`, `fib(1) = 1`. The program prints `fib(10)`. | `55` | 0 1 1 2 3 5 8 13 21 34 55 |
| 03 | Write a function `is_prime(n)` that returns a bool. The program prints `is_prime(97)` and then `is_prime(91)`, each on its own line. | `true` `false` | 97 has no divisor in 2..9; 91 = 7 · 13 |
| 04 | Write a function `digit_sum(n)` that returns the sum of the decimal digits of a non-negative integer. The program prints `digit_sum(12345)`. | `15` | 1+2+3+4+5 |
| 05 | Write a function `power(b, e)` that computes b to the power e for e >= 0. The program prints `power(2, 10)`. | `1024` | 2^10 |
| 06 | Write a function `max3(a, b, c)` that returns the largest of three integers. The program prints `max3(3, 9, 4)` and then `max3(-5, -2, -8)`, each on its own line. | `9` `-2` | by inspection |
| 07 | Write a function `collatz_steps(n)` that counts how many steps the Collatz rule (n even: n/2, n odd: 3n+1) needs to reach 1. The program prints `collatz_steps(6)`. | `8` | 6 3 10 5 16 8 4 2 1: 8 steps |
| 08 | Write a function `count_divisors(n)` that counts the positive divisors of n. The program prints `count_divisors(36)`. | `9` | 1 2 3 4 6 9 12 18 36 |
| 09 | **(function value)** Write a function `apply_n(f, n, x)` that applies the function `f` to `x` exactly `n` times. The program prints `apply_n` called with an anonymous function that doubles its argument, `n = 5`, `x = 1`. | `32` | 1·2^5 |
| 10 | **(function value)** Write a function `sum_range(f, a, b)` that returns f(a) + f(a+1) + ... + f(b) (0 if a > b). The program prints the sum of the squares from 1 to 5, using a named `square` function passed to `sum_range`. | `55` | 1+4+9+16+25 |

## Procedure

1. `./make_prompts.sh` writes `prompts/taskNN.txt` (SPEC.md + the task). Copy one with `pbcopy < prompts/task01.txt`.
2. Paste it into a **new** chat. Save the program the model returns as `round1/task01.fpl` (code only).
3. After all 10: `./check.sh round1` prints COMPILES / CORRECT / error category per task.
4. **Repair loop:** for every task that failed to compile, paste the compiler message into the *same* chat once, with the repair prompt from `make_prompts.sh`'s output; save the answer as `repair1/taskNN.fpl`; run `./check.sh repair1`.
5. Change one thing (spec, grammar or a message), regenerate the prompts, repeat into `round2/`, and run `./check.sh round2`.

## Results

**Model:** Claude Haiku 5.5, run 2026-12-14 as 10 separate Claude Code subagents (one per task, empty context, told to read only its `prompts/taskNN.txt` and use no other tool). Each used exactly 1 tool call (the Read of its prompt). Answers saved verbatim in `round1/`.

### Round 1 (SPEC.md v1)

| Task | Compiles | Correct | Notes |
|---|---|---|---|
| 01 gcd | yes | yes | copied the spec's `rem` helper |
| 02 fib | yes | yes | |
| 03 is_prime | yes | yes | `rem` helper; `!` on a bool call; `d * d > n` bound |
| 04 digit_sum | yes | yes | `rem` helper |
| 05 power | yes | yes | |
| 06 max3 | yes | yes | `if … else if …` chain, `let _ =` sequencing |
| 07 collatz | yes | yes | `rem` helper |
| 08 count_divisors | yes | yes | `rem` helper; accumulator parameter instead of a loop |
| 09 apply_n (fun value) | yes | yes | anonymous `fun (v: int) -> v * 2` |
| 10 sum_range (fun value) | yes | yes | named function passed as a value |

**Total: compiles 10/10, correct 10/10.** The repair loop had nothing to repair.

Observations: all 5 tasks that need a remainder used the `rem` helper written in SPEC.md §5, word for word; none wrote `%` (which Anka does not have). Both sequencing tasks used `let _ = … in`, exactly as in §5 and the examples. The model never used `;`, `{ }`, `return` or a loop.

### Rounds 2 and 3: change one thing, re-measure

Round 1 had no failures, so the repair loop had nothing to work on. Hypothesis: the model succeeded only because SPEC.md hands it the `rem` helper; without it, it would write `%` (as in Python, C, Java) and fail. We changed the spec, one thing per round, and re-ran the 5 tasks that need a remainder (01, 03, 04, 07, 08), each in a new agent:

| Round | Spec change (variant file) | Compiles | Correct | Wrote `%` | How the remainder was written |
|---|---|---|---|---|---|
| 1 | none (`SPEC.md`) | 5/5 | 5/5 | 0 | copied `rem(a, b)` helper (5/5) |
| 2 | removed the `rem` hint and the gcd example (`SPEC-no-rem-hint.md`) | 5/5 | 5/5 | 0 | inline `a - (a / b) * b` or a `divides` helper |
| 3 | also removed "`%` is not in Anka" (`SPEC-no-rem-no-warning.md`: `%` appears nowhere) | 5/5 | 5/5 | 0 | inline `n / d * d == n`; one answer commented "Anka has no % operator" |

**All runs: 20 programs, 20 compile, 20 correct. Repair loop: 0 failures to repair**, so we could not measure how many failures our messages fix. Our hypothesis was wrong: the hint was not needed.

**Conclusion (what made Anka LLM-friendly here):** the model kept strictly to the closed token list and the examples. It never used a construct the spec does not list, even one as common as `%`. What helped most: (1) a short, complete token list and grammar (the model treats "not listed" as "not allowed"); (2) C-style calls `f(x, y)` and full type annotations, so every function's contract is visible; (3) one worked example per idea (sequencing with `let _`, function values, `fun`). Limits: one model (Claude Haiku 5.5), small tasks, 20 runs. A harder task set or a weaker model would be needed to exercise the repair loop.

**Not changed:** `%` still produces two messages (`unexpected character '%'` and a follow-on syntax error, seen in our own test). A message like "Anka has no '%'; write a - a / b * b" would help a human, but the experiment gave no evidence the LLM needs it, so we left the compiler unchanged before the demo.
