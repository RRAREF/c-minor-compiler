# C Minor Compiler — Developer Report

Scope: C Minor Compiler SRS 1.0 (9 October 2026). Target: Linux x86-64, ELF,
System V AMD64 ABI. Implementation language: C11, built with GNU Make using
`-std=c11 -Wall -Wextra -Werror -pedantic -O2`. Backend: LLVM `llc`.

## 1. Pipeline

    source -> lexer -> tokens -> parser -> AST -> semantic analysis
           -> student IR -> IR validation -> LLVM IR text -> llc -> .s

The compiler never translates the source into C and never runs a C compiler or
preprocessor on it. The driver is `main()` in `src/main/main.c`; it runs the
stages in order and stops at the first stage that fails.

## 2. Lexer and token model

Code: `src/lexer/token.h`, `src/lexer/lexer.c` (`lexer_scan_tokens`).

A `Token` holds its type, lexeme, integer value, source path, 1-based line and
1-based column. Token types are the end marker, identifiers, integer literals,
the nine keywords (`int void if else while for break continue return`),
punctuation and the operators of the profile.

- `skip_ignored` removes whitespace and both comment forms, and detects
  unterminated block comments and over-long lines.
- `scan_operator` uses longest match; recognisable unsupported operators such as
  `++`, `+=`, `<<` and `?` are reported instead of being split.
- `scan_number` accepts `0` or a nonzero digit followed by digits, up to
  2147483647. Other literal forms are rejected.
- `is_reserved_word` rejects other C reserved words as outside C Minor.
- `#` and `%:` at a directive position, line splicing and non-ASCII characters
  have their own diagnostics.

The lexer stops at its first error.

## 3. Grammar and AST

Code: `src/parser/parser.c`, `src/parser/ast.h`. The grammar is listed in
`docs/user-guide.md`.

The parser is a handwritten recursive-descent parser. Each precedence level has
one function: `parse_assignment`, `parse_logical_or`, `parse_logical_and`,
`parse_equality`, `parse_relational`, `parse_additive`, `parse_multiplicative`,
`parse_unary`, `parse_primary`. Binary levels share `parse_binary_level`, which
loops and so associates to the left. Assignment recurses on its right side and
so associates to the right. An `else` is consumed by the nearest open `if`.

The AST has `AstProgram`, `AstFunction`, `AstBlock`, `AstVarDecl`, `AstStmt`
and `AstExpr`. Nodes carry source spans. Parentheses are kept as
`AST_EXPR_GROUP`. Semantic analysis later fills `semantic_type`,
`is_modifiable_lvalue` and `resolved_symbol` in each expression.

Limits on functions, parameters, locals per block and nesting are checked here
(`parser.h`).

## 4. Scopes and semantic checks

Code: `src/semantic/semantic.c` (`semantic_analyze`), symbol dump in
`src/semantic/semantic_dump.c`.

- Functions are processed in source order. A function is registered before its
  body is analysed, which allows direct recursion; a prototype allows mutual
  recursion.
- Each definition opens one scope for its parameters and the top level of its
  body. Each nested block and each `for` statement opens a child scope, so inner
  shadowing is allowed and redeclaration in one scope is not.
- Name lookup walks from the current scope to its parents.
- Checks: undeclared names, duplicates, prototype/definition compatibility,
  declared but undefined functions, the exact `int main(void)`, assignment to a
  non-lvalue, use of a `void` result, call targets and argument counts,
  `break`/`continue` only inside loops, return forms, and the final top-level
  `return` of every `int` function.

Diagnostics are collected, so several semantic errors can be reported at once.

## 5. Student IR

Code: `src/ir/ir.h`, `src/ir/ir.c`. Inspect it with `--dump-ir`.

The IR is a linear three-address code, one instruction list per function. It
differs from the AST (no nesting, explicit labels and jumps) and from LLVM IR
(its own instructions, no types on instructions, no `alloca`, no `icmp`).

Each function has a name, return type, variables (`v0`, `v1`, ... with kind
parameter, local or compiler temporary), parameter IDs and instructions.
Operands are constants or temporaries `tN`. Labels are `LN`.

