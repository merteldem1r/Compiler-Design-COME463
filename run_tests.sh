#!/usr/bin/env bash
# run_tests.sh: build fplc, run every test, print PASS/FAIL per test and a summary.
# Exit status 0 only if every test passed (CI runs this file).
#
#   tests/valid/X.fpl     compile with --emit-ll, check the IR with opt, link with
#                         runtime.c, run; stdout must equal X.expected, exit status 0
#   tests/errors/X.fpl    fplc --check must fail (exit 1); stderr must equal X.expected
#   tests/recovery/X.fpl  the same, with several diagnostics in one run
#   tests/runtime/X.fpl   compiles and runs, then must exit 1 with X.expected on stderr
#   truncation            every valid file cut at 30 points: fplc must exit 0 or 1, never crash
#
# Error tests run from inside their folder, so diagnostics start with "X.fpl:" and the
# expected files do not depend on where the repo is.
# Expected files are written by hand, never produced by fplc (.claude/rules/c-flex.md).

set -u
cd "$(dirname "$0")"                    # run from the repo root, wherever we were called from

make -s || { echo "build failed"; exit 1; }

# Homebrew's LLVM on macOS (keg-only, like in the Makefile), else clang/opt on the PATH.
BREW_LLVM=/opt/homebrew/opt/llvm/bin
if [ -x "$BREW_LLVM/clang" ]; then
    CLANG="$BREW_LLVM/clang"; OPT="$BREW_LLVM/opt"
else
    CLANG=clang; OPT=opt
fi

FPLC="$PWD/build/fplc"
OUT="$PWD/build/tests"                  # every generated file goes here, never into tests/
mkdir -p "$OUT"
pass=0
fail=0

ok()  { echo "PASS  $1"; pass=$((pass + 1)); }
bad() { echo "FAIL  $1: $2"; fail=$((fail + 1)); }

# ---- valid programs: compile, verify, link, run, compare stdout ----
for src in tests/valid/*.fpl; do
    name=$(basename "$src" .fpl)
    ll="$OUT/$name.ll"
    exe="$OUT/$name"
    if ! "$FPLC" "$src" --emit-ll -o "$ll" 2> "$OUT/$name.err"; then
        bad "$src" "fplc reported errors:"; cat "$OUT/$name.err"; continue
    fi
    if ! "$OPT" -passes=verify -disable-output "$ll" 2> "$OUT/$name.err"; then
        bad "$src" "invalid LLVM IR:"; cat "$OUT/$name.err"; continue
    fi
    # Our .ll has no target triple; clang uses the host's and would warn that it is
    # "overriding the module target triple". -Wno-override-module silences only that.
    if ! "$CLANG" -Wno-override-module "$ll" runtime.c -o "$exe" 2> "$OUT/$name.err"; then
        bad "$src" "clang failed:"; cat "$OUT/$name.err"; continue
    fi
    "$exe" > "$OUT/$name.out"
    status=$?
    if [ $status -ne 0 ]; then
        bad "$src" "the program exited with status $status"
    elif ! diff -u "${src%.fpl}.expected" "$OUT/$name.out" > "$OUT/$name.diff"; then
        bad "$src" "wrong output (- expected, + actual):"; cat "$OUT/$name.diff"
    else
        ok "$src"
    fi
done

# ---- runtime errors: compile and run fine, then the program must stop with exit status 1
#      and exactly the expected message on stderr (e.g. division by zero, spec §6).
#      Compiled from inside the folder, so the message starts with "X.fpl:". ----
for src in tests/runtime/*.fpl; do
    dir=$(dirname "$src")
    file=$(basename "$src")
    name="runtime_${file%.fpl}"
    ll="$OUT/$name.ll"
    exe="$OUT/$name"
    if ! (cd "$dir" && "$FPLC" "$file" --emit-ll -o "$ll") 2> "$OUT/$name.err"; then
        bad "$src" "fplc reported errors:"; cat "$OUT/$name.err"; continue
    fi
    if ! "$OPT" -passes=verify -disable-output "$ll" 2> "$OUT/$name.err"; then
        bad "$src" "invalid LLVM IR:"; cat "$OUT/$name.err"; continue
    fi
    if ! "$CLANG" -Wno-override-module "$ll" runtime.c -o "$exe" 2> "$OUT/$name.err"; then
        bad "$src" "clang failed:"; cat "$OUT/$name.err"; continue
    fi
    "$exe" > /dev/null 2> "$OUT/$name.stderr"
    status=$?
    if [ $status -ne 1 ]; then
        bad "$src" "expected exit status 1, got $status"
    elif ! diff -u "${src%.fpl}.expected" "$OUT/$name.stderr" > "$OUT/$name.diff"; then
        bad "$src" "wrong runtime error (- expected, + actual):"; cat "$OUT/$name.diff"
    else
        ok "$src"
    fi
done

# ---- error and recovery programs: must be rejected with exactly the expected diagnostics ----
for src in tests/errors/*.fpl tests/recovery/*.fpl; do
    dir=$(dirname "$src")
    file=$(basename "$src")
    name="${dir##*/}_${file%.fpl}"
    (cd "$dir" && "$FPLC" "$file" --check) > /dev/null 2> "$OUT/$name.stderr"
    status=$?
    if [ $status -ne 1 ]; then
        bad "$src" "expected exit status 1, got $status"
    elif ! diff -u "${src%.fpl}.expected" "$OUT/$name.stderr" > "$OUT/$name.diff"; then
        bad "$src" "wrong diagnostics (- expected, + actual):"; cat "$OUT/$name.diff"
    else
        ok "$src"
    fi
done

# ---- truncation: cutting a valid program anywhere must never crash fplc (directive §6).
#      Each valid file is cut at 30 evenly spaced byte positions; fplc --check may accept
#      (exit 0) or reject (exit 1) the piece, but any other status (e.g. 139 = segfault)
#      is a crash. Every byte would take ~40 s, so 30 points per file keep this fast. ----
cuts=0
crashes=0
for src in tests/valid/*.fpl; do
    size=$(wc -c < "$src")
    for i in $(seq 1 30); do
        n=$((size * i / 31))                        # 30 cut points strictly inside the file
        head -c "$n" "$src" > "$OUT/truncated.fpl"
        "$FPLC" "$OUT/truncated.fpl" --check > /dev/null 2>&1
        status=$?
        cuts=$((cuts + 1))
        if [ $status -ne 0 ] && [ $status -ne 1 ]; then
            echo "  crash: $src cut after $n bytes, exit status $status"
            crashes=$((crashes + 1))
        fi
    done
done
if [ $crashes -eq 0 ]; then
    ok "truncation ($cuts cut programs, no crash)"
else
    bad "truncation" "$crashes of $cuts cut programs crashed fplc"
fi

echo
echo "$pass passed, $fail failed"
[ $fail -eq 0 ]
