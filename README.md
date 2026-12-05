# C Minor Compiler

A student-developed restricted C Minor compiler implemented in C11.

## Target Platform
- Linux x86-64
- System V AMD64 ABI
- ELF
- LLVM llc 21.1.8 (SRS reference 23.1.3; see docs/dependencies-and-licenses.md)
- Target triple: x86_64-pc-linux-gnu

## Compiler Pipeline
1. Lexical analysis
2. Parsing and AST construction
3. Semantic analysis and symbol tables
4. Student-owned intermediate representation
5. IR validation
6. LLVM textual IR generation
7. Native assembly generation using LLVM llc

## Build

    make clean
    make

## Usage

    ./cminorcc --help
    ./cminorcc --version
    ./cminorcc --capabilities
    ./cminorcc --check program.cm
    ./cminorcc --dump-tokens program.cm
    ./cminorcc --dump-ast program.cm
    ./cminorcc --dump-symbols program.cm
    ./cminorcc --dump-ir program.cm
    ./cminorcc --emit-backend-ir -o program.ll program.cm
    ./cminorcc -o program.s program.cm

Link and run:

    gcc -no-pie program.s -o program
    ./program

## Tests

    make test
    make evidence

## Project Structure

- src/lexer: Lexer and token definitions
- src/parser: Parser and AST
- src/semantic: Semantic analysis
- src/ir: Student-owned IR
- src/backend: LLVM backend
- src/main: Command-line driver
- tests: Regression and backend tests
- docs: Requirements, design and testing documentation

## Status

Lexer, parser, semantic analysis, student IR, IR validation, LLVM emission and CLI have been implemented. Automated tests are run with `make test`. Requirements that still need inspection or student action are listed in docs/requirements/traceability.md.

## Setup on a New PC

Needs Ubuntu 24.04 or newer (native or WSL).

    sudo apt update
    sudo apt install -y build-essential llvm python3 git
    git clone https://github.com/RRAREF/c-minor-compiler.git
    cd c-minor-compiler
    make
    make test

## Demo

    ./cminorcc -o demo.s examples/acceptance.cm
    gcc -no-pie demo.s -o demo
    ./demo; echo "exit=$?"
    ./cminorcc --check examples/invalid.cm