| Instruction | Meaning |
|---|---|
| `tN = CONST k` | integer constant |
| `tN = LOAD vN` | read a variable |
| `STORE vN, x` | write a variable |
| `tN = UNARY op x` | plus, minus, logical not |
| `tN = BINARY op x, y` | ADD SUB MUL DIV REM and six comparisons |
| `tN = BOOL_NORMALIZE x` | 0 if x is 0, otherwise 1 |
| `tN = CALL f(args)` | direct call; no result for `void` |
| `LABEL LN` | jump target |
| `JUMP LN` | unconditional jump |
| `BRANCH x ? LT : LF` | go to LT if x is nonzero, else LF |
| `RETURN [x]` | leave the function |

Lowering rules:

- Operands and call arguments are lowered left to right, so their instructions
  appear in evaluation order. Assignment lowers the right side, then stores.
- `&&` and `||` (`ir_lower_logical_expression`) branch on the left value. The
  short path stores 0 or 1; the other path evaluates the right side and stores
  its normalised value. Both join and load a temporary variable.
- Loops and `if` become labels, branches and jumps. A loop context records the
  `break` and `continue` targets; in a `for`, `continue` goes to the update.

`ir_validate_program` checks variable IDs, temporary definitions, labels, jump
targets and return forms before the backend runs.

## 6. Lowering to LLVM IR

Code: `src/backend/backend.c` (`backend_emit_llvm`). Inspect it with
`--emit-backend-ir`.

- Every value is `i32`. Each variable gets one `alloca i32`; parameters are
  stored into their slots at entry, and `LOAD`/`STORE` become `load`/`store`.
- Arithmetic uses `add`, `sub`, `mul`, `sdiv`, `srem`.
- A comparison becomes `icmp` (signed) followed by `zext i1` to `i32`.
  Logical not and normalisation use the same pattern.
- A `BRANCH` compares its operand with 0 to get an `i1`, then uses `br`.
- `main` is exported. Other functions are `internal`, so user names cannot
  clash with system symbols.
- Code following a terminator is placed in an unreachable block so that every
  LLVM basic block stays well formed.

## 7. Native backend integration

Code: `run_llc` and `compile_assembly` in `src/main/main.c`.

    llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm input.ll -o output.s

`llc` is started with `fork` and `execvp` and an argument array, never through a
shell. The assembly is written to a temporary file beside the destination and
renamed over it only after `llc` succeeds. On failure the temporaries are
removed and an existing `.s` file is left unchanged. The compiler does not run
the assembler or linker; the user runs `gcc` on the `.s` and `.o` files.

## 8. Error strategy

- Source diagnostics have the form `file:line:column: error[CATEGORY]: message`.
- The parser skips to the next top-level construct after an error
  (`synchronize`) and reports at most 10 errors.
- No later stage runs after a failed stage, so invalid source cannot produce
  assembly.
- Exit status: 0 success, 1 source/file/backend failure, 2 bad command line.

## 9. Major decisions

| Decision | Reason |
|---|---|
| Handwritten lexer and parser | direct control of diagnostics and recovery |
| Variables in `alloca` slots, no SSA phi construction | simpler and correct lowering |
| Separate IR validation pass | catches lowering mistakes before LLVM |
| Temporary file plus rename | an existing output survives failures |
| `internal` linkage except `main` | avoids symbol clashes at link time |

## 10. Testing and reproducibility

    make clean
    make
    make test
    make evidence

`make evidence` records commands, versions, exit statuses and stage outputs in
`docs/evidence/` and regenerates `docs/requirements/traceability.md`. Test
layers are described in `docs/testing/test-plan.md`. Results are in
`docs/evidence/acceptance.test_results.txt`. Rows marked Partial or Pending in
the traceability matrix are not verified.

## 11. Tools and assistance

Tool versions, sources, licenses and the AI assistance disclosure are in
`docs/dependencies-and-licenses.md`. AI assistance covered explanations,
planning, review, debugging, code changes, tests, tools and documentation,
including this report.
