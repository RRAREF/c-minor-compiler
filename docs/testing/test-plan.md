# Test Plan and Verification Evidence

## 1. Build Environment

- Implementation language: C11
- Build compiler: GCC
- Build flags: -std=c11 -Wall -Wextra -Werror -pedantic -O2
- Operating system: Linux x86-64 (WSL Ubuntu)
- Backend: LLVM llc 21.1.8
- Target triple: x86_64-pc-linux-gnu

## 2. Run All Available Tests

    make clean
    make -B
    make test

## 3. Test Layers

| Layer | Directory | Purpose |
|---|---|---|
| Lexer | tests/lexer/ | Tokenization, locations, limits and lexical errors |
| Parser | tests/parser/ | Grammar, AST, syntax errors and parser limits |
| Semantic | tests/semantic/ | Names, types, scopes and function rules |
| IR | tests/ir/ | Student IR lowering, operands, control flow and validation |
| Backend | tests/backend/ | LLVM IR generation and native execution |
| Integration | tests/integration/ | Compiler driver and complete source-to-executable tests |
| Robustness | tests/robustness/ | Distinct malformed-input rejection and timeout checks |
| Acceptance | tests/acceptance/ | 39 valid programs, 54 invalid programs with category and location, driver behaviour, 300 malformed inputs on a sanitizer build |
| Regression | tests/regression/ | One case for each corrected defect |

## 4. Recorded Verification Results

### Build
- Clean build completed successfully.
- Strict C11 warnings and errors enabled.
- AddressSanitizer and UndefinedBehaviorSanitizer used by lexer, semantic and IR test runners.

### Parser
- 35 distinct positive syntax cases passed.
- 25 distinct negative syntax cases passed.
- Total: 60 distinct parser source cases.

### Robustness
- 100 unique mutated malformed source inputs generated.
- Each compiler invocation has a five-second timeout.
- All 100 malformed inputs were rejected.
- No assembly output was produced for those malformed inputs.

### Lexer and Parser Limits
- 2048-character source line accepted.
- 2049-character source line rejected.
- 4000-token boundary accepted.
- 4001-token boundary rejected.
- Other configured limits are reported by --capabilities.

### Semantic Analysis
- Semantic analysis, API, expression annotation, malformed AST and symbol dump test suites passed.

### Student IR
- IR memory, lowering, variables, comparisons, calls, call ordering, control flow, logical operations and validation tests passed.
- Recorded IR test assertions: 211.

### Backend and Integration
- LLVM textual IR generated from validated student IR.
- LLVM llc 21.1.8 generated x86-64 assembly.
- GCC assembled generated assembly and linked the resulting object.
- Native acceptance executable completed with expected exit status.
- Integration cases B1, B2 and B4 passed.
- Backend acceptance test exercised recursion, loops, continue, nested scopes, shadowing and short-circuit logical operations (B3).

### CLI
Manual checks verified:
- --help, --version and --capabilities.
- --check on valid source.
- Unsupported backend rejection.
- Conflicting mode rejection.
- Invalid extension rejection.
- Source compilation failure exit status.
- Existing assembly output preservation after source failure.
- Failure when the output directory does not exist.

### Acceptance and Regression
Current results for these suites and all others are recorded by `make evidence`
in `docs/evidence/acceptance.test_results.txt`. The unwritable-directory case is
skipped when the tests run as root.

## 5. SRS Verification Boundaries

The recorded results above describe executed tests and manual checks. They do not independently prove every SRS requirement.

The requirement traceability matrix is maintained separately at:

    docs/requirements/traceability.md

Any requirement without direct implementation and verification evidence must remain Partial or Pending.

## 6. Reproducibility

Run the clean build and complete regression suite from the repository root:

    make clean
    make -B
    make test

The backend acceptance runner can also be executed independently:

    bash tests/backend/run_tests.sh
