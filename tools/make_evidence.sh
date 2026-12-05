#!/usr/bin/env bash
# Regenerate docs/evidence on this machine. Run through: make evidence
set -u
cd "$(dirname "$0")/.." || exit 1
OUT=docs/evidence
SRC=examples/acceptance.cm
mkdir -p "$OUT"
: > "$OUT/acceptance.commands.txt"

run() { # record a command and its exit status
    echo "\$ $*" >> "$OUT/acceptance.commands.txt"
    "$@"
    status=$?
    echo "exit=$status" >> "$OUT/acceptance.commands.txt"
    return $status
}

{
    date -u +"generated: %Y-%m-%d %H:%M UTC"
    uname -srm
    gcc --version | head -n 1
    as --version | head -n 1
    make --version | head -n 1
    llc --version | grep -i version
    ./cminorcc --capabilities
} > "$OUT/acceptance.versions.txt"

run ./cminorcc --dump-tokens "$SRC" > "$OUT/acceptance.tokens.txt"
run ./cminorcc --dump-ast "$SRC" > "$OUT/acceptance.ast.txt"
run ./cminorcc --dump-symbols "$SRC" > "$OUT/acceptance.symbols.txt"
run ./cminorcc --dump-ir "$SRC" > "$OUT/acceptance.ir.txt"
run ./cminorcc --emit-backend-ir "$SRC" -o "$OUT/acceptance.llvm.ll"
run ./cminorcc "$SRC" -o "$OUT/acceptance.s"
run gcc -c "$OUT/acceptance.s" -o "$OUT/acceptance.o"
run gcc -no-pie "$OUT/acceptance.o" -o "$OUT/acceptance"
run "$OUT/acceptance"
run ./cminorcc --check examples/invalid.cm 2> "$OUT/acceptance.failure.txt"

make test > "$OUT/acceptance.test_results.txt" 2>&1
status=$?
echo "make test exit=$status" | tee -a "$OUT/acceptance.commands.txt"
python3 tools/make_traceability.py "$status"
echo "Evidence written to $OUT/"
exit $status
