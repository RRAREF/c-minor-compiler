# Compiler Architecture

## Pipeline

Source file
-> Lexer
-> Token list
-> Parser
-> Abstract Syntax Tree
-> Semantic analysis
-> Student-owned IR lowering
-> IR validation
-> LLVM textual IR
-> LLVM llc
-> x86-64 assembly

## Lexer
Converts source characters into tokens while retaining source locations for diagnostics.

## Parser
Consumes tokens and constructs AST nodes representing functions, declarations, statements and expressions.

## Semantic Analysis
Checks declarations, identifier usage, types, scopes, function calls and language constraints.

## Student-Owned IR
The IR is independent of both the AST and LLVM representation. It represents variables, temporaries, operations, labels, branches, calls and returns.

## IR Validation
Checks structural consistency before backend emission.

## LLVM Backend
Translates validated student IR into textual LLVM IR. The driver invokes LLVM llc as a separate process to generate native assembly.

The compiler does not translate the original source into C.

## Command-Line Driver
Coordinates source loading, compiler stages, inspection modes and backend execution. Assembly output is written to a temporary file and renamed only after successful generation.
