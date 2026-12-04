#include "ast.h"
#include "semantic.h"

#include <stdio.h>
#include <stdlib.h>

static int passed = 0;
static int failed = 0;

#define CHECK(condition, description) \
    do { \
        if (condition) { \
            printf("[PASS] %s\n", description); \
            passed++; \
        } else { \
            printf("[FAIL] %s\n", description); \
            failed++; \
        } \
    } while (0)

static void test_null_function_node(void) {
    AstProgram program = {0};
    SemanticResult semantic = {0};

    program.functions = calloc(1, sizeof(AstFunction *));
    program.function_count = 1;

    bool success = semantic_analyze(&program, &semantic);

    CHECK(
        !success,
        "Null function node causes semantic analysis failure"
    );

    CHECK(
        semantic.diagnostic_count > 0 &&
        semantic.diagnostics[0].code ==
            SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
        "Null function node produces INTERNAL_ERROR"
    );

    semantic_result_free(&semantic);
    ast_program_free(&program);
}

static void test_missing_function_array(void) {
    AstProgram program = {0};
    SemanticResult semantic = {0};

    program.function_count = 1;
    program.functions = NULL;

    bool success = semantic_analyze(&program, &semantic);

    CHECK(
        !success,
        "Missing function array causes semantic analysis failure"
    );

    CHECK(
        semantic.diagnostic_count > 0 &&
        semantic.diagnostics[0].code ==
            SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
        "Missing function array produces INTERNAL_ERROR"
    );

    semantic_result_free(&semantic);
}

static void test_null_function_name(void) {
    AstProgram program = {0};
    SemanticResult semantic = {0};

    program.functions = calloc(1, sizeof(AstFunction *));
    program.functions[0] = calloc(1, sizeof(AstFunction));
    program.function_count = 1;

    bool success = semantic_analyze(&program, &semantic);

    CHECK(
        !success,
        "Function with null name causes semantic analysis failure"
    );

    CHECK(
        semantic.diagnostic_count > 0 &&
        semantic.diagnostics[0].code ==
            SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
        "Function with null name produces INTERNAL_ERROR"
    );

    semantic_result_free(&semantic);
    ast_program_free(&program);
}

int main(void) {
    test_null_function_node();
    test_missing_function_array();
    test_null_function_name();

    printf("\nPassed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
