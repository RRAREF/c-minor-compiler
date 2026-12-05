#!/usr/bin/env bash
set -eu

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

python3 <<'PY'
import subprocess
import tempfile
from pathlib import Path

compiler = Path("./cminorcc").resolve()

passed = 0
failed = 0
mutations = []

# A valid program with enough distinct insertion positions.
declarations = "".join(
    f"int value{i} = {i}; "
    for i in range(40)
)

base_source = (
    "int main(void) { "
    + declarations
    + "return 0; }\n"
)

# Insert an unsupported character at 100 different boundaries.
for position in range(len(base_source) + 1):
    if position > 0 and position < len(base_source):
        if base_source[position - 1] == base_source[position]:
            continue

    mutated = (
        base_source[:position]
        + "@"
        + base_source[position:]
    )

    if mutated not in mutations:
        mutations.append(mutated)

    if len(mutations) == 100:
        break

if len(mutations) != 100:
    raise SystemExit(
        f"Could generate only {len(mutations)} distinct mutations"
    )

if len(set(mutations)) != 100:
    raise SystemExit("Mutation uniqueness check failed")

with tempfile.TemporaryDirectory(prefix="cminor_robustness_") as directory:
    temp = Path(directory)

    for index, mutated_source in enumerate(mutations, start=1):
        source = temp / f"malformed_{index:03}.cm"
        output = temp / f"malformed_{index:03}.s"

        source.write_text(mutated_source, encoding="ascii")

        try:
            result = subprocess.run(
                [
                    str(compiler),
                    str(source),
                    "-o",
                    str(output)
                ],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                timeout=5
            )

            if result.returncode == 0:
                print(f"FAIL {index}: malformed input accepted")
                failed += 1

            elif output.exists():
                print(f"FAIL {index}: assembly produced")
                failed += 1

            else:
                passed += 1

        except subprocess.TimeoutExpired:
            print(f"FAIL {index}: exceeded 5-second timeout")
            failed += 1

        except Exception as error:
            print(f"FAIL {index}: {error}")
            failed += 1

print(f"\nDistinct malformed inputs: {len(mutations)}")
print(f"Malformed inputs passed: {passed}/100")
print(f"Failed: {failed}")

if failed:
    raise SystemExit(1)

print("ALL 100 DISTINCT ROBUSTNESS TESTS PASSED")
PY
