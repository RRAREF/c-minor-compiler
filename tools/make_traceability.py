#!/usr/bin/env python3
"""Fill docs/requirements/traceability.md from the results of this machine.

Called by tools/make_evidence.sh with the exit status of `make test`.
A row backed by automated tests or generated evidence becomes Verified only
when that run passed. Inspection rows become Verified only when you record the
inspection in docs/requirements/inspections.txt. Nothing is assumed.
"""
import collections
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TABLE = ROOT / "docs/requirements/traceability.md"
EVIDENCE = ROOT / "docs/evidence"

# ID: (kind, expected result, test or inspection)
# kind: A automated, E generated evidence, I inspection, S student action
CHECKS = {
    'CM-SCP-001': ('I', 'accept valid, reject invalid programs',
        'all suites, and review of the grammar against Appendix A'),
    'CM-SCP-002': ('S', 'own lexer, parser, semantics, IR, lowering',
        'inspection: src/'),
    'CM-SCP-003': ('A', 'one .cm/.c file, no preprocessing',
        'acceptance: command-line cases; acceptance negative: include_directive, line_splicing'),
    'CM-SCP-004': ('A', '.s output; assemble, link, run',
        'acceptance positive: all'),
    'CM-SCP-005': ('I', 'C Minor profile, not ISO C',
        'docs/user-guide.md'),
    'CM-SCP-006': ('E', 'source-to-executable trace',
        'make evidence (examples/acceptance.cm)'),
    'CM-SCP-007': ('I', 'approved public dependencies only',
        'docs/dependencies-and-licenses.md'),
    'CM-EXT-001': ('I', 'approved implementation language (C)',
        'inspection: src/'),
    'CM-EXT-002': ('S', 'student scanner and grammar',
        'inspection: src/lexer, src/parser'),
    'CM-EXT-003': ('S', 'no external frontend or translator',
        'inspection: Makefile, src/'),
    'CM-EXT-004': ('E', 'one backend; version documented',
        '--capabilities; docs/evidence/acceptance.versions.txt'),
    'CM-EXT-005': ('I', 'backend does not replace source semantics',
        'inspection: src/ir'),
    'CM-EXT-006': ('I', 'GCC sees only .s and .o',
        'acceptance: run_tests.sh build commands'),
    'CM-EXT-007': ('A', 'no preprocessing of C Minor',
        'acceptance negative: directive cases'),
    'CM-EXT-008': ('E', 'reproducible build and test procedures',
        'Makefile; docs/evidence/acceptance.commands.txt'),
    'CM-EXT-009': ('S', 'disclosure and ownership',
        'disclosure document; walkthrough'),
    'CM-EXT-010': ('A', 'no runtime library',
        'acceptance positive: all link without extra libraries'),
    'CM-LANG-001': ('A', 'int values; void only as return/empty list',
        'unit: tests/parser; acceptance negative: float_type, void_value'),
    'CM-LANG-002': ('A', 'one int main(void); all functions defined',
        'acceptance negative: missing_main, undefined_function, main_with_parameter, global_variable'),
    'CM-LANG-003': ('A', '0-6 parameters; declare before call; recursion',
        'acceptance positive: six_parameters, mutual_recursion; acceptance negative: call_before_declaration'),
    'CM-LANG-004': ('A', 'scalar locals, one name, shadowing',
        'acceptance positive: shadow_in_loop, for_scope; acceptance negative: two_declarators, duplicate_local'),
    'CM-LANG-005': ('A', 'exit status is the only output',
        'acceptance positive: all compare exit status'),
    'CM-LANG-006': ('A', 'exclusions and limits in --capabilities',
        'acceptance: --capabilities'),
    'CM-LEX-001': ('A', 'identifiers, keywords, locations',
        'unit: tests/lexer keyword and position tests'),
    'CM-LEX-002': ('A', 'integer literal forms and range',
        'unit: tests/lexer integer tests; acceptance negative: hex_literal, leading_zero, literal_range'),
    'CM-LEX-003': ('A', 'whitespace and comments',
        'acceptance positive: crlf_and_whitespace, comment_at_eof; acceptance negative: unterminated_comment, comment_splits_token'),
    'CM-LEX-004': ('A', 'longest match; unsupported operators',
        'unit: tests/lexer operator tests; acceptance negative: increment, compound_assign, shift, ternary'),
    'CM-LEX-005': ('A', 'directive positions',
        'acceptance negative: include_directive, digraph_directive, hash_mid_line; acceptance positive: hash_in_comments'),
    'CM-LEX-006': ('A', 'line splicing, CRLF, non-ASCII',
        'unit: tests/lexer newline tests; acceptance negative: line_splicing, non_ascii'),
    'CM-LEX-007': ('A', 'controlled errors, nothing dropped',
        'acceptance negative: string_literal, char_literal; acceptance: NUL byte; robustness'),
    'CM-SYN-001': ('A', 'all Appendix A productions and precedence',
        'unit: tests/parser; acceptance positive: precedence_assoc'),
    'CM-SYN-002': ('A', 'inspectable AST',
        'unit: tests/parser integration; --dump-ast'),
    'CM-SYN-003': ('A', 'source spans; stable AST dump',
        'unit: tests/parser span test; acceptance: --dump-ast deterministic'),
    'CM-SYN-004': ('A', 'declaration placement; dangling else',
        'acceptance negative: bare_declaration_body; acceptance positive: dangling_else'),
    'CM-SYN-005': ('A', 'recovery; never accept invalid input',
        'acceptance: parser reports independent errors; negative cases'),
    'CM-SEM-001': ('A', 'scopes and name resolution',
        'unit: tests/semantic; acceptance positive: for_scope'),
    'CM-SEM-002': ('A', 'declaration rules and prototypes',
        'acceptance negative: duplicate_local, parameter_redeclared, duplicate_prototype_param, conflicting_prototype, duplicate_definition'),
    'CM-SEM-003': ('A', 'expression annotation; lvalues; void values',
        'unit: tests/semantic expression test; acceptance negative: assign_to_literal, void_value'),
    'CM-SEM-004': ('A', 'calls, jumps, returns, main',
        'acceptance negative: argument_count, call_variable, break_outside_loop, missing_final_return'),
    'CM-SEM-005': ('A', 'no .s from invalid source',
        'acceptance negative: all check that no output exists'),
    'CM-SEM-006': ('A', '--dump-symbols',
        'unit: tests/semantic dump test; acceptance: --dump-symbols deterministic'),
    'CM-SEM-007': ('I', 'no proof of undefined behaviour required',
        'test programs avoid undefined behaviour'),
    'CM-EXP-001': ('A', 'all expression forms',
        'acceptance positive: arithmetic, unary, comparisons, nested_calls'),
    'CM-EXP-002': ('A', 'precedence and associativity',
        'acceptance positive: precedence_assoc, assignment_chain; acceptance negative: assign_to_expression'),
    'CM-EXP-003': ('A', 'comparison and logical results 0/1',
        'acceptance positive: comparisons, logical_values'),
    'CM-EXP-004': ('A', 'truncating division and remainder',
        'acceptance positive: negative_division'),
    'CM-EXP-005': ('A', 'short circuit',
        'acceptance positive: srs_b3_loops, short_circuit_calls'),
    'CM-EXP-006': ('A', 'left-to-right evaluation',
        'acceptance positive: eval_order_binary, eval_order_arguments'),
    'CM-EXP-007': ('A', 'order preserved through IR',
        'acceptance positive: eval_order_*, nested_calls'),
    'CM-EXP-008': ('A', 'signed 32-bit; i1 tests, i32 results',
        'acceptance positive: int_limits; inspection: src/backend'),
    'CM-STM-001': ('A', 'all statement kinds',
        'acceptance positive: empty_statements, if_else_chain, srs_b3_loops'),
    'CM-STM-002': ('A', 'for clauses and scope',
        'acceptance positive: for_empty_clauses, for_scope; acceptance negative: for_variable_after_loop'),
    'CM-STM-003': ('A', 'break and continue targets',
        'acceptance positive: while_break_continue, nested_loops; acceptance negative: continue_outside_loop'),
    'CM-STM-004': ('A', 'int/void functions, early return, recursion',
        'acceptance positive: void_function, early_return_in_loop, mutual_recursion'),
    'CM-STM-005': ('A', 'return forms',
        'acceptance negative: empty_return_in_int, value_return_in_void'),
    'CM-STM-006': ('A', 'final top-level return',
        'acceptance negative: missing_final_return; acceptance positive: both_branches_return'),
    'CM-IR-001': ('I', 'documented, separate IR',
        'docs/developer-report.md; src/ir'),
    'CM-IR-002': ('I', 'IR covers required constructs',
        '--dump-ir; inspection: src/ir/ir.h'),
    'CM-IR-003': ('A', 'explicit control flow',
        'acceptance positive: loop, branch, short-circuit programs'),
    'CM-IR-004': ('A', 'deterministic, distinct --dump-ir',
        'acceptance: --dump-ir deterministic'),
    'CM-CG-001': ('A', 'student lowering to valid LLVM IR',
        'acceptance: emitted .ll is valid for llc'),
    'CM-CG-002': ('A', 'variables, branches, calls, returns',
        'acceptance positive: all'),
    'CM-CG-003': ('I', 'i32/i1 rules',
        'inspection: src/backend/backend.c'),
    'CM-CG-004': ('A', 'backend .s, then assemble and link',
        'acceptance positive: all'),
    'CM-CG-005': ('A', 'backend reported and selectable',
        'acceptance: --backend=llvm, --backend=qbe rejected, --capabilities'),
    'CM-CG-006': ('I', 'llc baseline flags',
        'inspection: run_llc in src/main/main.c'),
    'CM-CG-007': ('A', 'backend failure; atomic output',
        'acceptance: missing backend, .s preserved, no temporary files'),
    'CM-CG-008': ('A', 'ordinary startup; main exported',
        'acceptance positive: all'),
    'CM-CG-009': ('S', 'own lowering helpers',
        'inspection: src/backend'),
    'CM-CLI-001': ('A', 'cminorcc; one input; default output',
        'acceptance: default output, .c input'),
    'CM-CLI-002': ('A', 'required options',
        'acceptance: dump, check, information options'),
    'CM-CLI-003': ('A', 'dumps to stdout; exclusivity',
        'acceptance: dumps create no .s; bad command lines'),
    'CM-CLI-004': ('A', '--capabilities contents',
        'acceptance: capabilities shows llc version'),
    'CM-CLI-005': ('A', 'exit codes and streams',
        'acceptance: status checks 0/1/2'),
    'CM-DIA-001': ('A', 'category, severity, location; tool details',
        'acceptance negative: all; acceptance: backend exit status reported'),
    'CM-DIA-002': ('A', 'required categories',
        'acceptance negative: expected.txt'),
    'CM-DIA-003': ('A', 'no preprocessing of any directive',
        'acceptance negative: directive cases'),
    'CM-DIA-004': ('I', 'no cascades, crash or hang',
        'robustness; acceptance: file and backend failures'),
    'CM-NFR-001': ('I', 'offline build and test on Linux x86-64',
        'make test without network'),
    'CM-NFR-002': ('A', 'all minima; LIMIT_ERROR beyond',
        'unit: tests/parser limits; acceptance positive: nesting_16, locals_64, functions_32, long_line_2048; acceptance negative: limit_*'),
    'CM-NFR-003': ('A', 'no crash on malformed input',
        'robustness: 300 inputs, 5 s timeout, sanitizers'),
    'CM-NFR-004': ('A', 'reproducible outputs',
        'acceptance: deterministic dumps and assembly'),
    'CM-NFR-005': ('A', 'no shell interpolation',
        'acceptance: file name is never run by a shell'),
    'CM-VER-001': ('E', 'traceability record',
        'docs/requirements/traceability.md; docs/evidence/'),
    'CM-VER-002': ('A', 'at least 50 distinct cases',
        'tests/acceptance (39 positive, 54 negative) and unit tests'),
    'CM-VER-003': ('A', 'execution tests through whole pipeline',
        'acceptance positive: all'),
    'CM-VER-004': ('E', 'recorded commands, versions, statuses',
        'docs/evidence/'),
    'CM-VER-005': ('I', 'no undefined behaviour; negative locations',
        'inspection of tests; expected.txt'),
    'CM-VER-006': ('S', 'acceptance: clean build, tests, walkthrough',
        'make clean && make test; walkthrough'),
    'CM-DEL-001': ('I', 'source, command, dependencies, tests',
        'repository'),
    'CM-DEL-002': ('I', 'user guide',
        'docs/user-guide.md'),
    'CM-DEL-003': ('I', 'developer report',
        'docs/developer-report.md'),
    'CM-DEL-004': ('E', 'output evidence',
        'make evidence'),
    'CM-DEL-005': ('S', 'results, ledger, licenses, assistance',
        'this ledger; disclosure document'),
    'CM-DEL-006': ('I', 'self-contained submission',
        'fresh clone builds and tests'),
    'CM-CHG-001': ('I', 'baseline unchanged',
        'no baseline change made'),
    'CM-CHG-002': ('I', 'optional features identified',
        '--capabilities: none'),
    'CM-CHG-003': ('A', 'regression test per fixed defect',
        'tests/regression; acceptance negative: array, pointer, duplicate_prototype_param, call_variable; acceptance: NUL byte; acceptance positive: nesting_16'),
}


