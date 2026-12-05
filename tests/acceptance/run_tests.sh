#!/usr/bin/env bash
# SRS acceptance tests. C Minor sources go only to cminorcc; gcc sees .s and .o.
set -u

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CMC="$ROOT/cminorcc"
DIR="$ROOT/tests/acceptance"
WORK="$(mktemp -d)"
trap 'chmod -R u+w "$WORK"; rm -rf "$WORK"' EXIT

passed=0
failed=0

ok()   { passed=$((passed + 1)); echo "PASS: $1"; }
fail() { failed=$((failed + 1)); echo "FAIL: $1"; }
check() { if [ "$2" = "$3" ]; then ok "$1"; else fail "$1 (expected $3, got $2)"; fi; }

echo "== positive programs: compile, assemble, link, run =="
for src in "$DIR"/positive/*.cm; do
    name="$(basename "$src" .cm)"
    if timeout 5 "$CMC" "$src" -o "$WORK/$name.s" 2>"$WORK/err" &&
       gcc -c "$WORK/$name.s" -o "$WORK/$name.o" &&
       gcc -no-pie "$WORK/$name.o" -o "$WORK/$name"; then
        timeout 5 "$WORK/$name"
        check "$name" "$?" 0
    else
        fail "$name (build failed: $(head -3 "$WORK/err"))"
    fi
done

echo "== negative programs: status 1, category, location, no output =="
while read -r file code line column; do
    case "$file" in ''|'#'*) continue ;; esac
    src="$DIR/negative/$file"
    timeout 5 "$CMC" "$src" -o "$WORK/neg.s" 2>"$WORK/err" >/dev/null
    status=$?
    where="$src:"
    [ "$line" != "-" ] && where="$src:$line:$column"
    if [ "$status" = 1 ] && [ ! -e "$WORK/neg.s" ] &&
       grep -F "error[$code]" "$WORK/err" | grep -qF "$where"; then
        ok "$file"
    else
        fail "$file (status $status: $(head -2 "$WORK/err"))"
    fi
    rm -f "$WORK/neg.s"
done < "$DIR/negative/expected.txt"

echo "== driver behaviour =="
cd "$WORK" || exit 1
cp "$DIR/positive/srs_b2_recursion.cm" demo.cm
cp demo.cm demo2.c
printf 'int main(void) { return x; }\n' > bad.cm

"$CMC" demo.cm; check "default output is input.s" "$?:$(test -s demo.s && echo yes)" "0:yes"
"$CMC" demo2.c -o c.s; check ".c input accepted" "$?" 0
"$CMC" --backend=llvm demo.cm -o b.s; check "--backend=llvm" "$?" 0

for dump in --dump-tokens --dump-ast --dump-symbols --dump-ir --emit-backend-ir; do
    rm -f demo.s
    "$CMC" "$dump" demo.cm > one.txt; first=$?
    "$CMC" "$dump" demo.cm > two.txt
    if [ "$first" = 0 ] && [ -s one.txt ] && cmp -s one.txt two.txt && [ ! -e demo.s ]; then
        ok "$dump: deterministic, no .s"
    else
        fail "$dump"
    fi
done

"$CMC" --check demo.cm > out.txt; check "--check valid" "$?:$(wc -c < out.txt)" "0:0"
PATH=/nonexistent "$CMC" --check demo.cm; check "--check does not run backend" "$?" 0
"$CMC" --check bad.cm 2>/dev/null; check "--check invalid" "$?" 1
"$CMC" --emit-backend-ir demo.cm -o demo.ll
llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm demo.ll -o manual.s; check "emitted .ll is valid for llc" "$?" 0
"$CMC" demo.cm -o first.s; "$CMC" demo.cm -o second.s
cmp -s first.s second.s; check "assembly is reproducible" "$?" 0

echo "KEEP" > keep.s
PATH=/nonexistent "$CMC" demo.cm -o keep.s 2>err.txt
check "missing backend fails" "$?" 1
grep -q 'error\[BACKEND_ERROR\]' err.txt; check "missing backend -> BACKEND_ERROR" "$?" 0
check "existing .s preserved (backend failure)" "$(cat keep.s)" KEEP
mkdir fake && printf '#!/bin/sh\nexit 1\n' > fake/llc && chmod +x fake/llc
PATH="$WORK/fake:$PATH" "$CMC" demo.cm -o keep.s 2>err.txt
grep -q 'exit status 1' err.txt; check "backend exit status reported" "$?" 0
"$CMC" bad.cm -o keep.s 2>/dev/null
check "existing .s preserved (source error)" "$(cat keep.s)" KEEP
check "no temporary files left" "$(find . -name '*.tmp.*' | wc -l)" 0

"$CMC" demo.cm -o no/such/dir/out.s 2>err.txt
check "unusable output directory" "$?:$(grep -c IO_ERROR err.txt)" "1:1"
mkdir locked && echo KEEP > locked/out.s && chmod 555 locked
if [ "$(id -u)" != 0 ]; then
    "$CMC" demo.cm -o locked/out.s 2>err.txt
    check "unwritable directory keeps .s" "$?:$(cat locked/out.s)" "1:KEEP"
else
    echo "SKIP: unwritable directory test (running as root)"
fi
"$CMC" missing.cm 2>err.txt; check "missing input" "$?:$(grep -c IO_ERROR err.txt)" "1:1"
"$CMC" demo.cm -o demo.cm 2>/dev/null; check "refuses to overwrite input" "$?" 2
cp demo.cm 'a;touch HACKED;.cm'
"$CMC" 'a;touch HACKED;.cm' -o q.s; check "file name is never run by a shell" "$?:$(test -e HACKED && echo bad)" "0:"

for args in "" "--bogus demo.cm" "demo.cm demo2.c" "--check --dump-ast demo.cm" \
            "--check demo.cm -o x.s" "--backend=qbe demo.cm" "demo.txt" "demo.cm -o"; do
    # shellcheck disable=SC2086
    "$CMC" $args >/dev/null 2>err.txt
    check "bad command line: '$args'" "$?:$(grep -c COMMAND_ERROR err.txt)" "2:1"
done

for info in --help --version --capabilities; do
    "$CMC" "$info" > out.txt; check "$info" "$?:$(test -s out.txt && echo yes)" "0:yes"
done
"$CMC" --capabilities | grep -q 'Installed backend version: LLVM version'; check "capabilities shows llc version" "$?" 0
"$CMC" --capabilities > caps.txt
for item in 'Target: x86_64' 'Backend: LLVM' 'language profile' 'extensions: .cm, .c' \
            'source size: 32768' 'line length: 2048' 'tokens: 4000' 'block nesting: 16' \
            'expression nesting: 16' 'user functions: 32' 'function parameters: 6' \
            'per block: 64' 'Preprocessing: unsupported' 'Optional language extensions: none'; do
    grep -qF "$item" caps.txt; check "capabilities lists '$item'" "$?" 0
done

printf 'int main(void) {\n return a;\n}\nint f(void) { int ; }\nint g(void) { return }\n' > many.cm
check "parser reports independent errors" "$("$CMC" many.cm 2>&1 | grep -c SYNTAX_ERROR)" 2
printf 'int main(void) { return 0; }\0 junk' > nul.cm
"$CMC" --check nul.cm 2>/dev/null; check "NUL byte is not end of file" "$?" 1

echo "== 300 malformed inputs against a sanitizer build =="
if gcc -std=c11 -g -fsanitize=address,undefined "$ROOT"/src/*/*.c \
       -o "$WORK/cminorcc-sanitized" &&
   python3 "$DIR/robustness.py" "$WORK/cminorcc-sanitized"; then
    ok "robustness with AddressSanitizer and UBSan"
else
    fail "robustness with AddressSanitizer and UBSan"
fi

echo
echo "Acceptance: $passed passed, $failed failed"
[ "$failed" = 0 ]
