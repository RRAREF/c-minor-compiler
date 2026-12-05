#include "ir.h"

#include <stdlib.h>
#include <string.h>

static char *ir_copy_string(const char *source) {
    if (source == NULL) {
        return NULL;
    }

    size_t length = strlen(source);
    char *copy = malloc(length + 1);

    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, source, length + 1);
    return copy;
}

static void ir_instruction_free(IrInstruction *instruction) {
    if (instruction == NULL) {
        return;
    }

    free(instruction->callee);
    free(instruction->arguments);

    instruction->callee = NULL;
    instruction->arguments = NULL;
    instruction->argument_count = 0;
}

static void ir_function_free(IrFunction *function) {
    if (function == NULL) {
        return;
    }

    free(function->name);

    for (size_t i = 0; i < function->variable_count; i++) {
        free(function->variables[i].name);
    }

    free(function->variables);
    free(function->parameter_ids);

    for (size_t i = 0; i < function->instruction_count; i++) {
        ir_instruction_free(&function->instructions[i]);
    }

    free(function->instructions);

    memset(function, 0, sizeof(*function));
}

void ir_program_init(IrProgram *program) {
    if (program == NULL) {
        return;
    }

    memset(program, 0, sizeof(*program));
}

void ir_program_free(IrProgram *program) {
    if (program == NULL) {
        return;
    }

    for (size_t i = 0; i < program->function_count; i++) {
        ir_function_free(&program->functions[i]);
    }

    free(program->functions);
    free(program->source_path);

    ir_program_init(program);
}

const char *ir_type_name(IrType type) {
    switch (type) {
        case IR_TYPE_INT:
            return "int";
        case IR_TYPE_VOID:
            return "void";
        default:
            return "unknown";
    }
}

const char *ir_variable_kind_name(IrVariableKind kind) {
    switch (kind) {
        case IR_VARIABLE_PARAMETER:
            return "PARAMETER";
        case IR_VARIABLE_LOCAL:
            return "LOCAL";
        case IR_VARIABLE_TEMPORARY:
            return "TEMPORARY";
        default:
            return "UNKNOWN";
    }
}

const char *ir_instruction_kind_name(IrInstructionKind kind) {
    switch (kind) {
        case IR_INST_CONST:
            return "CONST";
        case IR_INST_LOAD:
            return "LOAD";
        case IR_INST_STORE:
            return "STORE";
        case IR_INST_UNARY:
            return "UNARY";
        case IR_INST_BINARY:
            return "BINARY";
        case IR_INST_BOOL_NORMALIZE:
            return "BOOL_NORMALIZE";
        case IR_INST_CALL:
            return "CALL";
        case IR_INST_LABEL:
            return "LABEL";
        case IR_INST_JUMP:
            return "JUMP";
        case IR_INST_BRANCH:
            return "BRANCH";
        case IR_INST_RETURN:
            return "RETURN";
        default:
            return "UNKNOWN";
    }
}

const char *ir_unary_operator_name(IrUnaryOperator operator) {
    switch (operator) {
        case IR_UNARY_PLUS:
            return "POSITIVE";
        case IR_UNARY_MINUS:
            return "NEGATIVE";
        case IR_UNARY_LOGICAL_NOT:
            return "LOGICAL_NOT";
        default:
            return "UNKNOWN";
    }
}

const char *ir_binary_operator_name(IrBinaryOperator operator) {
    switch (operator) {
        case IR_BINARY_ADD:
            return "ADD";
        case IR_BINARY_SUB:
            return "SUB";
        case IR_BINARY_MUL:
            return "MUL";
        case IR_BINARY_DIV:
            return "DIV";
        case IR_BINARY_REM:
            return "REM";
        case IR_BINARY_LESS:
            return "LESS";
        case IR_BINARY_LESS_EQUAL:
            return "LESS_EQUAL";
        case IR_BINARY_GREATER:
            return "GREATER";
        case IR_BINARY_GREATER_EQUAL:
            return "GREATER_EQUAL";
        case IR_BINARY_EQUAL:
            return "EQUAL";
        case IR_BINARY_NOT_EQUAL:
            return "NOT_EQUAL";
        default:
            return "UNKNOWN";
    }
}

static bool ir_grow_array(
    void **array,
    size_t *capacity,
    size_t element_size
) {
    if (*capacity > SIZE_MAX / 2) {
        return false;
    }

    size_t new_capacity = (*capacity == 0) ? 4 : *capacity * 2;

    if (new_capacity > SIZE_MAX / element_size) {
        return false;
    }

    void *new_array = realloc(
        *array,
        new_capacity * element_size
    );

    if (new_array == NULL) {
        return false;
    }

    *array = new_array;
    *capacity = new_capacity;

    return true;
}

static bool ir_append_function(
    IrProgram *program,
    IrFunction **function
) {
    if (program->function_count == program->function_capacity) {
        if (!ir_grow_array(
                (void **)&program->functions,
                &program->function_capacity,
                sizeof(*program->functions))) {
            return false;
        }
    }

    IrFunction *created =
        &program->functions[program->function_count];

    memset(created, 0, sizeof(*created));
    program->function_count++;

    *function = created;

    return true;
}

