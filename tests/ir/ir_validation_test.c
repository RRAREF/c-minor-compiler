#include "ir.h"

#include <stdio.h>
#include <string.h>

static int passed = 0;
static int failed = 0;

#define CHECK(condition, description) \
    do { \
        if (condition) { \
            printf("[%s] %s\n", (condition) ? "PASS" : "FAIL", description); \
            if (condition) passed++; else failed++; \
        } \
    } while (0)

static IrProgram program;
static IrFunction function;
static IrVariable variables[1];
static IrInstruction instructions[8];
static IrOperand arguments[1];

static void setup_valid(void) {
    memset(&program, 0, sizeof(program));
    memset(&function, 0, sizeof(function));
    memset(variables, 0, sizeof(variables));
    memset(instructions, 0, sizeof(instructions));
    memset(arguments, 0, sizeof(arguments));

    program.functions = &function;
    program.function_count = 1;

    function.name = "main";
    function.return_type = IR_TYPE_INT;
    function.variables = variables;
    function.variable_count = 1;
    function.instructions = instructions;
    function.instruction_count = 4;
    function.temp_count = 2;

    variables[0].name = "x";
    variables[0].id = 0;
    variables[0].kind = IR_VARIABLE_LOCAL;

    instructions[0].kind = IR_INST_CONST;
    instructions[0].result = 0;
    instructions[0].left.kind = IR_OPERAND_CONSTANT;
    instructions[0].left.as.constant = 5;

    instructions[1].kind = IR_INST_STORE;
    instructions[1].result = IR_NO_TEMP;
    instructions[1].variable = 0;
    instructions[1].left.kind = IR_OPERAND_TEMP;
    instructions[1].left.as.temp = 0;

    instructions[2].kind = IR_INST_LOAD;
    instructions[2].result = 1;
    instructions[2].variable = 0;

    instructions[3].kind = IR_INST_RETURN;
    instructions[3].result = IR_NO_TEMP;
    instructions[3].left.kind = IR_OPERAND_TEMP;
    instructions[3].left.as.temp = 1;
}

int main(void) {
    setup_valid();
    CHECK(ir_validate_program(&program), "Valid basic IR is accepted");

    setup_valid();
    instructions[2].kind = IR_INST_CONST;
    instructions[2].result = 0;
    instructions[2].left.kind = IR_OPERAND_CONSTANT;
    CHECK(!ir_validate_program(&program), "Duplicate temporary definition is rejected");

    setup_valid();
    instructions[1].left.as.temp = 1;
    CHECK(!ir_validate_program(&program), "Temporary used before definition is rejected");

    setup_valid();
    instructions[1].variable = 4;
    CHECK(!ir_validate_program(&program), "Invalid variable reference is rejected");

    setup_valid();
    function.label_count = 1;
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_LABEL;
    instructions[4].label = 0;
    instructions[4].result = IR_NO_TEMP;
    CHECK(ir_validate_program(&program), "Single valid label is accepted");

    function.instruction_count = 6;
    instructions[5] = instructions[4];
    CHECK(!ir_validate_program(&program), "Duplicate label definition is rejected");

    setup_valid();
    function.label_count = 1;
    CHECK(!ir_validate_program(&program), "Missing label definition is rejected");

    setup_valid();
    function.label_count = 1;
    function.instruction_count = 6;
    instructions[4].kind = IR_INST_LABEL;
    instructions[4].label = 0;
    instructions[4].result = IR_NO_TEMP;
    instructions[5].kind = IR_INST_JUMP;
    instructions[5].label = 1;
    instructions[5].result = IR_NO_TEMP;
    CHECK(!ir_validate_program(&program), "Invalid jump destination is rejected");

    setup_valid();
    function.label_count = 1;
    function.instruction_count = 6;
    instructions[4].kind = IR_INST_LABEL;
    instructions[4].label = 0;
    instructions[4].result = IR_NO_TEMP;
    instructions[5].kind = IR_INST_BRANCH;
    instructions[5].left.kind = IR_OPERAND_CONSTANT;
    instructions[5].true_label = 0;
    instructions[5].false_label = 1;
    instructions[5].result = IR_NO_TEMP;
    CHECK(!ir_validate_program(&program), "Invalid branch destination is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_CALL;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].callee = NULL;
    CHECK(!ir_validate_program(&program), "Call without a callee is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_CALL;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].callee = "helper";
    instructions[4].argument_count = 1;
    instructions[4].arguments = NULL;
    CHECK(!ir_validate_program(&program), "Call with missing argument storage is rejected");

    setup_valid();
    variables[0].kind = IR_VARIABLE_PARAMETER;
    CHECK(!ir_validate_program(&program), "Unregistered parameter variable is rejected");

    setup_valid();
    instructions[1].left.kind = (IrOperandKind)99;
    CHECK(!ir_validate_program(&program), "Invalid operand kind is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_UNARY;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].unary_operator = (IrUnaryOperator)99;
    instructions[4].left.kind = IR_OPERAND_CONSTANT;
    CHECK(!ir_validate_program(&program), "Invalid unary operator is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_BINARY;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].binary_operator = (IrBinaryOperator)99;
    instructions[4].left.kind = IR_OPERAND_CONSTANT;
    instructions[4].right.kind = IR_OPERAND_CONSTANT;
    CHECK(!ir_validate_program(&program), "Invalid binary operator is rejected");

    setup_valid();
    instructions[3].left.kind = IR_OPERAND_NONE;
    CHECK(!ir_validate_program(&program), "Integer return without a value is rejected");

    setup_valid();
    function.return_type = IR_TYPE_VOID;
    instructions[3].left.kind = IR_OPERAND_TEMP;
    instructions[3].left.as.temp = 1;
    CHECK(!ir_validate_program(&program), "Void return with a value is rejected");

    setup_valid();
    instructions[2].kind = (IrInstructionKind)99;
    CHECK(!ir_validate_program(&program), "Invalid instruction kind is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_CALL;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].callee = "helper";
    instructions[4].argument_count = 7;
    instructions[4].arguments = arguments;
    CHECK(!ir_validate_program(&program), "Call with more than six arguments is rejected");

    setup_valid();
    function.instruction_count = 5;
    instructions[4].kind = IR_INST_CALL;
    instructions[4].result = IR_NO_TEMP;
    instructions[4].callee = "helper";
    instructions[4].argument_count = 1;
    instructions[4].arguments = arguments;
    arguments[0].kind = (IrOperandKind)99;
    CHECK(!ir_validate_program(&program), "Call with invalid argument operand is rejected");

    CHECK(!ir_validate_program(NULL), "NULL program is rejected");

    printf("\nPassed: %d\nFailed: %d\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
