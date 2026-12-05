#!/usr/bin/env bash
set -eu

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

cd "$ROOT"

PASS=0
FAIL=0

run_test() {
    name="$1"
    source="$2"
    expected="$3"

    asm="$TMP/$name.s"
    obj="$TMP/$name.o"
    exe="$TMP/$name"

    echo "===== $name ====="

    if ! ./cminorcc "$source" -o "$asm"; then
        echo "FAIL: compiler rejected $name"
        FAIL=$((FAIL + 1))
        return
    fi

    if ! test -s "$asm"; then
        echo "FAIL: assembly missing for $name"
        FAIL=$((FAIL + 1))
        return
    fi

    if ! gcc -c "$asm" -o "$obj"; then
        echo "FAIL: assembly failed to assemble for $name"
        FAIL=$((FAIL + 1))
        return
    fi

    if ! gcc -no-pie "$obj" -o "$exe"; then
        echo "FAIL: linking failed for $name"
        FAIL=$((FAIL + 1))
        return
    fi

    set +e
    "$exe"
    status=$?
    set -e

    if [ "$status" -ne "$expected" ]; then
        echo "FAIL: expected exit $expected, got $status"
        FAIL=$((FAIL + 1))
        return
    fi

    echo "PASS: $name (exit $status)"
    PASS=$((PASS + 1))
}

cat > "$TMP/B1.cm" <<'SRC'
int main(void) {
    // A directive-looking #include is just a comment.
    int a = 10; /* a non-nested block comment */
    int/**/b = 2;
    int total = a + b * 3;
    if (total != 16) return 1;
    return 0;
}
SRC

cat > "$TMP/B2.cm" <<'SRC'
int fact(int n);

int main(void) {
    if (fact(5) != 120) return 1;
    return 0;
}

int fact(int n) {
    if (n <= 1) return 1;
    return n * fact(n - 1);
}
SRC

cat > "$TMP/B4.cm" <<'SRC'
void noop(void) {
    return;
}

int add(int a, int b) {
    return a + b;
}

int main(void) {
    noop();
    if (add(19, 23) != 42) return 1;
    return 0;
}
SRC

run_test "B1_precedence_comments" "$TMP/B1.cm" 0
run_test "B2_prototype_recursion" "$TMP/B2.cm" 0
run_test "B4_void_function_calls" "$TMP/B4.cm" 0

echo
echo "Passed: $PASS"
echo "Failed: $FAIL"

if [ "$FAIL" -ne 0 ]; then
    exit 1
fi

echo "ALL INTEGRATION ACCEPTANCE TESTS PASSED"
