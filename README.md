# C Minor Compiler

A student-developed compiler for the restricted C Minor language subset.

## Target Platform
- Linux x86-64
- System V AMD64 ABI
- ELF executable format

## Implementation
- C (C11)
- LLVM 21.1.8
- LLVM llc for assembly generation

## Compiler Pipeline
1. Lexical Analysis
2. Parsing and AST Construction
3. Semantic Analysis and Symbol Tables
4. Student Intermediate Representation (IR)
5. Backend IR Generation
6. Assembly Generation using LLVM llc

## Project Structure
- src/lexer/ - Lexer implementation
- src/parser/ - Parser and AST
- src/semantic/ - Semantic analysis
- src/ir/ - Student IR
- src/backend/ - Backend code generation
- src/main/ - Compiler entry point
- tests/ - Test cases
- docs/ - Documentation
- examples/ - Sample programs

## Current Progress
- [x] Development environment setup
- [x] LLVM backend smoke test
- [x] Lexer implementation
- [x] Lexer regression tests
- [ ] Parser and AST
- [ ] Semantic analysis
- [ ] Student IR
- [ ] Backend lowering
- [ ] End-to-end integration

## Lexer Tests
Run the regression test script:
tests/lexer/run_tests.sh

Tests use AddressSanitizer and UndefinedBehaviorSanitizer.

## Build
Full build instructions will be added after implementation of the compiler pipeline.
