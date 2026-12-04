#include "lexer.h"
#include "parser.h"
#include "semantic.h"

#include <stdio.h>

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

int main(void) {
    const char *source =
        "void noop(void) {}\n"
        "int main(void) {\n"
        "    int x = 1;\n"
        "    int grouped = (x);\n"
        "    int unary = -x;\n"
        "    int binary = x + 1;\n"
        "    x = grouped;\n"
        "    noop();\n"
        "    return x;\n"
        "}\n";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};
    SemanticResult semantic = {0};

    lexer_init(&lexer, source, "semantic_expression_test.cm");

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Expression test source passes lexer");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "semantic_expression_test.cm");
        parsed = parser_parse(&parser, &program);
    }

    CHECK(parsed, "Expression test source passes parser");

    bool analyzed = false;

    if (parsed) {
        analyzed = semantic_analyze(&program, &semantic);
    }

    CHECK(analyzed, "Expression test source passes semantic analysis");

    if (analyzed) {
        AstFunction *noop = program.functions[0];
        AstFunction *main_function = program.functions[1];

        AstVarDecl *x = main_function->body->items[0].as.declaration;
        AstVarDecl *grouped = main_function->body->items[1].as.declaration;
        AstVarDecl *unary = main_function->body->items[2].as.declaration;
        AstVarDecl *binary = main_function->body->items[3].as.declaration;

        AstExpr *integer = x->initializer;
        AstExpr *group = grouped->initializer;
        AstExpr *unary_expression = unary->initializer;
        AstExpr *binary_expression = binary->initializer;

        AstExpr *assignment =
            main_function->body->items[4].as.statement->as.expression;

        AstExpr *void_call =
            main_function->body->items[5].as.statement->as.expression;

        CHECK(
            integer != NULL &&
            integer->kind == AST_EXPR_INTEGER &&
            integer->semantic_type == AST_EXPR_TYPE_INT &&
            !integer->is_modifiable_lvalue &&
            integer->resolved_symbol == NULL,
            "Integer literal has int type and is not an lvalue"
        );

        CHECK(
            group != NULL &&
            group->kind == AST_EXPR_GROUP &&
            group->semantic_type == AST_EXPR_TYPE_INT &&
            group->is_modifiable_lvalue &&
            group->resolved_symbol == x->symbol,
            "Grouped identifier preserves int lvalue and symbol"
        );

        CHECK(
            unary_expression != NULL &&
            unary_expression->kind == AST_EXPR_UNARY &&
            unary_expression->semantic_type == AST_EXPR_TYPE_INT &&
            !unary_expression->is_modifiable_lvalue &&
            unary_expression->resolved_symbol == NULL,
            "Unary expression has int type and is not an lvalue"
        );

        CHECK(
            binary_expression != NULL &&
            binary_expression->kind == AST_EXPR_BINARY &&
            binary_expression->semantic_type == AST_EXPR_TYPE_INT &&
            !binary_expression->is_modifiable_lvalue &&
            binary_expression->resolved_symbol == NULL,
            "Binary expression has int type and is not an lvalue"
        );

        CHECK(
            assignment != NULL &&
            assignment->kind == AST_EXPR_ASSIGNMENT &&
            assignment->semantic_type == AST_EXPR_TYPE_INT &&
            !assignment->is_modifiable_lvalue &&
            assignment->resolved_symbol == NULL,
            "Assignment expression has int type and is not an lvalue"
        );

        CHECK(
            void_call != NULL &&
            void_call->kind == AST_EXPR_CALL &&
            void_call->resolved_symbol == noop->symbol &&
            void_call->semantic_type == AST_EXPR_TYPE_VOID &&
            !void_call->is_modifiable_lvalue,
            "Void function call has void type and is not an lvalue"
        );
    }

    semantic_result_free(&semantic);
    ast_program_free(&program);
    parser_free(&parser);
    token_list_free(&tokens);
    lexer_free(&lexer);

    puts("");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