static bool ir_append_variable(
    IrFunction *function,
    const char *name,
    IrVariableKind kind,
    size_t parameter_index,
    size_t semantic_symbol_index,
    AstSourceSpan span,
    IrVariableId *variable_id
) {
    if (function->variable_count >= UINT32_MAX) {
        return false;
    }

    if (function->variable_count == function->variable_capacity) {
        if (!ir_grow_array(
                (void **)&function->variables,
                &function->variable_capacity,
                sizeof(*function->variables))) {
            return false;
        }
    }

    char *name_copy = ir_copy_string(name);

    if (name_copy == NULL) {
        return false;
    }

    IrVariableId id = (IrVariableId)function->variable_count;
    span.source_path = function->span.source_path;

    IrVariable variable = {
        .name = name_copy,
        .id = id,
        .kind = kind,
        .parameter_index = parameter_index,
        .semantic_symbol_index = semantic_symbol_index,
        .span = span
    };

    function->variables[function->variable_count] = variable;
    function->variable_count++;

    *variable_id = id;

    return true;
}

static bool ir_append_instruction(
    IrFunction *function,
    IrInstruction instruction
) {
    if (function->instruction_count == function->instruction_capacity) {
        if (!ir_grow_array(
                (void **)&function->instructions,
                &function->instruction_capacity,
                sizeof(*function->instructions))) {
            return false;
        }
    }

    function->instructions[function->instruction_count] = instruction;
    function->instruction_count++;

    return true;
}

static bool ir_allocate_temp(
    IrFunction *function,
    IrTempId *temp
) {
    if (function->temp_count == IR_NO_TEMP) {
        return false;
    }

    *temp = function->temp_count;
    function->temp_count++;

    return true;
}

static IrInstruction ir_instruction_create(
    IrInstructionKind kind,
    AstSourceSpan span
) {
    IrInstruction instruction = {0};

    instruction.kind = kind;
    instruction.span = span;
    instruction.result = IR_NO_TEMP;
    instruction.variable = IR_NO_VARIABLE;
    instruction.label = IR_NO_LABEL;
    instruction.true_label = IR_NO_LABEL;
    instruction.false_label = IR_NO_LABEL;
    instruction.left.kind = IR_OPERAND_NONE;
    instruction.right.kind = IR_OPERAND_NONE;

    return instruction;
}

static bool ir_find_variable(
    const IrFunction *function,
    size_t semantic_symbol_index,
    IrVariableId *variable_id
) {
    if (function == NULL || variable_id == NULL) {
        return false;
    }

    for (size_t i = 0; i < function->variable_count; i++) {
        if (function->variables[i].kind != IR_VARIABLE_TEMPORARY &&
            function->variables[i].semantic_symbol_index ==
                semantic_symbol_index) {
            *variable_id = function->variables[i].id;
            return true;
        }
    }

    return false;
}

static bool ir_map_unary_operator(
    TokenType token,
    IrUnaryOperator *operator
) {
    if (operator == NULL) {
        return false;
    }

    switch (token) {
        case TOK_PLUS:
            *operator = IR_UNARY_PLUS;
            return true;

        case TOK_MINUS:
            *operator = IR_UNARY_MINUS;
            return true;

        case TOK_BANG:
            *operator = IR_UNARY_LOGICAL_NOT;
            return true;

        default:
            return false;
    }
}

static bool ir_map_binary_operator(
    TokenType token,
    IrBinaryOperator *operator
) {
    if (operator == NULL) {
        return false;
    }

    switch (token) {
        case TOK_PLUS:
            *operator = IR_BINARY_ADD;
            return true;

        case TOK_MINUS:
            *operator = IR_BINARY_SUB;
            return true;

        case TOK_STAR:
            *operator = IR_BINARY_MUL;
            return true;

        case TOK_SLASH:
            *operator = IR_BINARY_DIV;
            return true;

        case TOK_PERCENT:
            *operator = IR_BINARY_REM;
            return true;

        case TOK_LESS:
            *operator = IR_BINARY_LESS;
            return true;

        case TOK_LESS_EQUAL:
            *operator = IR_BINARY_LESS_EQUAL;
            return true;

        case TOK_GREATER:
            *operator = IR_BINARY_GREATER;
            return true;

        case TOK_GREATER_EQUAL:
            *operator = IR_BINARY_GREATER_EQUAL;
            return true;

        case TOK_EQUAL_EQUAL:
            *operator = IR_BINARY_EQUAL;
            return true;

        case TOK_BANG_EQUAL:
            *operator = IR_BINARY_NOT_EQUAL;
            return true;

        default:
            return false;
    }
}

static bool ir_lower_logical_expression(
    const AstExpr *expression,
    const SemanticResult *semantic,
    IrFunction *function,
    IrOperand *operand,
    size_t depth
);

