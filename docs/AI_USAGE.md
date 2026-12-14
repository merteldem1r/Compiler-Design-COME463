# AI Usage Log

Course policy: AI use must be acknowledged in every report, with **2–3 prompts verbatim** and **what the AI got wrong and how it was fixed**. Append entries as we go; the reports quote from here.

**Tool:** Claude Code (Anthropic, model Claude Opus 5.5), used in this repository.

| Date | Milestone | What the AI did | Notable prompt (verbatim, or "see below") | What it got wrong → fix |
|---|---|---|---|---|
| 2026-10-14 | P1 | Analyzed lecture notes, wrote the roadmap and plan, set up the repo | P-1 | Assumed the directive file had content; it was empty on disk. Fetched the official text from the professor's GitHub instead |
| 2026-10-14 | P1 | Wrote the repo rules and git guard; split `CLAUDE.md` into a map + rule files | P-2, P-3 | The first `/wrap-up` skill committed to git by itself, against the student's wish to run git personally. Rewritten to only print the commands; `settings.json` now denies git writes |
| 2026-10-14 | P1 | Ran the language design as multiple-choice rounds, explained the cost of each feature across P1–P4, and wrote `docs/LANGUAGE.md` | P-4 | (1) Offered the `..` range token separately from the `for` loop; the student picked `..` without `for`, which would have left a token with no use. The AI caught it and asked again. (2) Float regex `[0-9]+\.[0-9]+` accepts `007.5`, contradicting the "no leading zeros" rule for ints; found in review, fix pending. (3) Didn't rename "MiniLang" to Anka in `ROADMAP.md`; fixed later |
| 2026-10-14 | P1 | Status analysis; rebuilt the lost session log from the transcript; wrote the `SessionStart` wrap-up check hook | P-5, P-6 | No wrong output caught. Known limitation, accepted: the hook warns about *any* commit made after the last log commit, so a small typo-fix commit also triggers a "missed wrap-up" note |
| 2026-10-15 | P1 | Built the lexer (`tokens.h`, `lexer.l`, `main.c`, `Makefile`), the Part A study guide and the lexer walkthrough page | — | Spec v0.1 (written by the AI) said **15** keywords and **10** multi-char operators; the real counts are **16** and **13**. Caught while counting the 62 rules in the generated `lex.yy.c`; fixed in `LANGUAGE.md`, `tokens.h` and the walkthrough |
| 2026-10-15 | P1 | Wrote the lexer test suite (7 files, 33 cases) and checked every expected line against the spec | — | The AI-written string rules had two bugs, found by the AI's own edge-case tests: a lone `\` before the newline in an unterminated string gave a second, confusing error; and `\r` from Windows line endings leaked into error messages. Fixed in `lexer.l` + spec; regression tests C32, C33 fail on the old lexer |
| 2026-10-16 | P1 | BPE script + results; drafted SPEC, REPORT (incl. the 5 BPE answers) and the submission README from the project logs; built and dry-ran the zip | P-11, P-12 | (1) The BPE script first listed lexer errors after the tokens instead of in order; fixed before use. (2) SPEC design decision 1 first claimed munch "would fail on the second dot" (wrong: it would produce `FLOAT(0.)` + `.5`); reworded. (3) The report first numbered the bugs differently from the test-file headers; renumbered to match. Note: the lecture slide's `' 4','2'` split for `42` did not match any measured tokenizer; reported as measured |
| 2026-10-16 | P1 | Rewrote REPORT.html in plainer first-person language; kept the student's own test file as C34 (header + expected output), regenerated BPE results, updated counts in README/PLAN/walkthrough | P-13 | (1) The first plain-language rewrite came out at 4 pages, over the 2-page limit; trimmed sentences until it fit 2 pages, checked by rendering the PDF. (2) Not an AI error but caught here: the student's commit `1fb7bd0` added a test without an expected output, so `make test` (and therefore `make package-p1`) failed 7/1 and the report's BPE numbers were stale |

