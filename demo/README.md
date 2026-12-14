# Demo guide (Tue 2026-12-15, 10 minutes)

You don't need to type any long commands. The script `./demo/demo.sh` types and runs them for you. In the terminal you mostly **press Enter**, and once you **edit one line** in an editor.

## Before class (5 minutes, at your desk)

1. Open **two windows** side by side or as tabs:
   - the **presentation** (`demo/Anka-presentation.pdf`)
   - a **terminal** in the project folder
2. Also open **`demo/program.fpl`** in your editor (VS Code), for the live change.
3. In the terminal, make the text big (**Cmd +** a few times) so the class can read it.
4. Run this once to check everything works. It should end with `26 passed, 0 failed`:
   ```bash
   make clean && make && ./run_tests.sh
   ```
5. Type `clear` so the terminal is empty.

## Live demo 1 (page 13): "From Anka code to a running program"

**In the terminal, type:**
```bash
./demo/demo.sh
```
From now on you only press **Enter**. Each step clears the screen, shows the command, runs it, and waits.

| Step | What appears | What you say |
|---|---|---|
| **1** | The program `program.fpl`, then the compile commands, then **`120`, `140`, `true`** | "This is my Anka program. My compiler turns it into LLVM instructions, clang makes a real program, and it prints 120, 140, true." |
| **2** (Enter) | A tree: `Program → Fn main → Call → Binary + → …` | "This is the tree the parser built. The `*` is below the `+`, so 2 × 3 is computed first." |
| **3** (Enter) | The instructions of `fact`, and at the end **`opt: the IR is valid`** | "These are the LLVM instructions: `icmp` compares, `br` jumps, `phi` picks the answer. LLVM's own checker says they are valid." |

**After step 3, don't press Enter.** The script waits, so you can go back to the slides (pages 14–15). It will continue where it stopped.

## Live demo 2 (page 15): "What happens when the program is wrong"

Go back to the terminal and press **Enter**:

| Step | What appears | What you say |
|---|---|---|
| **4** | A file with 3 mistakes, then **3 error messages** | "Three mistakes, three messages, each with line and column. No chain of fake errors." |
| **5** (Enter) | A file with grammar mistakes, then **2 messages** | "After the first mistake the parser doesn't stop. It finds the second one too." |
| **6** (Enter) | "Edit demo/program.fpl… then press Enter" | **The live change, below** |

### Step 6: the live change (the only thing you type)

1. Go to your **editor** with `demo/program.fpl` open.
2. Go to **line 4**:
   ```
     if n <= 1 then 1 else n * fact(n - 1)
   ```
   **Delete the word `then`**, so it says `if n <= 1 1 else …`.
3. **Save** (Cmd+S).
4. Go back to the terminal and press **Enter**. You'll see:
   ```
   program.fpl:4:13: error: unexpected integer '1', expected 'then'
   ```
5. Say: *"Line 4, column 13: it found the number 1 where it expected `then`. It tells me exactly where and what is missing."*
6. In the editor, **undo** (Cmd+Z) and **save** again, so the file is correct.

If someone asks for another example: on **line 10**, change `x + 10` to `x + true`, save, and in the terminal type:
```bash
./build/fplc demo/program.fpl --check
```
→ `…:10:43: error: right operand of '+': expected int, found bool`. Undo and save again.

| Step | What appears | What you say |
|---|---|---|
| **7** (Enter) | A program that divides by zero → **`div_zero.fpl:4:16: runtime error: division by zero`**, `exit status: 1` | "This mistake can only be found while the program runs. Before every division the program checks for zero, and it stops with the exact position." |

**After step 7, don't press Enter.** Go back to the slides (pages 16–21).

## Live demo 3 (page 22): "Running every test with one command"

Terminal, press **Enter**:

| Step | What appears | What you say |
|---|---|---|
| **8** | A list of `PASS` lines, ending with **`26 passed, 0 failed`** | "One command builds the compiler and runs all 26 tests: correct programs, wrong programs, recovery, division by zero, and 300 cut programs." |

Then go back to the slides for the AI experiment (page 23 onwards).

## If the teacher wants to break your code (the "mutation test")

He may say: *"Change add to sub in your code generator."*

1. Open **`src/codegen.c`** and go to **line 283**:
   ```c
   case OP_ADD: instr = "add"; break;
   ```
   Change `"add"` to `"sub"` (or let him do it), then save.
2. In the terminal:
   ```bash
   make clean && ./run_tests.sh
   ```
3. You'll see **7 FAIL** lines and `19 passed, 7 failed`. Say: *"Now every `+` subtracts. The tests compare real outputs with my hand-computed answers, so they notice immediately."*
4. **Put it back:**
   ```bash
   git checkout src/codegen.c && make clean && make
   ```

`make clean` first matters: it forces a full rebuild, so the change is really compiled in.

## If something goes wrong

- **You pressed Enter too many times and skipped a step?** Press Ctrl+C, then start again from the step you want, e.g. `./demo/demo.sh 4`.
- **The terminal shows something unexpected?** Stay calm and show the matching page. Everything is also explained on the slides.

---

## Extra: timing per page

The slides (`demo/Anka-presentation.pdf`, 27 pages) lead the talk. The three dark **"Live demo"** pages (13, 15, 22) are where you go to the terminal.

| Time | Pages | What happens |
|---|---|---|
| 0:00 | 1–6 | What Anka is, what it looks like, the three choices |
| 1:45 | 7–12 | The compiler step by step: lexer, parser (tree), type checker, code generator, which file does what |
| 3:30 | 13 | Live demo 1 = `demo.sh` steps 1–3 |
| 4:15 | 14 | What an error message means |
| 4:30 | 15 | Live demo 2 = steps 4–7 |
| 5:45 | 16–19 | How the tests work, with real test files |
| 7:00 | 20–21 | Bugs found, the hardest bug |
| 7:30 | 22 | Live demo 3 = step 8 (and the mutation test if asked) |
| 8:00 | 23–27 | The AI experiment, token counts, summary |

**Running late?** Skip pages 6, 12, 17, 20 and 26; nothing else depends on them.

## Extra: more tested live edits for `program.fpl`

| Change in `program.fpl` | The compiler answers |
|---|---|
| delete `then` in line 4: `if n <= 1 1 else …` | `program.fpl:4:13: error: unexpected integer '1', expected 'then'` |
| `x + 10` → `x + true` (line 10) | `program.fpl:10:43: error: right operand of '+': expected int, found bool` |
| `fact(5)` → `fact(5, 1)` (line 9) | `program.fpl:9:11: error: 'fact' expects 1 argument, found 2 (Anka has no partial application)` |
| `print_int(b)` → `print_int(c)` (line 12) | `program.fpl:12:21: error: unbound variable 'c'` |
| `fact(5)` → `fact(6)` (line 9) | runs: `720` `740` `true` |