static bool ir_lower_expression(
    const AstExpr *expression,
    const SemanticResult *semantic,
    IrFunction *function,
    IrOperand *operand,
    size_t depth
) {
    if (expression == NULL ||
        semantic == NULL ||
        function == NULL ||
        operand == NULL ||
        depth > IR_MAX_RECURSION_DEPTH) {
        return false;
    }

    AstSourceSpan span = expression->span;
    span.source_path = function->span.source_path;

    if (expression->kind == AST_EXPR_GROUP) {
        return ir_lower_expression(
            expression->as.group.expression,
            semantic,
            function,
            operand,
            depth + 1
        );
    }

    if (expression->kind == AST_EXPR_INTEGER) {
        IrTempId result;

        if (!ir_allocate_temp(function, &result)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_CONST,
            span
        );

        instruction.result = result;
        instruction.left.kind = IR_OPERAND_CONSTANT;
        instruction.left.as.constant = expression->as.integer_value;

        if (!ir_append_instruction(function, instruction)) {
            return false;
        }

        operand->kind = IR_OPERAND_TEMP;
        operand->as.temp = result;

        return true;
    }

    if (expression->kind == AST_EXPR_IDENTIFIER) {
        size_t symbol_index;
        IrVariableId variable_id;
        IrTempId result;

        if (expression->resolved_symbol == NULL ||
            !semantic_result_find_symbol_index(
                semantic,
                expression->resolved_symbol,
                &symbol_index) ||
            !ir_find_variable(
                function,
                symbol_index,
                &variable_id) ||
            !ir_allocate_temp(function, &result)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_LOAD,
            span
        );

        instruction.result = result;
        instruction.variable = variable_id;

        if (!ir_append_instruction(function, instruction)) {
            return false;
        }

        operand->kind = IR_OPERAND_TEMP;
        operand->as.temp = result;

        return true;
    }

    if (expression->kind == AST_EXPR_UNARY) {
        IrUnaryOperator unary_operator;
        IrOperand child_operand;
        IrTempId result;

        if (!ir_map_unary_operator(
                expression->as.unary.operator,
                &unary_operator)) {
            return false;
        }

        if (!ir_lower_expression(
                expression->as.unary.operand,
                semantic,
                function,
                &child_operand,
                depth + 1)) {
            return false;
        }

        if (!ir_allocate_temp(function, &result)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_UNARY,
            span
        );

        instruction.result = result;
        instruction.unary_operator = unary_operator;
        instruction.left = child_operand;

        if (!ir_append_instruction(function, instruction)) {
            return false;
        }

        operand->kind = IR_OPERAND_TEMP;
        operand->as.temp = result;

        return true;
    }

    if (expression->kind == AST_EXPR_BINARY) {
        if (expression->as.binary.operator == TOK_AND_AND ||
            expression->as.binary.operator == TOK_OR_OR) {
            return ir_lower_logical_expression(
                expression,
                semantic,
                function,
                operand,
                depth
            );
        }

        IrBinaryOperator binary_operator;
        IrOperand left_operand;
        IrOperand right_operand;
        IrTempId result;

        if (!ir_map_binary_operator(
                expression->as.binary.operator,
                &binary_operator)) {
            return false;
        }

        if (!ir_lower_expression(
                expression->as.binary.left,
                semantic,
                function,
                &left_operand,
                depth + 1)) {
            return false;
        }

        if (!ir_lower_expression(
                expression->as.binary.right,
                semantic,
                function,
                &right_operand,
                depth + 1)) {
            return false;
        }

        if (!ir_allocate_temp(function, &result)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_BINARY,
            span
        );

        instruction.result = result;
        instruction.binary_operator = binary_operator;
        instruction.left = left_operand;
        instruction.right = right_operand;

        if (!ir_append_instruction(function, instruction)) {
            return false;
        }

        operand->kind = IR_OPERAND_TEMP;
        operand->as.temp = result;

        return true;
    }

    if (expression->kind == AST_EXPR_CALL) {
        const AstExpr *call = expression;
        const SemanticSymbol *callee_symbol =
            call->resolved_symbol;

        size_t argument_count = call->as.call.argument_count;

        if (callee_symbol == NULL ||
            semantic_symbol_kind(callee_symbol) !=
                SEMANTIC_SYMBOL_FUNCTION ||
            semantic_symbol_name(callee_symbol) == NULL ||
            semantic_symbol_parameter_count(callee_symbol) !=
                argument_count ||
            (argument_count > 0 &&
             call->as.call.arguments == NULL)) {
            return false;
        }

        AstType return_type =
            semantic_symbol_type(callee_symbol);

        if ((return_type == AST_TYPE_INT &&
             call->semantic_type != AST_EXPR_TYPE_INT) ||
            (return_type == AST_TYPE_VOID &&
             call->semantic_type != AST_EXPR_TYPE_VOID) ||
            (return_type != AST_TYPE_INT &&
             return_type != AST_TYPE_VOID)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_CALL,
            span
        );

        instruction.callee = ir_copy_string(
            semantic_symbol_name(callee_symbol)
        );

        if (instruction.callee == NULL) {
            return false;
        }

        if (argument_count > 0) {
            if (argument_count >
                SIZE_MAX / sizeof(*instruction.arguments)) {
                free(instruction.callee);
                return false;
            }

            instruction.arguments = malloc(
                argument_count * sizeof(*instruction.arguments)
            );

            if (instruction.arguments == NULL) {
                free(instruction.callee);
                return false;
            }
        }

        instruction.argument_count = argument_count;

        for (size_t i = 0; i < argument_count; i++) {
            AstType parameter_type;

            if (!semantic_symbol_parameter_type(
                    callee_symbol,
                    i,
                    &parameter_type) ||
                parameter_type != AST_TYPE_INT ||
                call->as.call.arguments[i] == NULL ||
                call->as.call.arguments[i]->semantic_type !=
                    AST_EXPR_TYPE_INT ||
                !ir_lower_expression(
                    call->as.call.arguments[i],
                    semantic,
                    function,
                    &instruction.arguments[i],
                    depth + 1)) {
                free(instruction.callee);
                free(instruction.arguments);
                return false;
            }
        }

        if (return_type == AST_TYPE_INT) {
            if (!ir_allocate_temp(function, &instruction.result)) {
                free(instruction.callee);
                free(instruction.arguments);
                return false;
            }
        }

        if (!ir_append_instruction(function, instruction)) {
            free(instruction.callee);
            free(instruction.arguments);
            return false;
        }

        if (return_type == AST_TYPE_INT) {
            operand->kind = IR_OPERAND_TEMP;
            operand->as.temp = instruction.result;
        } else {
            operand->kind = IR_OPERAND_NONE;
        }

        return true;
    }

    if (expression->kind == AST_EXPR_ASSIGNMENT) {
        const AstExpr *target = expression->as.assignment.target;
        const AstExpr *value = expression->as.assignment.value;

        size_t symbol_index;
        IrVariableId variable_id;
        IrOperand value_operand;

        if (target == NULL ||
            value == NULL ||
            target->resolved_symbol == NULL ||
            !semantic_result_find_symbol_index(
                semantic,
                target->resolved_symbol,
                &symbol_index) ||
            !ir_find_variable(
                function,
                symbol_index,
                &variable_id)) {
            return false;
        }

        if (!ir_lower_expression(
                value,
                semantic,
                function,
                &value_operand,
                depth + 1)) {
            return false;
        }

        IrInstruction instruction = ir_instruction_create(
            IR_INST_STORE,
            span
        );

        instruction.variable = variable_id;
        instruction.left = value_operand;

        if (!ir_append_instruction(function, instruction)) {
            return false;
        }

        *operand = value_operand;

        return true;
    }

    return false;
}

