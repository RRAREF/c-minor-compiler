# C Minor Compiler — Developer Report

## 1. Project Overview

This project implements a restricted C Minor compiler in C11 according to C Minor Compiler SRS Version 1.0.

The compiler targets Linux x86-64, ELF and the System V AMD64 ABI. LLVM llc is used as the approved native code-generation backend.

## 2. Design and Architecture

The compiler uses the following pipeline:

1. Source loading and validation
2. Lexical analysis
3. Parsing and AST construction
4. Semantic analysis and symbol-table construction
5. Student-owned intermediate representation lowering
6. Student IR validation
7. LLVM textual IR generation
8. Native assembly generation through LLVM llc

The original C Minor source is not translated into C. The student implementation owns the front end, semantic analysis, intermediate representation and lowering to LLVM textual IR.

Detailed architecture: docs/design/compiler-architecture.md

## 3. Implementation

- Implementation language: C11
- Build system: GNU Make
- Compiler: GCC
- Front end: student-written lexer and parser
- AST: student-defined abstract syntax tree
- Semantic stage: symbol tables, scope handling and semantic validation
- Intermediate representation: separate student-owned IR
- Backend: student-written LLVM textual IR emitter
- Native assembly: LLVM llc

The compiler driver coordinates the stages and exposes the supported command-line modes.

## 4. Target and Toolchain

- Target triple: x86_64-pc-linux-gnu
- Object format: ELF
- ABI: System V AMD64
- Tested LLVM llc version: 21.1.8
- GCC observed version: 15.2.0
- GNU Make observed version: 4.4.1
- Python observed version: 3.14.4
- Bash observed version: 5.3.9
- Git observed version: 2.53.0
- Environment: Ubuntu on WSL2, Linux x86-64

The installed Ubuntu package metadata reported LLVM package version 21.1.6-71, while the llc executable reported version 21.1.8. These are recorded separately.

Build flags:

    -std=c11 -Wall -Wextra -Werror -pedantic -O2

Backend assembly command:

    llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm

## 5. Testing and Results

The project includes lexer, parser, semantic, IR, backend, integration and robustness test suites.

Recorded results:

- Clean strict C11 build completed successfully.
- 35 distinct positive parser cases passed.
- 25 distinct negative parser cases passed.
- 100 unique malformed mutated inputs were rejected.
- Robustness test used a five-second timeout per malformed input.
- 2048-character line boundary accepted; 2049-character boundary rejected.
- 4000-token boundary accepted; 4001-token boundary rejected.
- Semantic analysis and symbol-dump suites passed.
- 211 recorded IR assertions passed.
- LLVM textual IR was generated and processed by LLVM llc 21.1.8.
- Generated assembly was assembled and linked using GCC.
- Native backend acceptance and integration execution tests passed.
- Manual CLI checks covered help, version, capabilities, check mode, invalid options, exit statuses and output preservation.

Full test details: docs/testing/test-plan.md

## 6. Resource Limits

The compiler reports the following limits:

| Property | Limit |
|---|---:|
| Source size | 32768 bytes |
| Source line length | 2048 characters |
| Tokens | 4000 |
| Block nesting | 16 |
| Expression nesting | 16 |
| User functions | 32 |
| Function parameters | 6 |
| Local declarations per block | 64 |

The presence of a reported limit does not by itself establish that every boundary has passed a test. The traceability matrix records remaining verification work.

## 7. Known Verification Gaps

The following work must be completed before claiming full SRS acceptance:

- Audit all 98 compulsory requirement IDs against their exact SRS clauses.
- Establish direct implementation and test evidence for each requirement.
- Verify all resource boundaries, including source size, nesting, function count, parameter count and local declarations.
- Expand automated CLI regression coverage for the manually checked cases.
- Verify every required capabilities field and diagnostic category.
- Complete the dependency, download-source, license and AI-assistance disclosures.
- Prepare and retain the complete source-to-executable evidence artifacts.

The current requirement statuses are maintained in docs/requirements/traceability.md. Partial and Pending requirements must not be described as fully verified.

## 8. Reproducibility

From the repository root:

    make clean
    make -B
    make test

Backend acceptance tests:

    bash tests/backend/run_tests.sh

The test environment and recorded observations are described in docs/testing/test-plan.md.

## 9. Project Change History

The implementation has been developed through separate Git milestones. The repository history records the lexer, parser, semantic analysis, student IR and LLVM backend milestones.

The current M6 documentation and verification work must not be treated as complete until its remaining compulsory deliverables and evidence are checked.

## 10. Third-Party Tools and Assistance

The project uses GCC, GNU Make, LLVM llc, Bash, Python 3, Git and the Linux/WSL environment.

Exact package versions and official download/source references should be retained in the dependency and license record. Third-party tool licenses remain applicable to their respective tools.

AI assistance was used during development for explanations, planning, code review, debugging suggestions, test design and documentation drafting. The student remains responsible for reviewing, running, validating and understanding the submitted implementation. This disclosure should be aligned with the applicable course and instructor policy.
