#include "lexer.h"
#include "parser.h"
#include "semantic.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int passed = 0;
static int failed = 0;

static bool analyze_source(
    const char *source,
    SemanticResult *semantic,
    AstProgram *program,
    Lexer *lexer,
    TokenList *tokens,
    Parser *parser
) {
    lexer_init(lexer, source, "semantic_test.cm");

    if (!lexer_scan_tokens(lexer, tokens)) {
        return false;
    }

    parser_init(parser, tokens, "semantic_test.cm");

    if (!parser_parse(parser, program)) {
        return false;
    }

    return semantic_analyze(program, semantic);
}

static void cleanup(
    SemanticResult *semantic,
    AstProgram *program,
    Lexer *lexer,
    TokenList *tokens,
    Parser *parser
) {
    semantic_result_free(semantic);
    ast_program_free(program);
    parser_free(parser);
    token_list_free(tokens);
    lexer_free(lexer);
}

static void run_test(
    const char *name,
    const char *source,
    bool expected_success
) {
    SemanticResult semantic = {0};
    AstProgram program = {0};
    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};

    bool success = analyze_source(
        source,
        &semantic,
        &program,
        &lexer,
        &tokens,
        &parser
    );

    bool result_matches = success == expected_success;

    if (result_matches) {
        printf("[PASS] %s\n", name);
        passed++;
    } else {
        printf("[FAIL] %s\n", name);

        if (parser.error_message != NULL) {
            printf("       Parser: %s\n", parser.error_message);
        }

        for (size_t i = 0; i < semantic.diagnostic_count; i++) {
            printf(
                "       %s: %s\n",
                semantic_diagnostic_code_name(
                    semantic.diagnostics[i].code
                ),
                semantic.diagnostics[i].message
            );
        }

        failed++;
    }

    cleanup(
        &semantic,
        &program,
        &lexer,
        &tokens,
        &parser
    );
}

static void test_incompatible_definition_remains_undefined(void) {
    const char *source =
        "int helper(int x);"
        "void helper(int x) { return; }"
        "int main(void) { return 0; }";

    SemanticResult semantic = {0};
    AstProgram program = {0};
    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};

    (void)analyze_source(
        source,
        &semantic,
        &program,
        &lexer,
        &tokens,
        &parser
    );

    bool found_conflict = false;
    bool found_undefined = false;

    for (size_t i = 0; i < semantic.diagnostic_count; i++) {
        const char *message = semantic.diagnostics[i].message;

        if (strstr(message, "conflicting declaration") != NULL) {
            found_conflict = true;
        }

        if (strstr(message, "declared but never defined") != NULL) {
            found_undefined = true;
        }
    }

    if (found_conflict && found_undefined) {
        printf("[PASS] Incompatible definition remains undefined\n");
        passed++;
    } else {
        printf("[FAIL] Incompatible definition remains undefined\n");
        printf("       Conflict diagnostic: %s\n",
               found_conflict ? "found" : "missing");
        printf("       Undefined diagnostic: %s\n",
               found_undefined ? "found" : "missing");
        failed++;
    }

    cleanup(&semantic, &program, &lexer, &tokens, &parser);
}

