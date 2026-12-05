# C Minor Compiler — User Guide

## Overview
C Minor Compiler is a restricted C Minor compiler implemented in C11. It processes one self-contained .cm or .c source file.

## Target Environment
- Linux x86-64
- ELF object format
- System V AMD64 ABI
- Target triple: x86_64-pc-linux-gnu
- Backend: LLVM llc 21.1.8 (SRS reference release: 23.1.3; see
  `docs/dependencies-and-licenses.md`)

## Accepted Grammar

`"x"` is a literal token, `{X}` zero or more, `[X]` optional, `|` alternative.

    program           = { external } ;
    external          = function_decl | function_def ;
    return_type       = "int" | "void" ;
    function_decl     = return_type identifier "(" prototype_params ")" ";" ;
    function_def      = return_type identifier "(" definition_params ")" block ;
    prototype_params  = "void" | prototype_param { "," prototype_param } ;
    prototype_param   = "int" [ identifier ] ;
    definition_params = "void" | definition_param { "," definition_param } ;
    definition_param  = "int" identifier ;
    local_decl        = "int" identifier [ "=" assignment_expr ] ";" ;
    block             = "{" { block_item } "}" ;
    block_item        = local_decl | statement ;
    statement         = block | expr_stmt | if_stmt | while_stmt | for_stmt
                      | "break" ";" | "continue" ";"
                      | "return" [ assignment_expr ] ";" ;
    expr_stmt         = [ assignment_expr ] ";" ;
    if_stmt           = "if" "(" assignment_expr ")" statement
                        [ "else" statement ] ;
    while_stmt        = "while" "(" assignment_expr ")" statement ;
    for_stmt          = "for" "(" for_init [ assignment_expr ] ";"
                        [ assignment_expr ] ")" statement ;
    for_init          = local_decl | [ assignment_expr ] ";" ;
    assignment_expr   = logical_or [ "=" assignment_expr ] ;
    logical_or        = logical_and { "||" logical_and } ;
    logical_and       = equality { "&&" equality } ;
    equality          = relational { ( "==" | "!=" ) relational } ;
    relational        = additive { ( "<" | "<=" | ">" | ">=" ) additive } ;
    additive          = multiplicative { ( "+" | "-" ) multiplicative } ;
    multiplicative    = unary { ( "*" | "/" | "%" ) unary } ;
    unary             = ( "+" | "-" | "!" ) unary | primary ;
    primary           = integer_literal | identifier [ "(" [ arg_list ] ")" ]
                      | "(" assignment_expr ")" ;
    arg_list          = assignment_expr { "," assignment_expr } ;
    identifier        = ( letter | "_" ) { letter | digit | "_" } ;
    integer_literal   = "0" | nonzero_digit { digit } ;

## Language Rules

- The only value type is signed 32-bit `int`; `void` is only a return type or
  the empty parameter list `(void)`.
- Exactly one `int main(void)`. Functions take 0 to 6 `int` parameters, are
  declared before use, and every declared function is defined in the same file.
- One name per declaration. Inner blocks may shadow outer names.
- Assignment needs a local or parameter on the left.
- Operands and arguments are evaluated left to right; `&&` and `||`
  short-circuit.
- Every `int` function ends with a top-level `return` with an expression.
- Integer literals are decimal, 0 to 2147483647.
- Overflow, division by zero, `INT_MIN / -1` and reading an uninitialized
  variable are undefined.
- A program reports its result only through the exit status of `main`.

## Not Supported

These are outside C Minor (they may be valid in standard C):

- types such as `char`, `float`, `double`, `unsigned`, `bool`; pointers, arrays,
  structures and global variables
- hexadecimal, octal, binary, suffixed and floating literals; strings and
  character literals
- `++`, `--`, compound assignment, bitwise and shift operators, `?:`, casts,
  the comma operator
- `do`-`while`, `switch`, `goto`, labels
- variadic functions, function pointers, external or library calls
- preprocessing directives and backslash-newline splicing

## Build
From the repository root:

    make clean
    make

## Command-Line Usage

General form:

    ./cminorcc [options] input.cm

Available options:

| Option | Purpose |
|---|---|
| -o FILE | Specify output file |
| --check | Check source without generating assembly |
| --dump-tokens | Print lexer tokens |
| --dump-ast | Print AST summary |
| --dump-symbols | Print semantic symbols and scopes |
| --dump-ir | Print student IR |
| --emit-backend-ir | Emit LLVM textual IR |
| --backend=llvm | Select LLVM backend |
| --capabilities | Display compiler capabilities |
| --version | Display compiler version |
| --help | Display help |

## Examples

Display help and version:

    ./cminorcc --help
    ./cminorcc --version
    ./cminorcc --capabilities

Check a source file:

    ./cminorcc --check program.cm

Inspect compiler stages:

    ./cminorcc --dump-tokens program.cm
    ./cminorcc --dump-ast program.cm
    ./cminorcc --dump-symbols program.cm
    ./cminorcc --dump-ir program.cm

Generate LLVM IR:

    ./cminorcc --emit-backend-ir program.cm
    ./cminorcc --emit-backend-ir -o program.ll program.cm

Generate assembly:

    ./cminorcc program.cm
    ./cminorcc -o program.s program.cm

## Assemble, Link and Execute

    gcc -c program.s -o program.o
    gcc -no-pie program.o -o program
    ./program

## Compiler Limits

| Property | Maximum |
|---|---:|
| Source size | 32768 bytes |
| Source line length | 2048 characters |
| Tokens | 4000 |
| Block nesting | 16 |
| Expression nesting | 16 |
| User functions | 32 |
| Function parameters | 6 |
| Local declarations per block | 64 |

Preprocessing is unsupported. No optional language extensions are enabled.

## Exit Status

| Status | Meaning |
|---:|---|
| 0 | Successful operation |
| 1 | Source, file, unsupported-feature or compiler/backend failure |
| 2 | Command-line misuse or invalid option combination |

Diagnostics are written to standard error. Inspection output is written to standard output.

## Diagnostics

Messages carry a category such as `error[NAME_ERROR]`, a description and, for
source errors, `file:line:column`. Categories: LEXICAL_ERROR, SYNTAX_ERROR,
NAME_ERROR, TYPE_ERROR, CALL_ERROR, RETURN_ERROR, CONTROL_FLOW_ERROR,
UNSUPPORTED_FEATURE, UNSUPPORTED_PREPROCESSING_DIRECTIVE,
UNSUPPORTED_LINE_SPLICING, LIMIT_ERROR, IO_ERROR, BACKEND_ERROR, COMMAND_ERROR,
INTERNAL_ERROR.

The parser reports at most one error for each broken top-level construct, up
to 10. Expression nesting counts parenthesis pairs and call argument lists.
`-o` must not name the input file.

## Running Tests

    make clean
    make -B
    make test

Backend acceptance tests:

    bash tests/backend/run_tests.sh

## Project Documentation

- README.md — project overview
- docs/user-guide.md — user guide
- docs/design/compiler-architecture.md — compiler architecture
- docs/testing/test-plan.md — test plan
- docs/requirements/traceability.md — SRS traceability
