#!/usr/bin/env bash
# make_prompts.sh: write prompts/taskNN.txt = instructions + SPEC.md + one task.
# The task texts are read from the table in tasks.md (column 3).
# Usage: ./make_prompts.sh [spec file] [output folder]
#        defaults: ../../../../SPEC.md (the real spec) and prompts/
set -euo pipefail
cd "$(dirname "$0")"
SPEC=${1:-../../../../SPEC.md}
OUTDIR=${2:-prompts}
mkdir -p "$OUTDIR"

# Every table row that starts with "| 01 |" ... "| 10 |" is a task.
grep -E '^\| [0-9][0-9] \|' tasks.md | while IFS='|' read -r _ num text _; do
    num=$(echo "$num" | tr -d ' ')
    # The "(function value)" tag is for us, not for the model.
    text=$(echo "$text" | sed -e 's/\*\*(function value)\*\* //' -e 's/^ *//' -e 's/ *$//')
    {
        echo "You will write a program in Anka, a small functional programming language."
        echo "Its complete specification is below. Use only what the specification allows."
        echo "Reply with one complete Anka program in a single code block, and nothing else."
        echo
        echo "===== SPEC.md ====="
        cat "$SPEC"
        echo "===== END OF SPEC ====="
        echo
        echo "Task: $text"
    } > "$OUTDIR/task$num.txt"
done

echo "Wrote $(ls "$OUTDIR"/*.txt | wc -l | tr -d ' ') prompts in $OUTDIR/ from $SPEC."
echo
echo "Repair prompt (same chat, once, only if the program did not compile):"
echo "  The Anka compiler rejected your program with this message:"
echo "  <paste fplc's error lines here>"
echo "  Fix the program. Reply with the complete corrected program only."