int main(void) {
    puts("================================");
    puts(" Semantic Analysis Tests");
    puts("================================");
    puts("");

    run_test(
        "Valid minimal main",
        "int main(void) { return 0; }",
        true
    );

    run_test(
        "Valid local variable",
        "int main(void) { int x = 5; return x; }",
        true
    );

    run_test(
        "Valid nested shadowing",
        "int main(void) {"
        " int x = 1;"
        " { int x = 2; x = x + 1; }"
        " return x;"
        "}",
        true
    );

    run_test(
        "Valid variable resolution",
        "int main(void) {"
        " int x = 1;"
        " int y = x + 2;"
        " return y;"
        "}",
        true
    );

    run_test(
        "Valid for declaration scope",
        "int main(void) {"
        " int sum = 0;"
        " for (int i = 0; i < 3; i = i + 1) {"
        "   sum = sum + i;"
        " }"
        " return sum;"
        "}",
        true
    );

    run_test(
        "Valid while and break",
        "int main(void) {"
        " int x = 3;"
        " while (x > 0) {"
        "   x = x - 1;"
        "   if (x == 1) break;"
        " }"
        " return x;"
        "}",
        true
    );

    run_test(
        "Valid continue inside loop",
        "int main(void) {"
        " int x = 0;"
        " while (x < 3) {"
        "   x = x + 1;"
        "   continue;"
        " }"
        " return x;"
        "}",
        true
    );

    run_test(
        "Valid function prototype and call",
        "int add(int a, int b);"
        "int main(void) { return add(2, 3); }"
        "int add(int a, int b) { return a + b; }",
        true
    );

    run_test(
        "Valid recursive function",
        "int factorial(int n) {"
        " if (n <= 1) return 1;"
        " return n * factorial(n - 1);"
        "}"
        "int main(void) { return factorial(5); }",
        true
    );

    run_test(
        "Valid void function call as statement",
        "void noop(void);"
        "int main(void) { noop(); return 0; }"
        "void noop(void) { return; }",
        true
    );

    run_test(
        "Reject undeclared variable",
        "int main(void) { return missing; }",
        false
    );

    run_test(
        "Reject duplicate local declaration",
        "int main(void) {"
        " int x = 1;"
        " int x = 2;"
        " return x;"
        "}",
        false
    );

    run_test(
        "Reject variable outside for scope",
        "int main(void) {"
        " for (int i = 0; i < 2; i = i + 1) { }"
        " return i;"
        "}",
        false
    );

    run_test(
        "Reject assignment to integer literal",
        "int main(void) { 5 = 10; return 0; }",
        false
    );

    run_test(
        "Reject void call used as value",
        "void noop(void) { return; }"
        "int main(void) { int x = noop(); return x; }",
        false
    );

    run_test(
        "Reject undeclared function",
        "int main(void) { return unknown(); }",
        false
    );

    run_test(
        "Reject call with wrong argument count",
        "int add(int a, int b);"
        "int main(void) { return add(1); }"
        "int add(int a, int b) { return a + b; }",
        false
    );

    run_test(
        "Reject call before declaration",
        "int main(void) { return helper(); }"
        "int helper(void) { return 1; }",
        false
    );

    run_test(
        "Reject break outside loop",
        "int main(void) { break; return 0; }",
        false
    );

    run_test(
        "Reject continue outside loop",
        "int main(void) { continue; return 0; }",
        false
    );

    run_test(
        "Reject int function without final return",
        "int main(void) { int x = 1; }",
        false
    );

    run_test(
        "Reject void return value",
        "void helper(void) { return 1; }"
        "int main(void) { return 0; }",
        false
    );

    run_test(
        "Reject int function empty return",
        "int main(void) { return; }",
        false
    );

    run_test(
        "Reject declared function without definition",
        "int helper(void);"
        "int main(void) { return 0; }",
        false
    );

    run_test(
        "Reject incompatible function declaration",
        "int helper(int x);"
        "void helper(int x);"
        "int main(void) { return 0; }"
        "int helper(int x) { return x; }",
        false
    );


    run_test(
        "Valid prototype and definition with different parameter names",
        "int add(int first, int second);"
        "int add(int left, int right) { return left + right; }"
        "int main(void) { return add(2, 3); }",
        true
    );

    run_test(
        "Valid mutual recursion with prior prototypes",
        "int even(int n);"
        "int odd(int n);"
        "int even(int n) { if (n == 0) return 1; return odd(n - 1); }"
        "int odd(int n) { if (n == 0) return 0; return even(n - 1); }"
        "int main(void) { return even(4); }",
        true
    );

    run_test(
        "Valid parameter shadowing in nested block",
        "int helper(int x) { { int x = 5; x = x + 1; } return x; }"
        "int main(void) { return helper(3); }",
        true
    );

    run_test(
        "Valid grouped identifier assignment",
        "int main(void) { int x = 1; (x) = 5; return x; }",
        true
    );

    run_test(
        "Valid break and continue in nested loops",
        "int main(void) {"
        " int x = 0;"
        " while (x < 3) {"
        "   int y = 0;"
        "   while (y < 2) { y = y + 1; continue; }"
        "   x = x + 1;"
        "   break;"
        " }"
        " return x;"
        "}",
        true
    );

    run_test(
        "Reject duplicate parameter names",
        "int helper(int x, int x) { return x; }"
        "int main(void) { return 0; }",
        false
    );

    run_test(
        "Reject local declaration duplicating parameter",
        "int helper(int x) { int x = 2; return x; }"
        "int main(void) { return 0; }",
        false
    );

    run_test(
        "Reject void call as while condition",
        "void noop(void) { return; }"
        "int main(void) { while (noop()) { } return 0; }",
        false
    );

    run_test(
        "Reject void call as function argument",
        "void noop(void) { return; }"
        "int take(int x) { return x; }"
        "int main(void) { return take(noop()); }",
        false
    );

    run_test(
        "Reject void call as assignment value",
        "void noop(void) { return; }"
        "int main(void) { int x = 0; x = noop(); return x; }",
        false
    );

    run_test(
        "Reject nested block return as final top-level return",
        "int main(void) { { return 0; } }",
        false
    );

    run_test(
        "Reject main with parameters",
        "int main(int x) { return x; }",
        false
    );

    run_test(
        "Reject duplicate function definition",
        "int helper(void) { return 1; }"
        "int helper(void) { return 2; }"
        "int main(void) { return 0; }",
        false
    );

    run_test(
        "Reject function declaration parameter count mismatch",
        "int helper(int x);"
        "int helper(int x, int y);"
        "int helper(int x) { return x; }"
        "int main(void) { return helper(1); }",
        false
    );

    run_test(
        "Reject void main return type",
        "void main(void) { return; }",
        false
    );

    run_test(
        "Reject void call as int return expression",
        "void noop(void) { return; }"
        "int main(void) { return noop(); }",
        false
    );

    test_incompatible_definition_remains_undefined();

    puts("");
    puts("================================");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);
    puts("================================");

    return failed == 0 ? 0 : 1;
}
