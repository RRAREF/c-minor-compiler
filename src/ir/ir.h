#ifndef CMINOR_IR_H
#define CMINOR_IR_H

#include "../parser/ast.h"
#include "../semantic/semantic.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define IR_NO_TEMP UINT32_MAX
#define IR_NO_VARIABLE UINT32_MAX
#define IR_NO_LABEL UINT32_MAX
#define IR_NO_INDEX SIZE_MAX
/* Only a stack guard: a 4000-token program cannot build a deeper AST.
   Source nesting limits are enforced by the parser. */
#define IR_MAX_RECURSION_DEPTH 4096

typedef uint32_t IrTempId;
typedef uint32_t IrVariableId;
typedef uint32_t IrLabelId;

typedef enum {
    IR_TYPE_INT,
    IR_TYPE_VOID
} IrType;

typedef enum {
    IR_VARIABLE_PARAMETER,
    IR_VARIABLE_LOCAL,
    IR_VARIABLE_TEMPORARY
} IrVariableKind;

typedef struct {
    char *name;
    IrVariableId id;
    IrVariableKind kind;
    size_t parameter_index;
    size_t semantic_symbol_index;
    AstSourceSpan span;
} IrVariable;

typedef enum {
    IR_OPERAND_NONE,
    IR_OPERAND_CONSTANT,
    IR_OPERAND_TEMP
} IrOperandKind;

typedef struct {
    IrOperandKind kind;

    union {
        int32_t constant;
        IrTempId temp;
    } as;
} IrOperand;

typedef enum {
    IR_UNARY_PLUS,
    IR_UNARY_MINUS,
    IR_UNARY_LOGICAL_NOT
} IrUnaryOperator;

typedef enum {
    IR_BINARY_ADD,
    IR_BINARY_SUB,
    IR_BINARY_MUL,
    IR_BINARY_DIV,
    IR_BINARY_REM,

    IR_BINARY_LESS,
    IR_BINARY_LESS_EQUAL,
    IR_BINARY_GREATER,
    IR_BINARY_GREATER_EQUAL,
    IR_BINARY_EQUAL,
    IR_BINARY_NOT_EQUAL
} IrBinaryOperator;

typedef enum {
    IR_INST_CONST,
    IR_INST_LOAD,
    IR_INST_STORE,
    IR_INST_UNARY,
    IR_INST_BINARY,
    IR_INST_BOOL_NORMALIZE,
    IR_INST_CALL,
    IR_INST_LABEL,
    IR_INST_JUMP,
    IR_INST_BRANCH,
    IR_INST_RETURN
} IrInstructionKind;

typedef struct {
    IrInstructionKind kind;
    AstSourceSpan span;

    /* IR_NO_TEMP when the instruction has no result. */
    IrTempId result;

    /* Used by LOAD and STORE. */
    IrVariableId variable;

    /* Used by CONST, STORE, UNARY, BINARY, BRANCH and RETURN. */
    IrOperand left;
    IrOperand right;

    IrUnaryOperator unary_operator;
    IrBinaryOperator binary_operator;

    /* Used by LABEL and JUMP. */
    IrLabelId label;

    /* Used by BRANCH. */
    IrLabelId true_label;
    IrLabelId false_label;

    /* Owned callee name and ordered arguments for CALL. */
    char *callee;
    IrOperand *arguments;
    size_t argument_count;
} IrInstruction;

typedef struct {
    char *name;
    IrType return_type;

    IrVariable *variables;
    size_t variable_count;
    size_t variable_capacity;

    IrVariableId *parameter_ids;
    size_t parameter_count;

    IrInstruction *instructions;
    size_t instruction_count;
    size_t instruction_capacity;

    IrTempId temp_count;
    IrLabelId label_count;

    AstSourceSpan span;
} IrFunction;

typedef struct {
    /* Owned copy of the source path. */
    char *source_path;

    IrFunction *functions;
    size_t function_count;
    size_t function_capacity;
} IrProgram;

/* Program lifecycle. */

void ir_program_init(IrProgram *program);

void ir_program_free(IrProgram *program);

/* AST and semantic analysis to student IR. */

bool ir_lower_program(
    const AstProgram *ast,
    const SemanticResult *semantic,
    IrProgram *ir
);

/* IR inspection utilities. */

const char *ir_type_name(IrType type);

const char *ir_variable_kind_name(IrVariableKind kind);

const char *ir_instruction_kind_name(IrInstructionKind kind);

const char *ir_unary_operator_name(IrUnaryOperator operator);

const char *ir_binary_operator_name(IrBinaryOperator operator);


/* IR structural validation. */
bool ir_validate_program(const IrProgram *program);

#endif
