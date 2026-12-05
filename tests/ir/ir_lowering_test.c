#include "ir.h"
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


static void check_rejected_source(
    const char *source,
    const char *description,
    IrProgram *existing_ir
) {
    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;

    lexer_init(&lexer, source, "ir_negative_test.cm");
    semantic_result_init(&semantic);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);

    if (lexed) {
        parser_init(&parser, &tokens, "ir_negative_test.cm");
    }

    bool parsed = lexed && parser_parse(&parser, &ast);
    bool analyzed = parsed && semantic_analyze(&ast, &semantic);

    CHECK(analyzed, description);

    IrFunction *original_functions = existing_ir->functions;
    char *original_path = existing_ir->source_path;
    size_t original_count = existing_ir->function_count;

    bool injected = false;
    AstStmt *injected_statement = NULL;
    AstStmtKind original_statement_kind = AST_STMT_EMPTY;

    if (analyzed &&
        ast.function_count == 1 &&
        ast.functions[0]->body != NULL &&
        ast.functions[0]->body->item_count > 0 &&
        ast.functions[0]->body->items[0].kind == AST_BLOCK_ITEM_STMT &&
        ast.functions[0]->body->items[0].as.statement != NULL) {
        injected_statement =
            ast.functions[0]->body->items[0].as.statement;
        original_statement_kind = injected_statement->kind;
        injected_statement->kind = (AstStmtKind)999;
        injected = true;
    }

    CHECK(injected,
          "Test injects an unsupported AST statement kind");

    bool lowered = false;

    if (analyzed && injected) {
        lowered = ir_lower_program(&ast, &semantic, existing_ir);
    }

    if (injected_statement != NULL) {
        injected_statement->kind = original_statement_kind;
    }

    CHECK(analyzed && injected && !lowered,
          "Unsupported AST statement is rejected by IR lowering");

    CHECK(existing_ir->functions == original_functions &&
              existing_ir->source_path == original_path &&
              existing_ir->function_count == original_count,
          "Failed lowering preserves existing IR");

    if (existing_ir->function_count > 0) {
        CHECK(strcmp(existing_ir->functions[0].name,
                     "helper") == 0,
              "Existing IR function data remains intact");
    }

    semantic_result_free(&semantic);
    ast_program_free(&ast);

    if (lexed) {
        parser_free(&parser);
    }

    token_list_free(&tokens);
    lexer_free(&lexer);
}


