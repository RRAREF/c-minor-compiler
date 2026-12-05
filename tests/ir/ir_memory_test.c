#include "ir.h"

#include <stdio.h>
#include <stdlib.h>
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

static char *copy_string(const char *source) {
    size_t length = strlen(source) + 1;
    char *copy = malloc(length);

    if (copy != NULL) {
        memcpy(copy, source, length);
    }

    return copy;
}

int main(void) {
    IrProgram program;

    ir_program_init(&program);

    CHECK(program.source_path == NULL, "Program source path initializes to NULL");
    CHECK(program.functions == NULL, "Function array initializes to NULL");
    CHECK(program.function_count == 0, "Function count initializes to zero");

    ir_program_free(&program);

    CHECK(program.functions == NULL, "Empty program can be freed");
    CHECK(program.function_count == 0, "Free resets function count");

    program.source_path = copy_string("test.cm");
    program.functions = calloc(1, sizeof(IrFunction));

    if (program.source_path == NULL || program.functions == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    program.function_count = 1;
    program.function_capacity = 1;

    IrFunction *function = &program.functions[0];

    function->name = copy_string("main");
    function->return_type = IR_TYPE_INT;

    if (function->name == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    function->variables = calloc(1, sizeof(IrVariable));

    if (function->variables == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    function->variable_count = 1;
    function->variable_capacity = 1;

    function->parameter_ids = malloc(sizeof(IrVariableId));

    if (function->parameter_ids == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    function->parameter_count = 1;

    function->instructions = calloc(1, sizeof(IrInstruction));

    if (function->instructions == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    function->instruction_count = 1;
    function->instruction_capacity = 1;

    function->variables[0].name = copy_string("value");

    if (function->variables[0].name == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    function->variables[0].id = 0;
    function->variables[0].kind = IR_VARIABLE_LOCAL;

    IrInstruction *instruction = &function->instructions[0];

    instruction->kind = IR_INST_CALL;
    instruction->result = 0;
    instruction->callee = copy_string("helper");

    if (instruction->callee == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    instruction->arguments = malloc(sizeof(IrOperand));

    if (instruction->arguments == NULL) {
        ir_program_free(&program);
        printf("Memory allocation failed\n");
        return 1;
    }

    instruction->argument_count = 1;
    instruction->arguments[0].kind = IR_OPERAND_CONSTANT;
    instruction->arguments[0].as.constant = 10;

    function->parameter_ids[0] = 0;

    CHECK(program.function_count == 1, "Program contains one function");
    CHECK(strcmp(function->name, "main") == 0, "Function name is stored");
    CHECK(strcmp(function->variables[0].name, "value") == 0,
          "Variable name is stored");
    CHECK(strcmp(instruction->callee, "helper") == 0,
          "Call callee is stored");
    CHECK(instruction->arguments[0].as.constant == 10,
          "Call argument is stored");

    ir_program_free(&program);

    CHECK(program.source_path == NULL, "Free releases program source path");
    CHECK(program.functions == NULL, "Free releases function array");
    CHECK(program.function_count == 0, "Free resets program");

    ir_program_free(&program);

    CHECK(program.functions == NULL, "Repeated free is safe");

    ir_program_init(&program);
    ir_program_free(&program);

    CHECK(program.functions == NULL, "Reinitialized program can be freed");

    ir_program_free(NULL);
    CHECK(true, "NULL program free is safe");

    printf("\nPassed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
