#!/usr/bin/env bash

set -e

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="/tmp/cminor-parser-tests"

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
)

LEXER_SOURCES=(
    "$ROOT_DIR/src/lexer/token.c"
    "$ROOT_DIR/src/lexer/lexer.c"
)

PARSER_SOURCES=(
    "$ROOT_DIR/src/parser/ast.c"
    "$ROOT_DIR/src/parser/parser.c"
)

mkdir -p "$BUILD_DIR"

echo "[1/7] Building AST memory test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/ast_memory_test.c" \
    "$ROOT_DIR/src/parser/ast.c" \
    -o "$BUILD_DIR/ast_memory_test"

echo "[2/7] Building parser integration test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_integration_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_integration_test"

echo "[3/7] Building parser positive test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_positive_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_positive_test"

echo "[4/7] Building parser negative test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_negative_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_negative_test"

echo "[5/7] Building parser limits test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_limits_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_limits_test"

echo "[6/7] Building parser EOF test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_eof_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_eof_test"

echo "[7/8] Building parser source span test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_span_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_span_test"

echo "[8/8] Building parser diagnostic test..."
"$CC" "${CFLAGS[@]}" "${INCLUDES[@]}" \
    "$ROOT_DIR/tests/parser/parser_diagnostic_test.c" \
    "${LEXER_SOURCES[@]}" "${PARSER_SOURCES[@]}" \
    -o "$BUILD_DIR/parser_diagnostic_test"

echo
echo "=================================="
echo " Running Parser Tests"
echo "=================================="

echo
echo "AST MEMORY TEST"
"$BUILD_DIR/ast_memory_test"

echo
echo "PARSER INTEGRATION TEST"
"$BUILD_DIR/parser_integration_test"

echo
echo "PARSER POSITIVE TEST"
"$BUILD_DIR/parser_positive_test"

echo
echo "PARSER NEGATIVE TEST"
"$BUILD_DIR/parser_negative_test"

echo
echo "PARSER LIMITS TEST"
"$BUILD_DIR/parser_limits_test"

echo
echo "PARSER EOF TEST"
"$BUILD_DIR/parser_eof_test"

echo
echo "PARSER SOURCE SPAN TEST"
"$BUILD_DIR/parser_span_test"

echo
echo "PARSER DIAGNOSTIC TEST"
"$BUILD_DIR/parser_diagnostic_test"

echo
echo "=================================="
echo " ALL 8 PARSER TEST SUITES PASSED"
echo "=================================="
