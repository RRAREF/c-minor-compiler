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
        "int one(void) { return 1; }"
        "int two(void) { return 2; }"
        "int pair(int a, int b) { return a + b; }"
        "int main(void) { return pair(one(), two()); }";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_call_order_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Nested call source is tokenized");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "ir_call_order_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Nested call source is parsed");

    bool analyzed = parsed && semantic_analyze(&ast, &semantic);
    CHECK(analyzed, "Nested call source passes semantic analysis");

    bool lowered = analyzed && ir_lower_program(&ast, &semantic, &ir);
    CHECK(lowered, "Nested calls lower to student IR");

    if (lowered) {
        const IrFunction *main_function = NULL;

        for (size_t i = 0; i < ir.function_count; i++) {
            if (strcmp(ir.functions[i].name, "main") == 0) {
                main_function = &ir.functions[i];
                break;
            }
        }

        CHECK(main_function != NULL,
              "Main function is present in IR");

        if (main_function != NULL) {
            const IrInstruction *calls[3] = {NULL, NULL, NULL};
            size_t call_count = 0;

            for (size_t i = 0;
                 i < main_function->instruction_count;
                 i++) {
                const IrInstruction *instruction =
                    &main_function->instructions[i];

                if (instruction->kind == IR_INST_CALL &&
                    call_count < 3) {
                    calls[call_count++] = instruction;
                }
            }

            CHECK(call_count == 3,
                  "Three calls are emitted for the nested expression");

            if (call_count == 3) {
                CHECK(
                    strcmp(calls[0]->callee, "one") == 0,
                    "First argument function is called first"
                );

                CHECK(
                    strcmp(calls[1]->callee, "two") == 0,
                    "Second argument function is called second"
                );

                CHECK(
                    strcmp(calls[2]->callee, "pair") == 0,
                    "Outer function is called after both arguments"
                );

                CHECK(
                    calls[0]->result != IR_NO_TEMP &&
                    calls[1]->result != IR_NO_TEMP &&
                    calls[2]->result != IR_NO_TEMP,
                    "All integer calls produce result temporaries"
                );

                CHECK(
                    calls[2]->argument_count == 2 &&
                    calls[2]->arguments != NULL,
                    "Outer call preserves both nested arguments"
                );

                if (calls[2]->argument_count == 2 &&
                    calls[2]->arguments != NULL) {
                    CHECK(
                        calls[2]->arguments[0].kind == IR_OPERAND_TEMP &&
                        calls[2]->arguments[0].as.temp == calls[0]->result,
                        "First outer argument uses the first nested result"
                    );

                    CHECK(
                        calls[2]->arguments[1].kind == IR_OPERAND_TEMP &&
                        calls[2]->arguments[1].as.temp == calls[1]->result,
                        "Second outer argument uses the second nested result"
                    );
                }

                const IrInstruction *return_instruction =
                    &main_function->instructions[
                        main_function->instruction_count - 1
                    ];

                CHECK(
                    return_instruction->kind == IR_INST_RETURN &&
                    return_instruction->left.kind == IR_OPERAND_TEMP &&
                    return_instruction->left.as.temp == calls[2]->result,
                    "RETURN uses the outer function call result"
                );
            }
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