static bool ir_lower_return(
    const AstStmt *statement,
    const SemanticResult *semantic,
    IrFunction *function
) {
    AstSourceSpan span = statement->span;
    span.source_path = function->span.source_path;

    IrInstruction instruction = ir_instruction_create(
        IR_INST_RETURN,
        span
    );

    if (function->return_type == IR_TYPE_INT) {
        if (statement->as.return_stmt.expression == NULL) {
            return false;
        }

        if (!ir_lower_expression(
                statement->as.return_stmt.expression,
                semantic,
                function,
                &instruction.left,
                0)) {
            return false;
        }
    } else {
        if (statement->as.return_stmt.expression != NULL) {
            return false;
        }
    }

    return ir_append_instruction(function, instruction);
}

static bool ir_lower_variable_declaration(
    const AstVarDecl *declaration,
    const SemanticResult *semantic,
    IrFunction *function
) {
    if (declaration == NULL ||
        declaration->name == NULL ||
        declaration->symbol == NULL ||
        semantic_symbol_kind(declaration->symbol) !=
            SEMANTIC_SYMBOL_VARIABLE ||
        semantic_symbol_type(declaration->symbol) !=
            declaration->type) {
        return false;
    }

    size_t symbol_index;
    IrVariableId variable_id;

    if (!semantic_result_find_symbol_index(
            semantic,
            declaration->symbol,
            &symbol_index)) {
        return false;
    }

    if (!ir_append_variable(
            function,
            declaration->name,
            IR_VARIABLE_LOCAL,
            IR_NO_INDEX,
            symbol_index,
            declaration->span,
            &variable_id)) {
        return false;
    }

    if (declaration->initializer == NULL) {
        return true;
    }

    IrOperand initializer_operand;

    if (!ir_lower_expression(
            declaration->initializer,
            semantic,
            function,
            &initializer_operand,
            0)) {
        return false;
    }

    AstSourceSpan span = declaration->span;
    span.source_path = function->span.source_path;

    IrInstruction instruction = ir_instruction_create(
        IR_INST_STORE,
        span
    );

    instruction.variable = variable_id;
    instruction.left = initializer_operand;

    return ir_append_instruction(function, instruction);
}


static bool ir_allocate_label(
    IrFunction *function,
    IrLabelId *label
) {
    if (function == NULL ||
        label == NULL ||
        function->label_count >= IR_NO_LABEL) {
        return false;
    }

    *label = (IrLabelId)function->label_count;
    function->label_count++;

    return true;
}

static bool ir_append_label(
    IrFunction *function,
    IrLabelId label,
    AstSourceSpan span
) {
    span.source_path = function->span.source_path;

    IrInstruction instruction = ir_instruction_create(
        IR_INST_LABEL,
        span
    );

    instruction.label = label;

    return ir_append_instruction(function, instruction);
}

static bool ir_append_jump(
    IrFunction *function,
    IrLabelId label,
    AstSourceSpan span
) {
    span.source_path = function->span.source_path;

    IrInstruction instruction = ir_instruction_create(
        IR_INST_JUMP,
        span
    );

    instruction.label = label;

    return ir_append_instruction(function, instruction);
}

static bool ir_append_branch(
    IrFunction *function,
    IrOperand condition,
    IrLabelId true_label,
    IrLabelId false_label,
    AstSourceSpan span
) {
    span.source_path = function->span.source_path;

    IrInstruction instruction = ir_instruction_create(
        IR_INST_BRANCH,
        span
    );

    instruction.left = condition;
    instruction.true_label = true_label;
    instruction.false_label = false_label;

    return ir_append_instruction(function, instruction);
}


