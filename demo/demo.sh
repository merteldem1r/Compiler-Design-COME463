#!/usr/bin/env bash
# demo.sh: the live demo, one step at a time. Shows each command, runs it, waits for Enter.
# Usage: ./demo/demo.sh          (from the repo root)   or   ./demo.sh  (from demo/)
#        ./demo/demo.sh 4        start at step 4
# Generated .ll files and programs go to build/demo/, never into demo/.

cd "$(dirname "$0")"                        # run inside demo/, so messages say "program.fpl:"
ROOT=..
FPLC=$ROOT/build/fplc
OUT=$ROOT/build/demo
CLANG=clang; OPT=opt
[ -x /opt/homebrew/opt/llvm/bin/clang ] && CLANG=/opt/homebrew/opt/llvm/bin/clang && OPT=/opt/homebrew/opt/llvm/bin/opt
START=${1:-1}

bold=$(tput bold 2>/dev/null); dim=$(tput dim 2>/dev/null); reset=$(tput sgr0 2>/dev/null)
title() { echo; echo "${bold}==== $1 ====${reset}"; }
run()   { echo "${bold}\$ $*${reset}"; eval "$@"; }     # show the command, then run it
pause() { echo; read -r -p "${dim}[Enter: next step]${reset}" _; clear; }
step()  { [ "$1" -ge "$START" ]; }                      # skip steps before START

make -s -C $ROOT || exit 1
mkdir -p $OUT
clear

if step 1; then
title "1. A valid program -> LLVM IR -> native program -> output"
run cat program.fpl
run $FPLC program.fpl --emit-ll -o $OUT/program.ll
run $CLANG -Wno-override-module $OUT/program.ll $ROOT/runtime.c -o $OUT/program
run $OUT/program
pause
fi

if step 2; then
title "2. The AST (--emit-ast): precedence is in the tree, 2 * 3 is below +"
run cat tiny.fpl
run $FPLC tiny.fpl --emit-ast
pause
fi

if step 3; then
title "3. The LLVM IR (--emit-ll): if becomes br + phi, n is an SSA value"
run cat fact.fpl
run $FPLC fact.fpl --emit-ll -o $OUT/fact.ll
run "sed -n '/define i32 @anka.fact/,/^}/p' $OUT/fact.ll"
run "$OPT -passes=verify -disable-output $OUT/fact.ll && echo 'opt: the IR is valid'"
pause
fi

if step 4; then
title "4. Type errors: three independent mistakes -> three messages, no cascade"
run cat type_errors.fpl
run "$FPLC type_errors.fpl --check; echo \"exit status: \$?\""
pause
fi

if step 5; then
title "5. Syntax errors: panic-mode recovery, the parser keeps going"
run cat syntax_errors.fpl
run "$FPLC syntax_errors.fpl --check; echo \"exit status: \$?\""
pause
fi

if step 6; then
title "6. Live edit: change program.fpl now (e.g. delete a 'then', or write true instead of 10)"
echo "Edit demo/program.fpl in your editor and save it, then press Enter to compile it again."
read -r -p "${dim}[Enter: compile program.fpl]${reset}" _
if run $FPLC program.fpl --emit-ll -o $OUT/program.ll; then
    run $CLANG -Wno-override-module $OUT/program.ll $ROOT/runtime.c -o $OUT/program
    run $OUT/program
else
    echo "exit status: 1 (no .ll was written)"
fi
echo "(Undo the edit afterwards: git checkout demo/program.fpl)"
pause
fi

if step 7; then
title "7. Division by zero: caught at run time, with the position of the /"
run cat div_zero.fpl
run $FPLC div_zero.fpl --emit-ll -o $OUT/div_zero.ll
run $CLANG -Wno-override-module $OUT/div_zero.ll $ROOT/runtime.c -o $OUT/div_zero
run "$OUT/div_zero; echo \"exit status: \$?\""
pause
fi

if step 8; then
title "8. The whole test suite: one command"
run "(cd $ROOT && ./run_tests.sh)"
echo
echo "${bold}End of the demo.${reset}"
fi
