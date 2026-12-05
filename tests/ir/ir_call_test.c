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

static const IrInstruction *find_temp_definition(
    const IrFunction *function,
    IrTempId temp
) {
    for (size_t i = 0; i < function->instruction_count; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->result == temp) {
            return instruction;
        }
    }

    return NULL;
}

static int operand_constant(
    const IrFunction *function,
    IrOperand operand,
    int32_t *value
) {
    if (operand.kind != IR_OPERAND_TEMP) {
        return 0;
    }

    const IrInstruction *definition =
        find_temp_definition(function, operand.as.temp);

    if (definition == NULL ||
        definition->kind != IR_INST_CONST ||
        definition->left.kind != IR_OPERAND_CONSTANT) {
        return 0;
    }

    *value = definition->left.as.constant;
    return 1;
}

static const IrFunction *find_function(
    const IrProgram *program,
    const char *name
) {
    for (size_t i = 0; i < program->function_count; i++) {
        if (program->functions[i].name != NULL &&
            strcmp(program->functions[i].name, name) == 0) {
            return &program->functions[i];
        }
    }

    return NULL;
}

int main(void) {
    const char *source =
        "void noop(void) { return; }"
        "int add(int a, int b) { return a + b; }"
        "int main(void) { noop(); return add(19, 23); }";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_call_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Call source is tokenized");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "ir_call_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Call source is parsed");

    bool analyzed = parsed && semantic_analyze(&ast, &semantic);
    CHECK(analyzed, "Call source passes semantic analysis");

    bool lowered = analyzed && ir_lower_program(&ast, &semantic, &ir);
    CHECK(lowered, "Function calls lower to student IR");

    if (lowered) {
        CHECK(ir.function_count == 3,
              "All three function definitions are emitted");

        const IrFunction *noop = find_function(&ir, "noop");
        const IrFunction *add = find_function(&ir, "add");
        const IrFunction *main_function = find_function(&ir, "main");

        CHECK(noop != NULL, "Void callee is present in IR");
        CHECK(add != NULL, "Integer callee is present in IR");
        CHECK(main_function != NULL, "Caller function is present in IR");

        if (noop != NULL) {
            CHECK(noop->return_type == IR_TYPE_VOID,
                  "Void callee return type is preserved");
            CHECK(noop->instruction_count == 1 &&
                  noop->instructions[0].kind == IR_INST_RETURN,
                  "Void callee emits its RETURN instruction");
        }

        if (add != NULL) {
            CHECK(add->return_type == IR_TYPE_INT,
                  "Integer callee return type is preserved");
            CHECK(add->parameter_count == 2,
                  "Integer callee preserves both parameters");
        }

        if (main_function != NULL) {
            const IrInstruction *noop_call = NULL;
            const IrInstruction *add_call = NULL;
            const IrInstruction *return_instruction = NULL;

            for (size_t i = 0;
                 i < main_function->instruction_count;
                 i++) {
                const IrInstruction *instruction =
                    &main_function->instructions[i];

                if (instruction->kind == IR_INST_CALL &&
                    instruction->callee != NULL) {
                    if (strcmp(instruction->callee, "noop") == 0) {
                        noop_call = instruction;
                    } else if (strcmp(instruction->callee, "add") == 0) {
                        add_call = instruction;
                    }
                }

                if (instruction->kind == IR_INST_RETURN) {
                    return_instruction = instruction;
                }
            }

            CHECK(noop_call != NULL,
                  "Void function call emits IR_INST_CALL");

            if (noop_call != NULL) {
                CHECK(noop_call->argument_count == 0,
                      "Zero-argument call preserves its empty argument list");
                CHECK(noop_call->arguments == NULL,
                      "Zero-argument call does not allocate an argument array");
                CHECK(noop_call->result == IR_NO_TEMP,
                      "Void call does not allocate a result temporary");
            }

            CHECK(add_call != NULL,
                  "Integer function call emits IR_INST_CALL");

            if (add_call != NULL) {
                int32_t first_argument = 0;
                int32_t second_argument = 0;

                CHECK(add_call->argument_count == 2,
                      "Call preserves the exact argument count");
                CHECK(add_call->arguments != NULL,
                      "Call owns an argument array");
                CHECK(add_call->result != IR_NO_TEMP,
                      "Integer call allocates a result temporary");

                if (add_call->argument_count == 2 &&
                    add_call->arguments != NULL) {
                    CHECK(
                        operand_constant(
                            main_function,
                            add_call->arguments[0],
                            &first_argument
                        ) && first_argument == 19,
                        "First call argument is evaluated and ordered as 19"
                    );

                    CHECK(
                        operand_constant(
                            main_function,
                            add_call->arguments[1],
                            &second_argument
                        ) && second_argument == 23,
                        "Second call argument is evaluated and ordered as 23"
                    );
                }
            }

            CHECK(return_instruction != NULL,
                  "Caller emits a RETURN instruction");

            if (return_instruction != NULL && add_call != NULL) {
                CHECK(
                    return_instruction->left.kind == IR_OPERAND_TEMP &&
                    return_instruction->left.as.temp == add_call->result,
                    "RETURN uses the integer call result"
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