static bool ir_lower_logical_expression(
    const AstExpr *expression,
    const SemanticResult *semantic,
    IrFunction *function,
    IrOperand *operand,
    size_t depth
) {
    if (expression == NULL ||
        semantic == NULL ||
        function == NULL ||
        operand == NULL ||
        depth > IR_MAX_RECURSION_DEPTH ||
        expression->kind != AST_EXPR_BINARY) {
        return false;
    }

    TokenType operator = expression->as.binary.operator;

    if (operator != TOK_AND_AND && operator != TOK_OR_OR) {
        return false;
    }

    bool is_and = operator == TOK_AND_AND;

    AstSourceSpan span = expression->span;
    span.source_path = function->span.source_path;

    IrVariableId result_variable;
    IrLabelId right_label;
    IrLabelId short_label;
    IrLabelId join_label;

    if (!ir_append_variable(
            function,
            "$logical_result",
            IR_VARIABLE_TEMPORARY,
            IR_NO_INDEX,
            IR_NO_INDEX,
            span,
            &result_variable)) {
        return false;
    }

    IrOperand left_operand;

    if (!ir_lower_expression(
            expression->as.binary.left,
            semantic,
            function,
            &left_operand,
            depth + 1) ||
        !ir_allocate_label(function, &right_label) ||
        !ir_allocate_label(function, &short_label) ||
        !ir_allocate_label(function, &join_label)) {
        return false;
    }

    if (!ir_append_branch(
            function,
            left_operand,
            is_and ? right_label : short_label,
            is_and ? short_label : right_label,
            span) ||
        !ir_append_label(function, short_label, span)) {
        return false;
    }

    IrTempId short_temp;

    if (!ir_allocate_temp(function, &short_temp)) {
        return false;
    }

    IrInstruction short_constant = ir_instruction_create(
        IR_INST_CONST,
        span
    );

    short_constant.result = short_temp;
    short_constant.left.kind = IR_OPERAND_CONSTANT;
    short_constant.left.as.constant = is_and ? 0 : 1;

    IrInstruction short_store = ir_instruction_create(
        IR_INST_STORE,
        span
    );

    short_store.variable = result_variable;
    short_store.left.kind = IR_OPERAND_TEMP;
    short_store.left.as.temp = short_temp;

    if (!ir_append_instruction(function, short_constant) ||
        !ir_append_instruction(function, short_store) ||
        !ir_append_jump(function, join_label, span) ||
        !ir_append_label(function, right_label, span)) {
        return false;
    }

    IrOperand right_operand;

    if (!ir_lower_expression(
            expression->as.binary.right,
            semantic,
            function,
            &right_operand,
            depth + 1)) {
        return false;
    }

    IrTempId normalized_temp;

    if (!ir_allocate_temp(function, &normalized_temp)) {
        return false;
    }

    IrInstruction normalize = ir_instruction_create(
        IR_INST_BOOL_NORMALIZE,
        span
    );

    normalize.result = normalized_temp;
    normalize.left = right_operand;

    IrInstruction right_store = ir_instruction_create(
        IR_INST_STORE,
        span
    );

    right_store.variable = result_variable;
    right_store.left.kind = IR_OPERAND_TEMP;
    right_store.left.as.temp = normalized_temp;

    if (!ir_append_instruction(function, normalize) ||
        !ir_append_instruction(function, right_store) ||
        !ir_append_jump(function, join_label, span) ||
        !ir_append_label(function, join_label, span)) {
        return false;
    }

    IrTempId result_temp;

    if (!ir_allocate_temp(function, &result_temp)) {
        return false;
    }

    IrInstruction load = ir_instruction_create(
        IR_INST_LOAD,
        span
    );

    load.result = result_temp;
    load.variable = result_variable;

    if (!ir_append_instruction(function, load)) {
        return false;
    }

    operand->kind = IR_OPERAND_TEMP;
    operand->as.temp = result_temp;

    return true;
}

typedef struct {
    IrLabelId break_label;
    IrLabelId continue_label;
} IrLoopContext;

static bool ir_lower_statement(
    const AstStmt *statement,
    const SemanticResult *semantic,
    IrFunction *function,
    const IrLoopContext *loop_context
);

static bool ir_lower_block(
    const AstBlock *block,
    const SemanticResult *semantic,
    IrFunction *function,
    const IrLoopContext *loop_context
) {
    if (block == NULL ||
        semantic == NULL ||
        function == NULL ||
        (block->item_count > 0 && block->items == NULL)) {
        return false;
    }

    for (size_t i = 0; i < block->item_count; i++) {
        const AstBlockItem *item = &block->items[i];

        if (item->kind == AST_BLOCK_ITEM_DECL) {
            if (!ir_lower_variable_declaration(
                    item->as.declaration,
                    semantic,
                    function)) {
                return false;
            }

            continue;
        }

        if (item->kind == AST_BLOCK_ITEM_STMT) {
            if (!ir_lower_statement(
                    item->as.statement,
                    semantic,
                    function,
                    loop_context)) {
                return false;
            }

            continue;
        }

        return false;
    }

    return true;
}

