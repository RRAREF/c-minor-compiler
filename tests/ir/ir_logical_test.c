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

int main(void) {
    const char *source =
        "int side(void) { return 1; }"
        "int main(void) {"
        " int value = 0;"
        " value && side();"
        " value || side();"
        " return 0;"
        "}";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_logical_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Logical source is tokenized");

    bool parsed = false;
    if (lexed) {
        parser_init(&parser, &tokens, "ir_logical_test.cm");
        parsed = parser_parse(&parser, &ast);
    }
    CHECK(parsed, "Logical source is parsed");

    bool analyzed = parsed && semantic_analyze(&ast, &semantic);
    CHECK(analyzed, "Logical source passes semantic analysis");

    bool lowered = analyzed && ir_lower_program(&ast, &semantic, &ir);
    CHECK(lowered, "Logical expressions lower to student IR");

    if (lowered) {
        IrFunction *main_function = NULL;

        for (size_t i = 0; i < ir.function_count; i++) {
            if (strcmp(ir.functions[i].name, "main") == 0) {
                main_function = &ir.functions[i];
                break;
            }
        }

        CHECK(main_function != NULL, "Main function is present in IR");

        if (main_function != NULL) {
            size_t branches = 0;
            size_t labels = 0;
            size_t jumps = 0;
            size_t calls = 0;
            size_t normalizations = 0;
            size_t temporary_variables = 0;
            size_t stores = 0;

            size_t branch_positions[2] = {0, 0};
            size_t call_positions[2] = {0, 0};

            for (size_t i = 0; i < main_function->instruction_count; i++) {
                IrInstruction *instruction =
                    &main_function->instructions[i];

                switch (instruction->kind) {
                    case IR_INST_BRANCH:
                        if (branches < 2) {
                            branch_positions[branches] = i;
                        }
                        branches++;
                        break;

                    case IR_INST_LABEL:
                        labels++;
                        break;

                    case IR_INST_JUMP:
                        jumps++;
                        break;

                    case IR_INST_CALL:
                        if (calls < 2) {
                            call_positions[calls] = i;
                        }
                        calls++;
                        break;

                    case IR_INST_BOOL_NORMALIZE:
                        normalizations++;
                        break;

                    case IR_INST_STORE:
                        stores++;
                        break;

                    default:
                        break;
                }
            }

            for (size_t i = 0; i < main_function->variable_count; i++) {
                if (main_function->variables[i].kind ==
                    IR_VARIABLE_TEMPORARY) {
                    temporary_variables++;
                }
            }

            CHECK(branches == 2,
                  "AND and OR each emit a short-circuit branch");

            CHECK(labels >= 6,
                  "AND and OR emit RHS, short-path, and join labels");

            CHECK(jumps >= 2,
                  "Short-circuit paths jump to their join labels");

            CHECK(calls == 2,
                  "Both RHS function calls are represented");

            CHECK(normalizations == 2,
                  "Both logical results are normalized");

            CHECK(temporary_variables == 2,
                  "Each logical expression has a temporary result variable");

            CHECK(stores >= 4,
                  "Short paths and RHS paths store logical results");

            CHECK(
                branches >= 2 &&
                calls >= 2 &&
                branch_positions[0] < call_positions[0] &&
                branch_positions[1] < call_positions[1],
                "Each logical branch appears before its RHS call"
            );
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

    printf("\nPassed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