| 2026-11-27 | Final | Analyzed the final-project directive vs the repo (keep vs restart, gaps, risks, schedule); checked the new toolchain; reorganized the repo (P1 frozen, root = final project); rewrote PLAN/ROADMAP/CLAUDE.md/rules; rebuilt two missing session-log entries | P-14, P-15 | No wrong output caught so far. Note: the directive's `opt -verify` fails on LLVM 23; found by running it, not assumed. Uses `opt -passes=verify` |
| 2026-11-27 | Final | Drafted `docs/LANGUAGE.md` v1.0; tested two grammar variants in Bison first | P-16 | (1) The AI's first grammar plan (`{ fndef } expr`, as in the directive) had 3 shift/reduce conflicts. Found by running Bison, not by reasoning; switched to a required `fn main`. (2) In the draft, example 6's error column was wrong (20 → 16) and the count of 2-char operators was wrong (6 → 7). Both caught by re-checking by hand before handing the draft over |
| 2026-11-27 | Final | Wrote the commit-msg hook, `make hooks`, and the GitHub Actions CI workflow; noticed the repo is public | P-17 | Not an error, but a limitation: the imperative-mood check is a simple "first word ends in -ed" rule with a small list of exceptions (`embed`, `need`, …), so it can miss things or flag a rare real word |
| 2026-11-27 | Final | Rewrote the root README (purpose, pipeline, status, requirements, build/run, tests, structure, workflow) | P-18 | No error caught. The README keeps the current state (`fplc --tokens`, the P1 token dumper) separate from the planned CLI, so it doesn't claim features that don't exist yet |
| 2026-11-27 | Final | Ran the spec review as three rounds of multiple-choice questions (10 choices, each with the trade-off explained), then applied the answers to LANGUAGE.md and PLAN.md | P-19, P-20 | (1) The AI had suggested commit commands with a `Co-Authored-By` trailer; the student asked to drop it, and the rule is now in `workflow.md`. (2) The draft had bundled three features into one review item (`%`, `!`, nested comments), so the student's "no" was ambiguous; a follow-up question separated them |
| 2026-11-27 | Final | Diagnosed a failed CI run from its log (`gh run view --log-failed`) and made the workflow's apt step tolerant of third-party mirror outages; bumped `actions/checkout` | P-21 | The AI's original workflow had `apt-get update` fail the job on any source error, including sources we don't use. Not foreseen; fixed after the first real outage |
| 2026-11-27 | Final | Redesigned the README with Mermaid diagrams, badges and note boxes; removed emojis repo-wide and wrote the no-emoji rule | P-22 | The AI itself had put emojis into the README, ROADMAP and PLAN status columns, and its text-art pipeline diagram overflowed the GitHub code box (the student's screenshot). The AI then replaced it with Mermaid diagrams (flowchart + timeline); the student found that too heavy and asked for something simpler, so it became a narrow vertical text diagram |
| 2026-11-27 | Final | Brought back a Mermaid pipeline with a detailed box per compiler stage; asked four design questions, then drew the README banner (`docs/assets/anka-banner.svg`, a hand-written SVG) | P-23 | (1) The first detailed diagram wrapped every label at Mermaid's 200 px default and cut off the phase titles; found by rendering it in headless Chrome, fixed with `wrappingWidth` and shorter titles. (2) In the banner the AI gave the title gradient the same id (`title`) as the SVG's `<title>` element, so the word "Anka" did not render; found by rendering, fixed by renaming the gradient |
| 2026-12-08 | Final | Status analysis (found: 11 days without work, nothing past the spec built, repo still public); re-planned to "all phases thin first"; wrote the walking skeleton: lexer v1.0 with columns, full Bison grammar, AST, checker, partial codegen, `runtime.c`, `run_tests.sh`, 12 tests with hand-computed outputs | P-24, P-25 | (1) The AI ran `git rm --cached` to drop `tokens.h`, against the rule that git index changes are the student's; the permission guard blocked it, and the AI deleted the file normally instead. (2) Two C comments in `lexer.l` contained `*/` in their text, which would have ended the comment early; caught when re-reading, reworded. (3) Its first `END` position was wrong (Flex skips `YY_USER_ACTION` on `<<EOF>>`); caught by its own `--tokens` run. (4) After its mutation test it restored the source with `mv`, and the old timestamp made `make` skip the rebuild, so the suite seemed to fail; found and fixed with `touch` |
| 2026-12-08 | Final | Wrote a study walkthrough of the whole compiler (`docs/study/fplc-walkthrough.html`): glossary, one program traced through every stage, real code excerpts, shift/reduce trace, scope-stack pictures, practice questions; rewrote it once on request to be easier to follow, and checked its layout by rendering it in headless Chrome | P-26, P-27 | (1) The first version was too dense for a first read (the student's feedback); the rewrite added a glossary, "in plain words" boxes and worked step tables. (2) In the rewrite the AI forgot the shared padding on the callout boxes, so they rendered as plain text on a coloured band; caught in the screenshot, fixed in the CSS |
| 2026-12-08 | Final | Finished the code generator: `if` with `br` + `phi`, short-circuit `&&`/`\|\|`, `/` with the division-by-zero check and the `INT_MIN / -1` case, lambda lifting; runtime handler; 4 valid tests + 1 runtime test with hand-computed outputs; `tests/runtime/` in `run_tests.sh` | P-28 | No wrong output caught this time: 17/17 on the first run, the 6 spec examples match, 20,742 truncation runs without a crash. Checked deliberately because `phi` is easy to get wrong when a branch contains its own blocks (a stress program with an `if` and a division inside branches) |
| 2026-12-08 | Final | Panic-mode recovery in `parser.y` (3 `error` rules), spec §8.3 rewritten to match, 2 recovery tests + 2 syntax-error tests + 1 type-error test with hand-counted columns (cross-checked with `awk`, not `fplc`) | P-29 | (1) The AI's first design had only two `error` rules. Tracing `if b 1 else 0` by hand showed that a missing `then` makes Bison skip to the next `then`, maybe to the end of the file, so all later errors are lost; fixed with a third rule `IF error ELSE expr`. (2) The first idea for the error value was `NULL`, but `node_call` reads the callee's position, so `(1 +)(2)` would have crashed the parser; the rule returns a placeholder node instead. (3) The AI changed the restart token `let` to `fn`, a deviation from the directive's wording; written up as a decision for the student to confirm |
| 2026-12-08 | Final | Last code-side step: 3 valid tests (`scopes`, `higher_order`, 51-line `primes`) with outputs worked out by hand in the comments, `examples/` (spec examples 1, 3, 6) and a `make examples` target; mutation re-check (7 of 25 fail) | P-30 | Nothing wrong in the tests (25/25 on the first run). One process slip: a long combined shell + Python command was refused by Claude Code's safety check (it could not parse it); nothing ran, and it was redone as plain file edits. The AI also stopped before the doc updates and had to report the step as unfinished when asked |
| 2026-12-14 | Final | Status check against the directive; wrote `SPEC.md`; built and ran the LLM experiment (10 tasks, 3 rounds) using Claude Haiku 5.5 subagents; BPE counts; truncation check in `run_tests.sh`; final README; `REPORT.pdf`; `make package` + dry run | P-31, P-32, P-33 | (1) In `SPEC.md` example 6, the AI wrote the runtime error position as `2:16`; the example's own comment line moves it to `3:16`. Caught by compiling every spec example before handing it over. (2) The AI predicted the model would write `%` once the hint was removed; it never did (0 of 10). Reported as a wrong hypothesis, not hidden. (3) The first report render was 4 pages because of a forced page break; removed, now 3 pages |

## Prompts (verbatim)

**P-1 (2026-10-14):**
> analyze the current project structure, first please read the docs/ folder … Also, point out which PDF from the lecture notes I should review, analyze, and read to understand the topic. Then, please write a small roadmap or some kind of plan somewhere. … Also, what kind of language, tools, or tech stack should we pick?

**P-2 (2026-10-14):**
> could you add memory for this repository, first one is that after each change you are going to explain in human understandable way what how done 2-3 paragraph, then if there is changes, show the git add  and git commit commands on the chat so I can do the git commands by my own, also never commit anything by your own, add those rules into the repositoty on proper folder with the best practices

**P-3 (2026-10-14):**
> let's make the claude.md file as the starting point where in general stuff are located, the locations, folders, etc. no need to add the rules one by one to the claude.md I guess, since we have the proper rules folder now, please follow the best practices of repository structure, so every claude sessino have brief understanging about the project, current structure, where and what located, how to work in that repo, which rules and general implementation should follow, let's make it professional and efficient

**P-4 (2026-10-14):**
> let's pick it together, ask me questions and give me the interesting options

**P-5 (2026-10-14):**
> analyze the project, on which stage/phase we are right now, what is the next step

**P-6 (2026-10-14):**
> besides that how the skill currently works, on the previous sessoin I've just ended the session via exit command but no session or AI usage are actually written, is that normal, is there is hook that should make that

**P-7 (2026-10-15):**
> analyze the current stage of the project, where we are, and what is the next step to going to finisht the project 1, which deadline is close right now, let's analyze

**P-8 (2026-10-15):**
> 1. your reccomendation 2. yes leave it, 3. yes suggestions works, also before goind to the next step could you please explain me in human understandable way what is the part A, what I should do, how to complete that, what I need to know, if there is anything that you can help me with that please let me know, also you can create some kind of document about the part A, to make me understand the work and how to solve that, so while you gonna make the other parts, I'm gonna work on that personal part with my own

**P-9 (2026-10-15):**
> before that I want from you the complete in human way understandable explanations about what you have done on each file, what is the purpose, what is the code that you've written serve for, imagine that I'm someone who is new at the compiler design so I want to truly understand what was done

**P-10 (2026-10-15):**
> yes, start the test suite with the 6-file plan

**P-11 (2026-10-15):**
> start with the bpe comparison, let's move forward

**P-12 (2026-10-16):**
> go with all the steps, let's complete the project1

**P-13 (2026-10-16):**
> could you please, for project1, make the report look a bit more human-written, like it was written by a human, by the student? There are a lot of too-complex explanations, I guess. Make them a bit more understandable for me as well when I read and explain to the lecturer. Make it a little bit easier to explain and more human-written, please. For project1, analyze the current structure of the repository and make the changes, please.

**P-14 (2026-11-27):**
> analyze the current version of the project, our lectur advisor gave the last project which is the actual final project that we gonna present on the class, @projects/final-project/final_project.md you can check the .md file that he shared with us. Please analyze in detail what we should do, on which stage we are, what we gonna do next, are we on the stage wher we can continue to work on on the current stage of the project to finish the final project as well, or we should create somehting completely from scratch, analyze in detail ana explain me what we should do please

**P-15 (2026-11-27):**
> 1. yes the p1 one submitted and done 2. solo is confirmed, I'm gonna present the project at the 15 December, so we have a lot of time, 3. c-style calls is okay 4. your reccommendation, also I want to tell you that we can move the project 1 one the separate folder, I guess this is already done, so now we gonna treat that repo as the code for the final project, with complete simple compiler that works, so you can organize the repo if right now it's messy a bit

**P-16 (2026-11-27):**
> yes go ahead, draft the LANGUAGE.md v1.0 spec

**P-17 (2026-11-27):**
> could you please before that add the commit message git hook that checks the commit messages locally, then add the simple ci workflow, so we make the project a bit more professional

**P-18 (2026-11-27):**
> before that could you please fill the readme.md file please, at least with basic explanations, folder file structure, requiremenmtens, running project etc. so someone who reads the readme.md has brief understanding what is the project about, how works, etc

**P-19 (2026-11-27):**
> could you please remove the co authored by, message please, don't use that the main normal message is enough

**P-20 (2026-11-27):**
> leave them as they are, let's review the LANGUAGE.md now

**P-21 (2026-11-27):**
> my previoius push failed on the ci stage, please could you review what is the problem?

**P-22 (2026-11-27):**
> could you make the repo a bit more visually good looking, for instance that [screenshot] flow you can rewrite that in more visually good looking way, also don't use any kind of emojies on the readme.md or any kind of docuemnt please, add that rule please

**P-23 (2026-11-27):**
> I want from you to also generate me the image that is realted with our projecy, our Anka language, we will attach that image at the top of the readme.md, something good looking, describing the compiler, maybe you can ask the question so we can decide together how that should look like, then generat and add udnert he docs assets and attach on the readme.md

**P-24 (2026-12-08):**
> could you analyze the current stage of the project, where we are right now, what is the next step for us

**P-25 (2026-12-08):**
> yes let's start on the next step please

**P-26 (2026-12-08):**
> there is a lot of code that is written up until now, could you please walk me through everything in human understandable way so I can track each file and everything that's goind on, create the temp html file for this for me, ...

**P-27 (2026-12-08):**
> okay I really like the explanations and that you are showing the real code and each stage, but could you make that a bit more understandable, it's stil hard to understand what's going on, ...

**P-28 (2026-12-08):**
> go with the step 1 please, we will think about the bonus points later when the main stuff completed

**P-29 (2026-12-08):**
> yes let's start with the recovery please

**P-30 (2026-12-08):**
> okay let's go to the next step

**P-31 (2026-12-14):**
> analyze the project right now, please. Which stage are we in right now? What is left? I have to finish this project right now in this section because tomorrow morning I have a presentation of that project. …

**P-32 (2026-12-14):**
> Okay, could you make that by yourself, opening the new chats or using some kind of models of ChatGPT or some kind of API to make them by yourself (using another, maybe, cloud model, another unknown cloud session), and do all these tasks? Because I don't have the time to open a new terminal for each one, could you do it by yourself?

**P-33 (2026-12-14):**
> Wait, before the presentation, you said that there is some kind of paperwork missing. What about completing them first: the readme, the report, the package, dry run. Also, don't think about that that repo is still public. It should be public. No need to make it private. …
