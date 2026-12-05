#!/usr/bin/env bash

set -e

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="/tmp/cminor-ir-tests"

CC="${CC:-gcc}"

CFLAGS=(
    -std=c11
    -Wall
    -Wextra
    -Werror
    -pedantic
    -fsanitize=address,undefined
    -fno-omit-frame-pointer
    -g
)

INCLUDES=(
    -I"$ROOT_DIR/src/lexer"
    -I"$ROOT_DIR/src/parser"
    -I"$ROOT_DIR/src/semantic"
    -I"$ROOT_DIR/src/ir"
)

COMMON_SOURCES=(
    "$ROOT_DIR/src/lexer/token.c"
    "$ROOT_DIR/src/lexer/lexer.c"
    "$ROOT_DIR/src/parser/ast.c"
    "$ROOT_DIR/src/parser/parser.c"
    "$ROOT_DIR/src/semantic/semantic.c"
    "$ROOT_DIR/src/ir/ir.c"
)

mkdir -p "$BUILD_DIR"

echo "===== Building IR memory tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_memory_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_memory_test"

echo
echo "===== Running IR memory tests ====="

"$BUILD_DIR/ir_memory_test"

echo
echo "===== Building IR lowering tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_lowering_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_lowering_test"

echo
echo "===== Running IR lowering tests ====="

"$BUILD_DIR/ir_lowering_test"

echo
echo "===== Building IR variable tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_variables_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_variables_test"

echo
echo "===== Running IR variable tests ====="

"$BUILD_DIR/ir_variables_test"

echo
echo "=============================="
echo
echo "===== Building IR comparison tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_comparison_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_comparison_test"

echo
echo "===== Running IR comparison tests ====="

"$BUILD_DIR/ir_comparison_test"

echo
echo "===== Building IR call tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_call_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_call_test"

echo
echo "===== Running IR call tests ====="

"$BUILD_DIR/ir_call_test"

echo
echo "===== Building IR call order tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_call_order_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_call_order_test"

echo
echo "===== Running IR call order tests ====="

"$BUILD_DIR/ir_call_order_test"

echo
echo "===== Building IR control-flow tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_control_flow_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_control_flow_test"

echo
echo "===== Running IR control-flow tests ====="

"$BUILD_DIR/ir_control_flow_test"


echo
echo "===== Building IR logical tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_logical_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_logical_test"

echo
echo "===== Running IR logical tests ====="

"$BUILD_DIR/ir_logical_test"


echo
echo "===== Building IR validation tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/ir/ir_validation_test.c" \
    "${COMMON_SOURCES[@]}" \
    -o "$BUILD_DIR/ir_validation_test"

echo
echo "===== Running IR validation tests ====="

"$BUILD_DIR/ir_validation_test"

echo " ALL IR TESTS PASSED"
echo "=============================="
