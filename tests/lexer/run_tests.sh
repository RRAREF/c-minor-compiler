#!/usr/bin/env bash

set -e

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
TEST_DIR="$ROOT_DIR/tests/lexer"
BUILD_DIR="/tmp/cminor-lexer-tests"

mkdir -p "$BUILD_DIR"

TESTS=(
    lexer_smoke_test
    lexer_error_test
    lexer_operator_test
    lexer_integer_test
    lexer_position_test
    lexer_edge_test
    lexer_unsupported_test
    lexer_null_test
    lexer_keyword_test
    lexer_malformed_number_test
    lexer_capacity_test
    lexer_newline_test
    lexer_diagnostic_test
)

PASSED=0

for test in "${TESTS[@]}"; do
    echo "===== $test ====="

    gcc -std=c11 -Wall -Wextra -Werror -pedantic \
        -fsanitize=address,undefined \
        -fno-omit-frame-pointer \
        -g \
        -I"$ROOT_DIR/src/lexer" \
        "$TEST_DIR/$test.c" \
        "$ROOT_DIR/src/lexer/lexer.c" \
        "$ROOT_DIR/src/lexer/token.c" \
        -o "$BUILD_DIR/$test"

    "$BUILD_DIR/$test"

    PASSED=$((PASSED + 1))
done

echo
echo "================================"
echo "ALL $PASSED LEXER TESTS PASSED"
echo "================================"
