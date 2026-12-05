#include "ir.h"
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
        "int main(void) {"
        " int x = 2;"
        " int y = 3;"
        " x < y;"
        " x <= y;"
        " x > y;"
        " x >= y;"
        " x == y;"
        " x != y;"
        " !x;"
        " return !(x == y);"
        "}";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_comparison_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Comparison source is tokenized");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "ir_comparison_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Comparison source is parsed");

    bool analyzed = parsed && semantic_analyze(&ast, &semantic);
    CHECK(analyzed, "Comparison source passes semantic analysis");

    bool lowered = analyzed && ir_lower_program(&ast, &semantic, &ir);
    CHECK(lowered, "Comparison source lowers to student IR");

    if (lowered && ir.function_count == 1) {
        IrFunction *function = &ir.functions[0];

        CHECK(function->instruction_count == 29,
              "Expected twenty-nine IR instructions are generated");

        if (function->instruction_count == 29) {
            IrInstruction *instructions = function->instructions;

            const IrBinaryOperator expected[] = {
                IR_BINARY_LESS,
                IR_BINARY_LESS_EQUAL,
                IR_BINARY_GREATER,
                IR_BINARY_GREATER_EQUAL,
                IR_BINARY_EQUAL,
                IR_BINARY_NOT_EQUAL
            };

            const size_t positions[] = {6, 9, 12, 15, 18, 21};

            for (size_t i = 0; i < 6; i++) {
                CHECK(
                    instructions[positions[i]].kind == IR_INST_BINARY &&
                    instructions[positions[i]].binary_operator ==
                        expected[i],
                    "Comparison operator maps to the correct IR operation"
                );

                CHECK(
                    instructions[positions[i]].result != IR_NO_TEMP,
                    "Comparison produces a result temporary"
                );

                CHECK(
                    instructions[positions[i]].left.kind == IR_OPERAND_TEMP &&
                    instructions[positions[i]].right.kind == IR_OPERAND_TEMP,
                    "Comparison uses two evaluated operands"
                );
            }

            CHECK(
                instructions[23].kind == IR_INST_UNARY &&
                instructions[23].unary_operator == IR_UNARY_LOGICAL_NOT,
                "Logical NOT lowers to UNARY LOGICAL_NOT"
            );

            CHECK(
                instructions[23].left.kind == IR_OPERAND_TEMP,
                "Logical NOT uses an evaluated operand"
            );

            CHECK(
                instructions[26].kind == IR_INST_BINARY &&
                instructions[26].binary_operator == IR_BINARY_EQUAL,
                "Nested equality comparison lowers correctly"
            );

            CHECK(
                instructions[27].kind == IR_INST_UNARY &&
                instructions[27].unary_operator == IR_UNARY_LOGICAL_NOT,
                "Logical NOT after comparison lowers correctly"
            );

            CHECK(
                instructions[28].kind == IR_INST_RETURN &&
                instructions[28].left.kind == IR_OPERAND_TEMP &&
                instructions[28].left.as.temp == instructions[27].result,
                "RETURN uses the logical NOT result"
            );
        }
    } else {
        CHECK(false, "Exactly one comparison test function is emitted");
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