static void check_arithmetic_source(void) {
    const char *source =
        "int main(void) { return -(+8) + 6 - 4 * 3 / 2 % 5; }";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_arithmetic_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Arithmetic source is tokenized");

    bool parsed = false;
    if (lexed) {
        parser_init(&parser, &tokens, "ir_arithmetic_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Arithmetic source is parsed");

    bool analyzed = false;
    if (parsed) {
        analyzed = semantic_analyze(&ast, &semantic);
    }

    CHECK(analyzed, "Arithmetic source passes semantic analysis");

    bool lowered = false;
    if (analyzed) {
        lowered = ir_lower_program(&ast, &semantic, &ir);
    }

    CHECK(lowered, "Arithmetic expression lowers to student IR");

    if (lowered && ir.function_count == 1) {
        IrFunction *function = &ir.functions[0];

        const IrInstructionKind expected_kinds[] = {
            IR_INST_CONST,
            IR_INST_UNARY,
            IR_INST_UNARY,
            IR_INST_CONST,
            IR_INST_BINARY,
            IR_INST_CONST,
            IR_INST_CONST,
            IR_INST_BINARY,
            IR_INST_CONST,
            IR_INST_BINARY,
            IR_INST_CONST,
            IR_INST_BINARY,
            IR_INST_BINARY,
            IR_INST_RETURN
        };

        const IrBinaryOperator expected_binary_operators[] = {
            IR_BINARY_ADD,
            IR_BINARY_MUL,
            IR_BINARY_DIV,
            IR_BINARY_REM,
            IR_BINARY_SUB
        };

        CHECK(function->instruction_count == 14,
              "Arithmetic emits expected instruction count");

        CHECK(function->temp_count == 13,
              "Arithmetic allocates unique temporary results");

        if (function->instruction_count == 14) {
            bool kinds_match = true;

            for (size_t i = 0; i < 14; i++) {
                if (function->instructions[i].kind != expected_kinds[i]) {
                    kinds_match = false;
                    break;
                }
            }

            CHECK(kinds_match,
                  "Arithmetic instructions preserve evaluation order");

            CHECK(function->instructions[1].unary_operator ==
                      IR_UNARY_PLUS,
                  "Unary plus lowers correctly");

            CHECK(function->instructions[2].unary_operator ==
                      IR_UNARY_MINUS,
                  "Unary minus lowers correctly");

            bool binary_operators_match = true;
            size_t binary_index = 0;

            for (size_t i = 0; i < 14; i++) {
                if (function->instructions[i].kind != IR_INST_BINARY) {
                    continue;
                }

                if (binary_index >= 5 ||
                    function->instructions[i].binary_operator !=
                        expected_binary_operators[binary_index]) {
                    binary_operators_match = false;
                    break;
                }

                binary_index++;
            }

            CHECK(binary_operators_match && binary_index == 5,
                  "All five arithmetic binary operators lower correctly");

            CHECK(function->instructions[0].left.as.constant == 8 &&
                      function->instructions[3].left.as.constant == 6 &&
                      function->instructions[5].left.as.constant == 4 &&
                      function->instructions[6].left.as.constant == 3 &&
                      function->instructions[8].left.as.constant == 2 &&
                      function->instructions[10].left.as.constant == 5,
                  "Arithmetic constants are preserved");

            CHECK(function->instructions[13].left.kind ==
                      IR_OPERAND_TEMP &&
                      function->instructions[13].left.as.temp ==
                          function->instructions[12].result,
                  "Return uses the final arithmetic result");
        }
    }

    ir_program_free(&ir);
    semantic_result_free(&semantic);
    ast_program_free(&ast);

    if (lexed) {
        parser_free(&parser);
    }

    token_list_free(&tokens);
    lexer_free(&lexer);
}

int main(void) {
    const char *source =
        "int helper(int value);"
        "int helper(int value) { return (42); }"
        "void idle(void) { return; }"
        "int main(void) { return 0; }";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_lowering_test.cm");
    parser_init(&parser, &tokens, "ir_lowering_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Source is tokenized successfully");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "ir_lowering_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Source is parsed successfully");

    bool analyzed = false;

    if (parsed) {
        analyzed = semantic_analyze(&ast, &semantic);
    }

    CHECK(analyzed, "Semantic analysis succeeds");

    bool lowered = false;

    if (analyzed) {
        lowered = ir_lower_program(&ast, &semantic, &ir);
    }

    CHECK(lowered, "Program is lowered to student IR");

    if (lowered) {
        CHECK(ir.function_count == 3,
              "Only three function definitions are emitted");

        CHECK(strcmp(ir.source_path, "ir_lowering_test.cm") == 0,
              "IR program preserves source path");

        if (ir.function_count == 3) {
            IrFunction *helper = &ir.functions[0];
            IrFunction *idle = &ir.functions[1];
            IrFunction *main_function = &ir.functions[2];

            CHECK(strcmp(helper->name, "helper") == 0,
                  "First IR function is helper");

            CHECK(helper->return_type == IR_TYPE_INT,
                  "Helper return type is int");

            CHECK(helper->parameter_count == 1,
                  "Helper has one IR parameter");

            CHECK(helper->variable_count == 1,
                  "Helper has one IR variable");

            if (helper->variable_count == 1) {
                CHECK(helper->variables[0].span.source_path == ir.source_path,
                      "Parameter span uses IR-owned source path");
            }

            if (helper->variable_count == 1 &&
                helper->parameter_count == 1) {
                CHECK(strcmp(helper->variables[0].name, "value") == 0,
                      "Parameter name is preserved");

                CHECK(helper->variables[0].kind == IR_VARIABLE_PARAMETER,
                      "Parameter kind is preserved");

                CHECK(helper->variables[0].parameter_index == 0,
                      "Parameter index is zero");

                CHECK(helper->parameter_ids[0] == helper->variables[0].id,
                      "Parameter ID maps to its IR variable");

                CHECK(helper->variables[0].semantic_symbol_index !=
                          IR_NO_INDEX,
                      "Parameter keeps semantic symbol index");
            }

            CHECK(helper->instruction_count == 2,
                  "Helper emits CONST and RETURN");

            if (helper->instruction_count == 2) {
                IrInstruction *constant = &helper->instructions[0];
                IrInstruction *return_instruction = &helper->instructions[1];

                CHECK(constant->kind == IR_INST_CONST,
                      "Integer literal emits CONST");

                CHECK(constant->span.source_path == ir.source_path,
                      "CONST span uses IR-owned source path");

                CHECK(return_instruction->span.source_path == ir.source_path,
                      "RETURN span uses IR-owned source path");

                CHECK(constant->left.kind == IR_OPERAND_CONSTANT,
                      "CONST contains a constant operand");

                CHECK(constant->left.as.constant == 42,
                      "Grouped integer value is preserved");

                CHECK(return_instruction->kind == IR_INST_RETURN,
                      "Helper emits RETURN");

                CHECK(return_instruction->left.kind == IR_OPERAND_TEMP,
                      "Helper returns a temporary");

                CHECK(return_instruction->left.as.temp == constant->result,
                      "RETURN uses the CONST result");
            }

            CHECK(strcmp(idle->name, "idle") == 0,
                  "Void function is emitted");

            CHECK(idle->return_type == IR_TYPE_VOID,
                  "Void return type is preserved");

            CHECK(idle->instruction_count == 1,
                  "Void function emits one instruction");

            if (idle->instruction_count == 1) {
                CHECK(idle->instructions[0].kind == IR_INST_RETURN,
                      "Void return emits RETURN");

                CHECK(idle->instructions[0].left.kind == IR_OPERAND_NONE,
                      "Void RETURN has no operand");
            }

            CHECK(strcmp(main_function->name, "main") == 0,
                  "Main function is emitted");

            CHECK(main_function->return_type == IR_TYPE_INT,
                  "Main return type is int");

            CHECK(main_function->instruction_count == 2,
                  "Main emits CONST and RETURN");

            if (main_function->instruction_count == 2) {
                CHECK(main_function->instructions[0].kind == IR_INST_CONST,
                      "Main integer literal emits CONST");

                CHECK(main_function->instructions[0].left.as.constant == 0,
                      "Main return constant is zero");

                CHECK(main_function->instructions[1].kind == IR_INST_RETURN,
                      "Main emits RETURN");
            }
        }
    }


    check_arithmetic_source();

    check_rejected_source(
        "int main(void) { return 0; }",
        "Valid source passes semantic analysis",
        &ir
    );


    ir_program_free(&ir);
    semantic_result_free(&semantic);
    ast_program_free(&ast);
    parser_free(&parser);
    token_list_free(&tokens);
    lexer_free(&lexer);

    printf("\nPassed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
