#!/usr/bin/env bash
set -e

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="/tmp/cminor-backend-tests"

CC="${CC:-gcc}"

mkdir -p "$BUILD_DIR"

CFLAGS=(
    -std=c11
    -Wall
    -Wextra
    -Werror
    -pedantic
)

INCLUDES=(
    -I"$ROOT_DIR/src/lexer"
    -I"$ROOT_DIR/src/parser"
    -I"$ROOT_DIR/src/semantic"
    -I"$ROOT_DIR/src/ir"
    -I"$ROOT_DIR/src/backend"
)

SOURCES=(
    "$ROOT_DIR/src/lexer/token.c"
    "$ROOT_DIR/src/lexer/lexer.c"
    "$ROOT_DIR/src/parser/ast.c"
    "$ROOT_DIR/src/parser/parser.c"
    "$ROOT_DIR/src/semantic/semantic.c"
    "$ROOT_DIR/src/ir/ir.c"
    "$ROOT_DIR/src/backend/backend.c"
)

echo "===== Building backend pipeline test ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/backend/backend_pipeline_test.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/backend_pipeline_test"

echo
echo "===== Generating LLVM IR ====="

"$BUILD_DIR/backend_pipeline_test" "$BUILD_DIR/acceptance.ll"

echo
echo "===== Verifying LLVM IR with llc ====="

llc --version | head -n 1

llc -O0 \
    -mtriple=x86_64-pc-linux-gnu \
    -filetype=asm \
    "$BUILD_DIR/acceptance.ll" \
    -o "$BUILD_DIR/acceptance.s"

echo
echo "===== Linking native executable ====="

gcc -no-pie \
    "$BUILD_DIR/acceptance.s" \
    -o "$BUILD_DIR/acceptance"

echo
echo "===== Running acceptance executable ====="

set +e
"$BUILD_DIR/acceptance"
STATUS=$?
set -e

if [ "$STATUS" -ne 0 ]; then
    echo "[FAIL] Acceptance executable returned $STATUS"
    exit 1
fi

echo "[PASS] Appendix B.3 behavior and recursive function execution"
echo "ALL BACKEND PIPELINE TESTS PASSED"