static bool ir_lower_statement(
    const AstStmt *statement,
    const SemanticResult *semantic,
    IrFunction *function,
    const IrLoopContext *loop_context
) {
    if (statement == NULL ||
        semantic == NULL ||
        function == NULL) {
        return false;
    }

    switch (statement->kind) {
        case AST_STMT_EMPTY:
            return true;

        case AST_STMT_EXPR: {
            IrOperand operand;

            return ir_lower_expression(
                statement->as.expression,
                semantic,
                function,
                &operand,
                0
            );
        }

        case AST_STMT_BLOCK:
            return ir_lower_block(
                statement->as.block,
                semantic,
                function,
                loop_context
            );

        case AST_STMT_IF: {
            IrOperand condition;
            IrLabelId then_label;
            IrLabelId else_label;
            IrLabelId end_label;

            if (statement->as.if_stmt.then_branch == NULL ||
                !ir_lower_expression(
                    statement->as.if_stmt.condition,
                    semantic,
                    function,
                    &condition,
                    0) ||
                !ir_allocate_label(function, &then_label) ||
                !ir_allocate_label(function, &end_label)) {
                return false;
            }

            if (statement->as.if_stmt.else_branch != NULL) {
                if (!ir_allocate_label(function, &else_label)) {
                    return false;
                }
            } else {
                else_label = end_label;
            }

            if (!ir_append_branch(
                    function,
                    condition,
                    then_label,
                    else_label,
                    statement->span) ||
                !ir_append_label(
                    function,
                    then_label,
                    statement->as.if_stmt.then_branch->span) ||
                !ir_lower_statement(
                    statement->as.if_stmt.then_branch,
                    semantic,
                    function,
                    loop_context)) {
                return false;
            }

            if (statement->as.if_stmt.else_branch != NULL) {
                if (!ir_append_jump(
                        function,
                        end_label,
                        statement->span) ||
                    !ir_append_label(
                        function,
                        else_label,
                        statement->as.if_stmt.else_branch->span) ||
                    !ir_lower_statement(
                        statement->as.if_stmt.else_branch,
                        semantic,
                        function,
                        loop_context)) {
                    return false;
                }
            }

            return ir_append_label(
                function,
                end_label,
                statement->span
            );
        }

        case AST_STMT_WHILE: {
            const AstExpr *condition_expression =
                statement->as.while_stmt.condition;

            const AstStmt *body_statement =
                statement->as.while_stmt.body;

            IrLabelId condition_label;
            IrLabelId body_label;
            IrLabelId exit_label;

            if (condition_expression == NULL ||
                body_statement == NULL ||
                !ir_allocate_label(function, &condition_label) ||
                !ir_allocate_label(function, &body_label) ||
                !ir_allocate_label(function, &exit_label)) {
                return false;
            }

            IrLoopContext current_loop = {
                .break_label = exit_label,
                .continue_label = condition_label
            };

            if (!ir_append_label(
                    function,
                    condition_label,
                    statement->span)) {
                return false;
            }

            IrOperand condition;

            if (!ir_lower_expression(
                    condition_expression,
                    semantic,
                    function,
                    &condition,
                    0) ||
                !ir_append_branch(
                    function,
                    condition,
                    body_label,
                    exit_label,
                    statement->span) ||
                !ir_append_label(
                    function,
                    body_label,
                    body_statement->span) ||
                !ir_lower_statement(
                    body_statement,
                    semantic,
                    function,
                    &current_loop) ||
                !ir_append_jump(
                    function,
                    condition_label,
                    statement->span) ||
                !ir_append_label(
                    function,
                    exit_label,
                    statement->span)) {
                return false;
            }

            return true;
        }

        case AST_STMT_FOR: {
            const AstForInit *initializer =
                &statement->as.for_stmt.initializer;

            const AstExpr *condition_expression =
                statement->as.for_stmt.condition;

            const AstExpr *update_expression =
                statement->as.for_stmt.update;

            const AstStmt *body_statement =
                statement->as.for_stmt.body;

            IrLabelId condition_label;
            IrLabelId body_label;
            IrLabelId update_label;
            IrLabelId exit_label;

            if (body_statement == NULL ||
                !ir_allocate_label(function, &condition_label) ||
                !ir_allocate_label(function, &body_label) ||
                !ir_allocate_label(function, &update_label) ||
                !ir_allocate_label(function, &exit_label)) {
                return false;
            }

            if (initializer->kind == AST_FOR_INIT_DECL) {
                if (!ir_lower_variable_declaration(
                        initializer->as.declaration,
                        semantic,
                        function)) {
                    return false;
                }
            } else if (initializer->kind == AST_FOR_INIT_EXPR) {
                IrOperand initializer_operand;

                if (!ir_lower_expression(
                        initializer->as.expression,
                        semantic,
                        function,
                        &initializer_operand,
                        0)) {
                    return false;
                }
            } else if (initializer->kind != AST_FOR_INIT_EMPTY) {
                return false;
            }

            IrLoopContext current_loop = {
                .break_label = exit_label,
                .continue_label = update_label
            };

            if (!ir_append_label(
                    function,
                    condition_label,
                    statement->span)) {
                return false;
            }

            IrOperand condition;

            if (condition_expression != NULL) {
                if (!ir_lower_expression(
                        condition_expression,
                        semantic,
                        function,
                        &condition,
                        0)) {
                    return false;
                }
            } else {
                condition.kind = IR_OPERAND_CONSTANT;
                condition.as.constant = 1;
            }

            if (!ir_append_branch(
                    function,
                    condition,
                    body_label,
                    exit_label,
                    statement->span) ||
                !ir_append_label(
                    function,
                    body_label,
                    body_statement->span) ||
                !ir_lower_statement(
                    body_statement,
                    semantic,
                    function,
                    &current_loop) ||
                !ir_append_label(
                    function,
                    update_label,
                    statement->span)) {
                return false;
            }

            if (update_expression != NULL) {
                IrOperand update_operand;

                if (!ir_lower_expression(
                        update_expression,
                        semantic,
                        function,
                        &update_operand,
                        0)) {
                    return false;
                }
            }

            if (!ir_append_jump(
                    function,
                    condition_label,
                    statement->span) ||
                !ir_append_label(
                    function,
                    exit_label,
                    statement->span)) {
                return false;
            }

            return true;
        }

        case AST_STMT_BREAK:
            if (loop_context == NULL) {
                return false;
            }

            return ir_append_jump(
                function,
                loop_context->break_label,
                statement->span
            );

        case AST_STMT_CONTINUE:
            if (loop_context == NULL) {
                return false;
            }

            return ir_append_jump(
                function,
                loop_context->continue_label,
                statement->span
            );

        case AST_STMT_RETURN:
            return ir_lower_return(
                statement,
                semantic,
                function
            );

        default:
            return false;
    }
}

static bool ir_lower_function_body(
    const AstFunction *ast_function,
    const SemanticResult *semantic,
    IrFunction *function
) {
    if (ast_function == NULL || ast_function->body == NULL) {
        return false;
    }

    return ir_lower_block(
        ast_function->body,
        semantic,
        function,
        NULL
    );
}

