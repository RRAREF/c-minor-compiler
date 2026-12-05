#!/usr/bin/env python3
"""Run mutated and malformed inputs; the compiler must always stop cleanly.

A case passes when cminorcc finishes within 5 seconds with status 0 or 1,
prints a diagnostic whenever it fails, and no sanitizer reports a problem.
The random seed is fixed, so every run uses the same inputs.
"""
import os
import pathlib
import random
import subprocess
import sys
import tempfile

compiler = os.path.abspath(sys.argv[1])
root = pathlib.Path(__file__).resolve().parent
seeds = [p.read_bytes() for p in sorted((root / "positive").glob("*.cm"))]
rng = random.Random(20261009)

PIECES = [b"{", b"}", b"(", b")", b";", b",", b"=", b"+", b"-", b"!", b"&&",
          b"if", b"else", b"for", b"while", b"int", b"void", b"return",
          b"break", b"x", b"main", b"0", b"99999999999", b"/*", b"*/", b"//",
          b"#", b"\\\n", b"\0", b"\xff", b'"', b"'", b"[", b"?"]


def mutate(data):
    data = bytearray(data)
    for _ in range(rng.randint(1, 6)):
        at = rng.randrange(len(data) + 1)
        kind = rng.randrange(5)
        if kind == 0:
            del data[at:at + rng.randint(1, 20)]
        elif kind == 1:
            data[at:at] = rng.choice(PIECES)
        elif kind == 2:
            data[at:at + 1] = bytes([rng.randrange(256)])
        elif kind == 3:
            data[at:at] = data[at:at + rng.randint(1, 40)]
        else:
            del data[at:]
    return bytes(data)


cases = [
    b"", b"(" * 5000, b"{" * 5000,
    b"int main(void){return " + b"(" * 3000 + b"1;}",
    b"int main(void){return " + b"-" * 3000 + b"1;}",
    b"int main(void){return " + b"1+" * 1900 + b"1;}",
    b"int main(void){" + b"if(1)" * 750 + b";return 0;}",
    b"int main(void){int a;" + b"a=" * 1900 + b"1;return 0;}",
    b"int " * 3900, b";" * 3900, bytes(range(256)),
]
seen = set(cases)
while len(cases) < 300:
    candidate = mutate(rng.choice(seeds))
    if candidate not in seen:
        seen.add(candidate)
        cases.append(candidate)

failures = rejected = 0
with tempfile.TemporaryDirectory() as work:
    path = os.path.join(work, "case.cm")
    for number, source in enumerate(cases):
        pathlib.Path(path).write_bytes(source)
        try:
            run = subprocess.run(
                [compiler, "--emit-backend-ir", path],
                capture_output=True, timeout=5)
        except subprocess.TimeoutExpired:
            print(f"FAIL case {number}: timeout")
            failures += 1
            continue
        bad_status = run.returncode not in (0, 1)
        silent = run.returncode == 1 and b"error[" not in run.stderr
        memory = b"Sanitizer" in run.stderr or b"runtime error" in run.stderr
        rejected += run.returncode == 1
        if bad_status or silent or memory:
            failures += 1
            print(f"FAIL case {number}: status {run.returncode}")
            print(run.stderr.decode(errors="replace")[:800])

print(f"Robustness: {len(cases)} inputs ({rejected} rejected), "
      f"{failures} failures")
sys.exit(1 if failures or rejected < 100 else 0)
