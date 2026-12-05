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
        "int main(void) {"
        " int x = 7;"
        " int y;"
        " y = x + 3;"
        " return (y = x * 2);"
        "}";

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, "ir_variables_test.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Variable arithmetic source is tokenized");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "ir_variables_test.cm");
        parsed = parser_parse(&parser, &ast);
    }

    CHECK(parsed, "Variable arithmetic source is parsed");

    bool analyzed = parsed && semantic_analyze(&ast, &semantic);
    CHECK(analyzed, "Variable arithmetic source passes semantic analysis");

    bool lowered = analyzed && ir_lower_program(&ast, &semantic, &ir);
    CHECK(lowered, "Variable arithmetic source lowers to student IR");

    if (lowered && ir.function_count == 1) {
        IrFunction *function = &ir.functions[0];

        CHECK(function->variable_count == 2,
              "Two local variables are registered");

        CHECK(function->variables[0].id == 0,
              "First local variable has ID zero");

        CHECK(function->variables[1].id == 1,
              "Second local variable has ID one");

        CHECK(strcmp(function->variables[0].name, "x") == 0,
              "First variable name is preserved");

        CHECK(strcmp(function->variables[1].name, "y") == 0,
              "Second variable name is preserved");

        CHECK(function->variables[0].kind == IR_VARIABLE_LOCAL &&
                  function->variables[1].kind == IR_VARIABLE_LOCAL,
              "Both variables have LOCAL kind");

        CHECK(function->variables[0].semantic_symbol_index !=
                  function->variables[1].semantic_symbol_index,
              "Variables preserve distinct semantic identities");

        CHECK(function->instruction_count == 11,
              "Expected eleven IR instructions are generated");

        if (function->instruction_count == 11) {
            IrInstruction *instructions = function->instructions;

            CHECK(instructions[0].kind == IR_INST_CONST,
                  "Initializer emits CONST");

            CHECK(instructions[0].left.kind == IR_OPERAND_CONSTANT &&
                      instructions[0].left.as.constant == 7,
                  "Initializer constant value is preserved");

            CHECK(instructions[1].kind == IR_INST_STORE &&
                      instructions[1].variable == 0,
                  "Initializer stores into variable x");

            CHECK(instructions[2].kind == IR_INST_LOAD &&
                      instructions[2].variable == 0,
                  "Addition loads variable x");

            CHECK(instructions[3].kind == IR_INST_CONST &&
                      instructions[3].left.kind == IR_OPERAND_CONSTANT &&
                      instructions[3].left.as.constant == 3,
                  "Addition emits constant operand three");

            CHECK(instructions[4].kind == IR_INST_BINARY &&
                      instructions[4].binary_operator == IR_BINARY_ADD,
                  "Variable expression emits BINARY ADD");

            CHECK(instructions[4].left.kind == IR_OPERAND_TEMP &&
                      instructions[4].left.as.temp == instructions[2].result,
                  "Addition uses the loaded variable as its left operand");

            CHECK(instructions[4].right.kind == IR_OPERAND_TEMP &&
                      instructions[4].right.as.temp == instructions[3].result,
                  "Addition uses the constant temporary as its right operand");

            CHECK(instructions[5].kind == IR_INST_STORE &&
                      instructions[5].variable == 1,
                  "Addition result is stored into variable y");

            CHECK(instructions[5].left.kind == IR_OPERAND_TEMP &&
                      instructions[5].left.as.temp == instructions[4].result,
                  "Store uses the addition result");

            CHECK(instructions[6].kind == IR_INST_LOAD &&
                      instructions[6].variable == 0,
                  "Multiplication loads variable x");

            CHECK(instructions[7].kind == IR_INST_CONST &&
                      instructions[7].left.kind == IR_OPERAND_CONSTANT &&
                      instructions[7].left.as.constant == 2,
                  "Multiplication emits constant operand two");

            CHECK(instructions[8].kind == IR_INST_BINARY &&
                      instructions[8].binary_operator == IR_BINARY_MUL,
                  "Variable expression emits BINARY MUL");

            CHECK(instructions[8].left.kind == IR_OPERAND_TEMP &&
                      instructions[8].left.as.temp == instructions[6].result,
                  "Multiplication uses the loaded variable as its left operand");

            CHECK(instructions[8].right.kind == IR_OPERAND_TEMP &&
                      instructions[8].right.as.temp == instructions[7].result,
                  "Multiplication uses the constant temporary as its right operand");

            CHECK(instructions[9].kind == IR_INST_STORE &&
                      instructions[9].variable == 1,
                  "Multiplication result is stored into variable y");

            CHECK(instructions[9].left.kind == IR_OPERAND_TEMP &&
                      instructions[9].left.as.temp == instructions[8].result,
                  "Assignment store uses the multiplication result");

            CHECK(instructions[10].kind == IR_INST_RETURN,
                  "Function emits RETURN");

            CHECK(instructions[10].left.kind == IR_OPERAND_TEMP &&
                      instructions[10].left.as.temp == instructions[8].result,
                  "Assignment expression returns its multiplication value");
        }
    } else {
        CHECK(false, "Exactly one function is emitted");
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
