#!/usr/bin/env bash
# One automated case for every corrected compulsory defect (CM-CHG-003).
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CC_BIN="$ROOT/cminorcc"
TMP="$(mktemp -d)"
trap 'chmod -R u+w "$TMP"; rm -rf "$TMP"' EXIT
cd "$TMP" || exit 1

passed=0
failed=0
check() { # name actual expected
    if [ "$2" = "$3" ]; then
        passed=$((passed + 1)); echo "PASS: $1"
    else
        failed=$((failed + 1)); echo "FAIL: $1 (expected $3, got $2)"
    fi
}

# C Minor sources go only to cminorcc; gcc receives the .s file.
runs() { # name source
    printf '%s\n' "$2" > p.cm
    if "$CC_BIN" p.cm -o p.s 2>err.txt && gcc -no-pie p.s -o p; then
        timeout 5 ./p; check "$1" "$?" 0
    else
        check "$1" "build failed: $(head -1 err.txt)" 0
    fi
}

rejects() { # name pattern source
    printf '%s\n' "$3" > n.cm
    rm -f n.s
    "$CC_BIN" n.cm -o n.s 2>err.txt
    status=$?
    found=no
    grep -qF -- "$2" err.txt && found=yes
    check "$1" "$status:$found:$([ -e n.s ] && echo file)" "1:yes:"
}

terms=$(printf '1+%.0s' $(seq 1 200))
runs "long operator chain" "int main(void) { return ${terms}0-200; }"
chain=$(printf 'a && %.0s' $(seq 1 40))
runs "long logical chain" "int main(void) { int a = 1; return !(${chain}a); }"
open=$(printf '(%.0s' $(seq 1 16))
close=$(printf ')%.0s' $(seq 1 16))
runs "16 parentheses after =" "int main(void) { int x = 0; x = ${open}1${close}; return x - 1; }"
runs "user function named _start" \
    "int _start(int a) { return a; } int main(void) { return _start(0); }"

rejects "17 parentheses" "LIMIT_ERROR" "int main(void) { return (${open}0${close}); }"
rejects "variable hides function" "CALL_ERROR" \
    "int f(void) { return 0; } int main(void) { int f = 1; return f(); }"
rejects "duplicate prototype parameter" "NAME_ERROR" \
    "int f(int a, int a); int f(int a, int b) { return a; } int main(void) { return 0; }"
rejects "array" "UNSUPPORTED_FEATURE" "int main(void) { int x[2]; return 0; }"
rejects "pointer" "UNSUPPORTED_FEATURE" "int main(void) { int *p; return 0; }"
rejects "global variable" "UNSUPPORTED_FEATURE" "int g; int main(void) { return 0; }"
rejects "hexadecimal literal" "UNSUPPORTED_FEATURE" "int main(void) { return 0x10; }"
rejects "literal out of range" "UNSUPPORTED_FEATURE" "int main(void) { return 2147483648; }"
rejects "missing main location" "n.cm:1:1" "int f(void) { return 0; }"

printf 'int main(void) { return 0; }\0 junk\n' > n.cm
"$CC_BIN" --check n.cm 2>err.txt
check "NUL byte" "$?:$(grep -c 'LEXICAL_ERROR.*n.cm:1:29' err.txt)" "1:1"

printf 'int f(void) { return }\nint g(void) { int ; }\n' > n.cm
check "independent syntax errors" \
    "$("$CC_BIN" --check n.cm 2>&1 | grep -c SYNTAX_ERROR)" 2

printf 'int main(void) { return 0; }\n' > a.cm
cp a.cm original
"$CC_BIN" a.cm -o a.cm 2>err.txt
check "-o input is refused" "$?:$(cmp -s a.cm original && echo intact)" "2:intact"
"$CC_BIN" --emit-backend-ir a.cm -o ./a.cm 2>err.txt
check "-o input is refused for backend IR" "$?:$(cmp -s a.cm original && echo intact)" "2:intact"

"$CC_BIN" a.cm -o a.s >out.txt
check "compile prints nothing on stdout" "$?:$(wc -c < out.txt)" "0:0"
check "output is not owner-only" "$(stat -c %a a.s)" "$(printf '%o' $((0666 & ~$(umask))))"

echo KEEP > keep.s
PATH=/nonexistent "$CC_BIN" a.cm -o keep.s 2>err.txt
check "missing llc" "$?:$(cat keep.s):$(grep -c 'BACKEND_ERROR.*llc -O0.*exit status 127' err.txt)" "1:KEEP:1"
"$CC_BIN" missing.cm 2>err.txt
check "missing input has IO_ERROR" "$?:$(grep -c IO_ERROR err.txt)" "1:1"
"$CC_BIN" --bogus a.cm 2>err.txt
check "bad option has COMMAND_ERROR" "$?:$(grep -c COMMAND_ERROR err.txt)" "2:1"
"$CC_BIN" --capabilities | grep -q 'Installed backend version: LLVM version'
check "installed llc version reported" "$?" 0

echo
echo "Regression: $passed passed, $failed failed"
[ "$failed" = 0 ]
