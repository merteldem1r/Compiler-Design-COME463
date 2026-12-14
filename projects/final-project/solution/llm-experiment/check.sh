#!/usr/bin/env bash
# check.sh: compile and run every taskNN.fpl in one round folder, compare with expected/.
# Usage: ./check.sh round1      (or repair1, round2)
# Result per task: CORRECT, WRONG-OUTPUT, RUNTIME-ERROR, COMPILE-ERROR (+ first message), MISSING.
set -uo pipefail
cd "$(dirname "$0")"
ROOT=../../../..
FPLC=$ROOT/build/fplc
CLANG=clang
[ -x /opt/homebrew/opt/llvm/bin/clang ] && CLANG=/opt/homebrew/opt/llvm/bin/clang

round=${1:?usage: ./check.sh <round folder>}
work=$(mktemp -d)
compiled=0; correct=0; total=0

for exp in expected/task*.expected; do
    name=$(basename "$exp" .expected)
    src=$round/$name.fpl
    total=$((total + 1))
    if [ ! -f "$src" ]; then
        printf '%-7s MISSING\n' "$name"; continue
    fi
    # Compile. Keep fplc's messages: they are what the repair loop feeds back.
    if ! "$FPLC" "$src" --emit-ll -o "$work/$name.ll" 2> "$work/$name.err"; then
        printf '%-7s COMPILE-ERROR  %s\n' "$name" "$(head -1 "$work/$name.err")"
        n=$(wc -l < "$work/$name.err" | tr -d ' ')
        [ "$n" -gt 1 ] && printf '%-7s                (%s messages in total)\n' "" "$n"
        continue
    fi
    compiled=$((compiled + 1))
    "$CLANG" -Wno-override-module "$work/$name.ll" "$ROOT/runtime.c" -o "$work/$name" 2>/dev/null
    if ! "$work/$name" > "$work/$name.out" 2> "$work/$name.rerr"; then
        printf '%-7s RUNTIME-ERROR  %s\n' "$name" "$(head -1 "$work/$name.rerr")"
    elif diff -q "$work/$name.out" "$exp" > /dev/null; then
        printf '%-7s CORRECT\n' "$name"; correct=$((correct + 1))
    else
        printf '%-7s WRONG-OUTPUT   got: %s\n' "$name" "$(tr '\n' ' ' < "$work/$name.out")"
    fi
done

echo
echo "$round: compiles $compiled/$total, correct $correct/$total"
rm -rf "$work"