static bool ir_lower_parameters(
    const AstFunction *ast_function,
    const SemanticResult *semantic,
    IrFunction *function
) {
    if (ast_function->parameter_count > 0) {
        if (ast_function->parameters == NULL ||
            ast_function->parameter_count >
                SIZE_MAX / sizeof(*function->parameter_ids)) {
            return false;
        }

        function->parameter_ids = malloc(
            ast_function->parameter_count *
            sizeof(*function->parameter_ids)
        );

        if (function->parameter_ids == NULL) {
            return false;
        }
    }

    for (size_t i = 0; i < ast_function->parameter_count; i++) {
        const AstParameter *parameter = &ast_function->parameters[i];
        size_t symbol_index;
        IrVariableId variable_id;

        if (parameter->name == NULL ||
            parameter->symbol == NULL ||
            semantic_symbol_kind(parameter->symbol) !=
                SEMANTIC_SYMBOL_PARAMETER ||
            !semantic_result_find_symbol_index(
                semantic,
                parameter->symbol,
                &symbol_index)) {
            return false;
        }

        if (!ir_append_variable(
                function,
                parameter->name,
                IR_VARIABLE_PARAMETER,
                i,
                symbol_index,
                parameter->span,
                &variable_id)) {
            return false;
        }

        function->parameter_ids[i] = variable_id;
        function->parameter_count++;
    }

    return true;
}

static bool ir_lower_function(
    const AstFunction *ast_function,
    const SemanticResult *semantic,
    IrProgram *program
) {
    if (ast_function == NULL ||
        !ast_function->is_definition ||
        ast_function->name == NULL ||
        ast_function->symbol == NULL ||
        !semantic_symbol_is_defined(ast_function->symbol) ||
        semantic_symbol_kind(ast_function->symbol) !=
            SEMANTIC_SYMBOL_FUNCTION ||
        semantic_symbol_type(ast_function->symbol) !=
            ast_function->return_type ||
        semantic_symbol_parameter_count(ast_function->symbol) !=
            ast_function->parameter_count) {
        return false;
    }

    IrFunction *function;

    if (!ir_append_function(program, &function)) {
        return false;
    }

    function->name = ir_copy_string(ast_function->name);

    if (function->name == NULL) {
        return false;
    }

    function->return_type =
        (ast_function->return_type == AST_TYPE_INT)
            ? IR_TYPE_INT
            : IR_TYPE_VOID;

    function->span = ast_function->span;
    function->span.source_path = program->source_path;

    if (!ir_lower_parameters(ast_function, semantic, function)) {
        return false;
    }

    return ir_lower_function_body(
        ast_function,
        semantic,
        function
    );
}

bool ir_lower_program(
    const AstProgram *ast,
    const SemanticResult *semantic,
    IrProgram *program
) {
    if (ast == NULL ||
        semantic == NULL ||
        program == NULL ||
        !semantic->success ||
        (ast->function_count > 0 && ast->functions == NULL)) {
        return false;
    }

    IrProgram lowered;
    ir_program_init(&lowered);

    const char *source_path = "<input>";

    for (size_t i = 0; i < ast->function_count; i++) {
        if (ast->functions[i] != NULL &&
            ast->functions[i]->span.source_path != NULL) {
            source_path = ast->functions[i]->span.source_path;
            break;
        }
    }

    lowered.source_path = ir_copy_string(source_path);

    if (lowered.source_path == NULL) {
        return false;
    }

    for (size_t i = 0; i < ast->function_count; i++) {
        const AstFunction *function = ast->functions[i];

        if (function == NULL) {
            ir_program_free(&lowered);
            return false;
        }

        if (!function->is_definition) {
            continue;
        }

        if (!ir_lower_function(function, semantic, &lowered)) {
            ir_program_free(&lowered);
            return false;
        }
    }

    if (!ir_validate_program(&lowered)) {
        ir_program_free(&lowered);
        return false;
    }

    ir_program_free(program);
    *program = lowered;

    return true;
}


/* IR validation */

static bool ir_validate_operand(
    IrOperand operand,
    const bool *defined,
    size_t temp_count,
    bool allow_none
) {
    switch (operand.kind) {
        case IR_OPERAND_NONE:
            return allow_none;

        case IR_OPERAND_CONSTANT:
            return true;

        case IR_OPERAND_TEMP:
            return operand.as.temp < temp_count &&
                   defined != NULL &&
                   defined[operand.as.temp];

        default:
            return false;
    }
}

static bool ir_validate_result(
    IrTempId result,
    bool *defined,
    size_t temp_count
) {
    if (result == IR_NO_TEMP ||
        result >= temp_count ||
        defined == NULL ||
        defined[result]) {
        return false;
    }

    defined[result] = true;
    return true;
}

static bool ir_validate_variable(
    IrVariableId variable,
    const IrFunction *function
) {
    return variable != IR_NO_VARIABLE &&
           variable < function->variable_count &&
           function->variables[variable].id == variable;
}