def read(path):
    return path.read_text(errors="replace") if path.exists() else ""


def main():
    results = read(EVIDENCE / "acceptance.test_results.txt")
    passed = (
        len(sys.argv) > 1 and sys.argv[1] == "0"
        and re.search(r"Acceptance: \d+ passed, 0 failed", results)
        and re.search(r"Regression: \d+ passed, 0 failed", results)
    )
    skipped = "SKIP:" in results
    commands = read(EVIDENCE / "acceptance.commands.txt")
    # Every recorded command succeeds except the intended failure (exit 1).
    statuses = re.findall(r"^exit=(\d+)$", commands, re.M)
    evidence = bool(passed and statuses[-1:] == ["1"]
                    and statuses[:-1] and set(statuses[:-1]) == {"0"})

    inspected = {}
    for line in read(ROOT / "docs/requirements/inspections.txt").splitlines():
        parts = [p.strip() for p in line.split("|")]
        if not line.startswith("#") and len(parts) == 3 and all(parts):
            inspected[parts[0]] = (parts[1], parts[2])

    rows = []
    for line in TABLE.read_text().splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) == 8 and cells[0] not in ("Requirement ID",) \
                and not set(cells[0]) <= {"-"}:
            rows.append(cells[:3])

    key_of = {r[0] if r[0].startswith("CM-") else "CM-" + r[0]: r for r in rows}
    if set(key_of) != set(CHECKS):
        sys.exit("requirement IDs differ: %s" % (set(key_of) ^ set(CHECKS)))

    counts = collections.Counter()
    table = []
    for key, first in key_of.items():
        kind, expected, test = CHECKS[key]
        if kind == "A":
            ok, observed = passed, "make test passed" if passed else "not passed"
            proof = "docs/evidence/acceptance.test_results.txt"
        elif kind == "E":
            ok, observed = evidence, ("evidence generated, expected statuses"
                                      if evidence else "evidence incomplete")
            proof = "docs/evidence/"
        else:
            ok, observed = False, ("awaiting inspection" if kind == "I"
                                   else "awaiting student action")
            proof = "-"
        status = "Verified" if ok else "Pending" if kind == "S" else "Partial"
        if key in inspected and passed and kind in "IS":
            date, note = inspected[key]
            observed, proof, status = note, "inspected " + date, "Verified"
        counts[status] += 1
        table.append("| " + " | ".join(
            first + [test, expected, observed, proof, status]) + " |")

    lines = [
        "# SRS Requirement Traceability Matrix",
        "",
        "Generated by `make evidence`; do not edit the table by hand.",
        "Source of truth: C Minor Compiler SRS 1.0 (9 October 2026).",
        "All %d COMPULSORY requirement IDs appear once." % len(table),
        "Tool versions: `docs/evidence/acceptance.versions.txt`.",
        "",
        "To close an inspection row, check it yourself and add a line to",
        "`docs/requirements/inspections.txt`.",
        "",
        "## Status summary",
        "",
    ]
    lines += ["- %s: %d" % (s, counts[s])
              for s in ("Verified", "Partial", "Pending")]
    if skipped:
        lines.append("- Note: at least one test was skipped; see test results.")
    lines += [
        "",
        "## Requirement records",
        "",
        "| Requirement ID | SRS reference / subject | Implementation | "
        "Test or inspection | Expected result | Observed result | Evidence | "
        "Status |",
        "|" + "---|" * 8,
    ]
    TABLE.write_text("\n".join(lines + table) + "\n")
    print("traceability: " + ", ".join(
        "%s %d" % (s, counts[s]) for s in ("Verified", "Partial", "Pending")))


if __name__ == "__main__":
    main()
