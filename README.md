# C Minor Compiler

A student-developed compiler for the restricted C Minor language subset.

## Target Platform

- Linux x86-64
- System V AMD64 ABI
- ELF executable format

## Implementation Language

C (C11)

## Compiler Pipeline

1. Lexical Analysis
2. Parsing and AST Construction
3. Semantic Analysis and Symbol Tables
4. Student Intermediate Representation (IR)
5. Backend IR Generation
6. Assembly Generation using LLVM

## Project Structure

- src/lexer: Lexer implementation
- src/parser: Parser and AST implementation
- src/semantic: Semantic analysis
- src/ir: Student intermediate representation
- src/backend: Backend code generation
- src/main: Compiler entry point
- tests: Compiler test cases
- docs: Project documentation
- examples: Sample C Minor programs

## Build

Build instructions will be added during development.

## Status

Development environment and LLVM backend smoke test completed.