static bool ir_validate_function(const IrFunction *function) {
    if (function == NULL ||
        function->name == NULL ||
        function->name[0] == '\0' ||
        (function->return_type != IR_TYPE_INT &&
         function->return_type != IR_TYPE_VOID) ||
        (function->variable_count > 0 &&
         function->variables == NULL) ||
        (function->parameter_count > 0 &&
         function->parameter_ids == NULL) ||
        (function->instruction_count > 0 &&
         function->instructions == NULL) ||
        function->parameter_count > function->variable_count) {
        return false;
    }

    for (size_t i = 0; i < function->variable_count; i++) {
        const IrVariable *variable = &function->variables[i];

        if (variable->name == NULL ||
            variable->name[0] == '\0' ||
            variable->id != i ||
            (variable->kind != IR_VARIABLE_PARAMETER &&
             variable->kind != IR_VARIABLE_LOCAL &&
             variable->kind != IR_VARIABLE_TEMPORARY)) {
            return false;
        }
    }

    for (size_t i = 0; i < function->parameter_count; i++) {
        IrVariableId id = function->parameter_ids[i];

        if (id >= function->variable_count ||
            function->variables[id].kind != IR_VARIABLE_PARAMETER ||
            function->variables[id].parameter_index != i) {
            return false;
        }

        for (size_t j = 0; j < i; j++) {
            if (function->parameter_ids[j] == id) {
                return false;
            }
        }
    }

    for (size_t i = 0; i < function->variable_count; i++) {
        const IrVariable *variable = &function->variables[i];

        if (variable->kind == IR_VARIABLE_PARAMETER &&
            (variable->parameter_index >= function->parameter_count ||
             function->parameter_ids[variable->parameter_index] != i)) {
            return false;
        }
    }

    bool *defined = NULL;
    bool *labels = NULL;

    if (function->temp_count > 0) {
        defined = calloc(function->temp_count, sizeof(*defined));

        if (defined == NULL) {
            return false;
        }
    }

    if (function->label_count > 0) {
        labels = calloc(function->label_count, sizeof(*labels));

        if (labels == NULL) {
            free(defined);
            return false;
        }
    }

    bool valid = true;

    for (size_t i = 0; i < function->instruction_count && valid; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->kind < IR_INST_CONST ||
            instruction->kind > IR_INST_RETURN) {
            valid = false;
            break;
        }

        switch (instruction->kind) {
            case IR_INST_CONST:
                valid =
                    instruction->left.kind == IR_OPERAND_CONSTANT &&
                    ir_validate_result(
                        instruction->result, defined,
                        function->temp_count);
                break;

            case IR_INST_LOAD:
                valid =
                    ir_validate_variable(instruction->variable, function) &&
                    ir_validate_result(
                        instruction->result, defined,
                        function->temp_count);
                break;

            case IR_INST_STORE:
                valid =
                    instruction->result == IR_NO_TEMP &&
                    ir_validate_variable(instruction->variable, function) &&
                    ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false);
                break;

            case IR_INST_UNARY:
                valid =
                    instruction->unary_operator >= IR_UNARY_PLUS &&
                    instruction->unary_operator <= IR_UNARY_LOGICAL_NOT &&
                    ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false) &&
                    ir_validate_result(
                        instruction->result, defined,
                        function->temp_count);
                break;

            case IR_INST_BINARY:
                valid =
                    instruction->binary_operator >= IR_BINARY_ADD &&
                    instruction->binary_operator <= IR_BINARY_NOT_EQUAL &&
                    ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false) &&
                    ir_validate_operand(
                        instruction->right, defined,
                        function->temp_count, false) &&
                    ir_validate_result(
                        instruction->result, defined,
                        function->temp_count);
                break;

            case IR_INST_BOOL_NORMALIZE:
                valid =
                    ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false) &&
                    ir_validate_result(
                        instruction->result, defined,
                        function->temp_count);
                break;

            case IR_INST_CALL:
                valid =
                    instruction->callee != NULL &&
                    instruction->callee[0] != '\0' &&
                    instruction->argument_count <= 6 &&
                    (instruction->argument_count == 0 ||
                     instruction->arguments != NULL);

                for (size_t j = 0;
                     j < instruction->argument_count && valid;
                     j++) {
                    valid = ir_validate_operand(
                        instruction->arguments[j],
                        defined,
                        function->temp_count,
                        false
                    );
                }

                if (valid && instruction->result != IR_NO_TEMP) {
                    valid = ir_validate_result(
                        instruction->result,
                        defined,
                        function->temp_count
                    );
                }
                break;

            case IR_INST_LABEL:
                valid =
                    instruction->result == IR_NO_TEMP &&
                    instruction->label < function->label_count &&
                    labels != NULL &&
                    !labels[instruction->label];

                if (valid) {
                    labels[instruction->label] = true;
                }
                break;

            case IR_INST_JUMP:
                valid =
                    instruction->result == IR_NO_TEMP &&
                    instruction->label < function->label_count;
                break;

            case IR_INST_BRANCH:
                valid =
                    instruction->result == IR_NO_TEMP &&
                    ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false) &&
                    instruction->true_label < function->label_count &&
                    instruction->false_label < function->label_count;
                break;

            case IR_INST_RETURN:
                valid = instruction->result == IR_NO_TEMP;

                if (valid && function->return_type == IR_TYPE_INT) {
                    valid = ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, false);
                } else if (valid) {
                    valid = ir_validate_operand(
                        instruction->left, defined,
                        function->temp_count, true) &&
                        instruction->left.kind == IR_OPERAND_NONE;
                }
                break;

            default:
                valid = false;
                break;
        }
    }

    if (valid) {
        for (size_t i = 0; i < function->temp_count; i++) {
            if (!defined[i]) {
                valid = false;
                break;
            }
        }
    }

    if (valid) {
        for (size_t i = 0; i < function->label_count; i++) {
            if (!labels[i]) {
                valid = false;
                break;
            }
        }
    }

    if (valid) {
        for (size_t i = 0; i < function->instruction_count; i++) {
            const IrInstruction *instruction =
                &function->instructions[i];

            if (instruction->kind == IR_INST_JUMP &&
                !labels[instruction->label]) {
                valid = false;
                break;
            }

            if (instruction->kind == IR_INST_BRANCH &&
                (!labels[instruction->true_label] ||
                 !labels[instruction->false_label])) {
                valid = false;
                break;
            }
        }
    }

    free(defined);
    free(labels);

    return valid;
}

bool ir_validate_program(const IrProgram *program) {
    if (program == NULL ||
        (program->function_count > 0 && program->functions == NULL)) {
        return false;
    }

    for (size_t i = 0; i < program->function_count; i++) {
        if (!ir_validate_function(&program->functions[i])) {
            return false;
        }
    }

    return true;
}
