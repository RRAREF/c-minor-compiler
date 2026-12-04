#include "lexer.h"
#include "parser.h"
#include "semantic.h"

#include <stdio.h>
#include <string.h>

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
        "int helper(int p);\n"
        "int helper(int q) {\n"
        "    int x = q;\n"
        "    { int x = 2; }\n"
        "    return x;\n"
        "}\n"
        "int main(void) {\n"
        "    int y = helper(3);\n"
        "    return y;\n"
        "}\n";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};
    SemanticResult semantic = {0};

    lexer_init(&lexer, source, "semantic_api_test.cm");

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "API test source passes lexer");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "semantic_api_test.cm");
        parsed = parser_parse(&parser, &program);
    }

    CHECK(parsed, "API test source passes parser");

    bool analyzed = false;

    if (parsed) {
        analyzed = semantic_analyze(&program, &semantic);
    }

    CHECK(analyzed, "API test source passes semantic analysis");

    if (analyzed) {
        CHECK(
            semantic_result_symbol_count(&semantic) == 6,
            "Semantic result exposes all six symbols"
        );

        CHECK(
            semantic_result_scope_count(&semantic) == 3,
            "Semantic result exposes all three lexical scopes"
        );

        const SemanticSymbol *helper = NULL;
        const SemanticSymbol *main_function = NULL;

        for (size_t i = 0;
             i < semantic_result_symbol_count(&semantic);
             i++) {
            const SemanticSymbol *symbol =
                semantic_result_symbol_at(&semantic, i);

            if (symbol != NULL &&
                semantic_symbol_kind(symbol) == SEMANTIC_SYMBOL_FUNCTION) {
                const char *name = semantic_symbol_name(symbol);

                if (name != NULL && strcmp(name, "helper") == 0) {
                    helper = symbol;
                }

                if (name != NULL && strcmp(name, "main") == 0) {
                    main_function = symbol;
                }
            }
        }

        CHECK(helper != NULL, "Function symbol helper is discoverable");
        CHECK(main_function != NULL, "Function symbol main is discoverable");

        CHECK(
            semantic_symbol_kind_name(SEMANTIC_SYMBOL_FUNCTION) != NULL &&
            strcmp(
                semantic_symbol_kind_name(SEMANTIC_SYMBOL_FUNCTION),
                "FUNCTION"
            ) == 0,
            "Function symbol kind has a stable name"
        );

        CHECK(
            helper != NULL &&
            semantic_symbol_parameter_count(helper) == 1,
            "Function signature exposes its parameter count"
        );

        AstType parameter_type = AST_TYPE_VOID;

        CHECK(
            helper != NULL &&
            semantic_symbol_parameter_type(helper, 0, &parameter_type) &&
            parameter_type == AST_TYPE_INT,
            "Function signature exposes parameter type"
        );

        CHECK(
            helper != NULL && semantic_symbol_is_defined(helper),
            "Function definition status is exposed"
        );

        CHECK(
            main_function != NULL &&
            semantic_symbol_parameter_count(main_function) == 0 &&
            semantic_symbol_is_defined(main_function),
            "Main signature and definition status are exposed"
        );

        CHECK(
            program.function_count == 3 &&
            program.functions[0]->symbol == helper &&
            program.functions[1]->symbol == helper,
            "Prototype and definition reference the same function symbol"
        );

        const SemanticScope *helper_scope =
            semantic_result_scope_at(&semantic, 0);

        const SemanticScope *nested_scope =
            semantic_result_scope_at(&semantic, 1);

        const SemanticScope *main_scope =
            semantic_result_scope_at(&semantic, 2);

        CHECK(
            helper_scope != NULL &&
            semantic_scope_depth(helper_scope) == 0 &&
            semantic_scope_parent(helper_scope) == NULL,
            "Function scope is a root lexical scope"
        );

        CHECK(
            nested_scope != NULL &&
            semantic_scope_parent(nested_scope) == helper_scope &&
            semantic_scope_depth(nested_scope) == 1,
            "Nested block exposes its parent and depth"
        );

        CHECK(
            main_scope != NULL &&
            semantic_scope_parent(main_scope) == NULL &&
            semantic_scope_depth(main_scope) == 0,
            "Main has an independent function scope"
        );

        CHECK(
            helper_scope != NULL &&
            semantic_scope_symbol_count(helper_scope) == 2,
            "Function scope exposes parameter and local symbols"
        );

        CHECK(
            nested_scope != NULL &&
            semantic_scope_symbol_count(nested_scope) == 1,
            "Nested scope exposes its local symbol"
        );

        CHECK(
            main_scope != NULL &&
            semantic_scope_symbol_count(main_scope) == 1,
            "Main scope exposes its local symbol"
        );

        const SemanticSymbol *parameter =
            helper_scope != NULL
                ? semantic_scope_symbol_at(helper_scope, 0)
                : NULL;

        CHECK(
            parameter != NULL &&
            semantic_symbol_kind(parameter) == SEMANTIC_SYMBOL_PARAMETER &&
            strcmp(semantic_symbol_name(parameter), "q") == 0,
            "Parameter symbol exposes its name and kind"
        );

        const SemanticSymbol *nested_variable =
            nested_scope != NULL
                ? semantic_scope_symbol_at(nested_scope, 0)
                : NULL;

        CHECK(
            nested_variable != NULL &&
            semantic_symbol_kind(nested_variable) == SEMANTIC_SYMBOL_VARIABLE &&
            strcmp(semantic_symbol_name(nested_variable), "x") == 0,
            "Nested variable symbol exposes its name and kind"
        );

        AstFunction *helper_definition = program.functions[1];
        AstFunction *main_definition = program.functions[2];

        AstVarDecl *outer_x =
            helper_definition->body->items[0].as.declaration;

        AstStmt *nested_block_statement =
            helper_definition->body->items[1].as.statement;

        AstBlock *nested_block =
            nested_block_statement->kind == AST_STMT_BLOCK
                ? nested_block_statement->as.block
                : NULL;

        AstVarDecl *nested_x =
            nested_block != NULL
                ? nested_block->items[0].as.declaration
                : NULL;

        AstExpr *parameter_use =
            outer_x != NULL ? outer_x->initializer : NULL;

        AstExpr *outer_x_use =
            helper_definition->body->items[2].as.statement
                ->as.return_stmt.expression;

        AstVarDecl *main_y =
            main_definition->body->items[0].as.declaration;

        AstExpr *helper_call =
            main_y != NULL ? main_y->initializer : NULL;

        AstExpr *main_y_use =
            main_definition->body->items[1].as.statement
                ->as.return_stmt.expression;

        CHECK(
            helper_definition->parameters[0].symbol == parameter,
            "AST parameter references its semantic parameter symbol"
        );

        CHECK(
            outer_x != NULL &&
            outer_x->symbol != NULL &&
            strcmp(semantic_symbol_name(outer_x->symbol), "x") == 0 &&
            semantic_symbol_kind(outer_x->symbol) == SEMANTIC_SYMBOL_VARIABLE,
            "AST local declaration references its variable symbol"
        );

        CHECK(
            nested_x != NULL &&
            nested_x->symbol != NULL &&
            nested_x->symbol != outer_x->symbol,
            "Shadowed declaration references a distinct variable symbol"
        );

        CHECK(
            parameter_use != NULL &&
            parameter_use->kind == AST_EXPR_IDENTIFIER &&
            parameter_use->resolved_symbol == parameter,
            "Identifier expression resolves to its parameter declaration"
        );

        CHECK(
            outer_x_use != NULL &&
            outer_x_use->kind == AST_EXPR_IDENTIFIER &&
            outer_x_use->resolved_symbol == outer_x->symbol,
            "Identifier expression resolves to the correct outer variable"
        );

        CHECK(
            helper_call != NULL &&
            helper_call->kind == AST_EXPR_CALL &&
            helper_call->resolved_symbol == helper,
            "Function call expression resolves to its function symbol"
        );

        CHECK(
            main_y != NULL &&
            main_y->symbol != NULL &&
            main_y_use != NULL &&
            main_y_use->resolved_symbol == main_y->symbol,
            "Main variable declaration and identifier use share one symbol"
        );

        CHECK(
            parameter_use != NULL &&
            parameter_use->semantic_type == AST_EXPR_TYPE_INT &&
            parameter_use->is_modifiable_lvalue,
            "Resolved parameter expression is an int lvalue"
        );

        CHECK(
            helper_call != NULL &&
            helper_call->semantic_type == AST_EXPR_TYPE_INT &&
            !helper_call->is_modifiable_lvalue,
            "Integer function call has int type and is not an lvalue"
        );

        size_t helper_index = 999;

        CHECK(
            helper != NULL &&
            semantic_result_find_symbol_index(
                &semantic,
                helper,
                &helper_index
            ) &&
            semantic_result_symbol_at(&semantic, helper_index) == helper,
            "Symbol pointer can be mapped to its result index"
        );

        AstSourceSpan helper_span = semantic_symbol_span(helper);
        AstSourceSpan helper_scope_span =
            semantic_scope_span(helper_scope);

        CHECK(
            helper_span.source_path != NULL &&
            strcmp(helper_span.source_path, "semantic_api_test.cm") == 0 &&
            helper_span.start.line == 1,
            "Function symbol exposes its declaration source location"
        );

        CHECK(
            helper_scope_span.source_path != NULL &&
            strcmp(helper_scope_span.source_path, "semantic_api_test.cm") == 0 &&
            helper_scope_span.start.line == 2,
            "Scope exposes its source location"
        );
    }

    CHECK(
        semantic_result_symbol_at(&semantic, 999) == NULL,
        "Out-of-range symbol index returns NULL"
    );

    CHECK(
        semantic_result_scope_at(&semantic, 999) == NULL,
        "Out-of-range scope index returns NULL"
    );

    CHECK(
        semantic_symbol_name(NULL) == NULL &&
        semantic_symbol_scope(NULL) == NULL,
        "Null symbol inspection is safe"
    );

    CHECK(
        semantic_scope_parent(NULL) == NULL &&
        semantic_scope_symbol_at(NULL, 0) == NULL,
        "Null scope inspection is safe"
    );

    CHECK(
        !semantic_symbol_parameter_type(NULL, 0, NULL),
        "Invalid parameter type inspection is rejected"
    );

    CHECK(
        !semantic_result_find_symbol_index(&semantic, NULL, NULL),
        "Invalid symbol index lookup is rejected"
    );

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
