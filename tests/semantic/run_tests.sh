#!/usr/bin/env bash

set -e

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="/tmp/cminor-semantic-tests"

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
)

SOURCES=(
    "$ROOT_DIR/src/lexer/token.c"
    "$ROOT_DIR/src/lexer/lexer.c"
    "$ROOT_DIR/src/parser/ast.c"
    "$ROOT_DIR/src/parser/parser.c"
    "$ROOT_DIR/src/semantic/semantic.c"
)

mkdir -p "$BUILD_DIR"

echo "===== Building semantic analysis tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/semantic/semantic_test.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/semantic_test"

echo
echo "===== Running semantic analysis tests ====="

"$BUILD_DIR/semantic_test"

echo
echo "===== Building semantic API tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/semantic/semantic_api_test.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/semantic_api_test"

echo
echo "===== Running semantic API tests ====="

"$BUILD_DIR/semantic_api_test"

echo
echo "===== Building expression annotation tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/semantic/semantic_expression_test.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/semantic_expression_test"

echo
echo "===== Running expression annotation tests ====="

"$BUILD_DIR/semantic_expression_test"

echo
echo "===== Building malformed AST tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/semantic/semantic_malformed_ast_test.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/semantic_malformed_ast_test"

echo
echo "===== Running malformed AST tests ====="

"$BUILD_DIR/semantic_malformed_ast_test"

echo
echo "===== Building semantic dump tests ====="

"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/semantic/semantic_dump_test.c" \
    "$ROOT_DIR/src/semantic/semantic_dump.c" \
    "${SOURCES[@]}" \
    -o "$BUILD_DIR/semantic_dump_test"

echo
echo "===== Running semantic dump tests ====="

"$BUILD_DIR/semantic_dump_test"

echo
echo "================================"
echo " ALL SEMANTIC TESTS PASSED"
echo "================================"
