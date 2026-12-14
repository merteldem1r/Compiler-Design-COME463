# BPE token counts (tiktoken 0.14.0, 2026-12-14)

Same program in three languages, same output, no comments (`programs/`). Made by `bpe_count.py`.
Python leaves function-typed parameters unannotated and uses its built-in `%`; OCaml uses `mod` and curried calls.

cl100k_base
| Program | Anka | Python | OCaml |
|---|---|---|---|
| answer | 101 | 93 | 107 |
| gcd | 67 | 39 | 48 |
| lambdas | 98 | 74 | 106 |
| sum_range | 75 | 66 | 79 |
| **total** | **341** | **272** | **340** |

o200k_base
| Program | Anka | Python | OCaml |
|---|---|---|---|
| answer | 101 | 93 | 107 |
| gcd | 67 | 39 | 49 |
| lambdas | 98 | 74 | 106 |
| sum_range | 75 | 66 | 79 |
| **total** | **341** | **272** | **341** |

**Reading:** Anka (341) costs the same as OCaml (340) and about 25% more than Python (272). The extra tokens are the mandatory types (`-> int`, `: int`), `fn main() -> int`, and the `rem` helper Anka needs instead of `%` (gcd: 67 vs 39). The annotations are the price of decision 2 (no inference); they are also what the LLM read as the contract for each function.
