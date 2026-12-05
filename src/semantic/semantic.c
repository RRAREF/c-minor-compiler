#include "semantic.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SEMANTIC_MAX_PARAMETERS 6

typedef enum {
    SYMBOL_VARIABLE,
    SYMBOL_PARAMETER,
    SYMBOL_FUNCTION
} SymbolKind;

struct SemanticScope {
    SemanticScope *parent;
    SemanticSymbol **symbols;
    size_t symbol_count;
    size_t depth;
    AstSourceSpan span;
};

struct SemanticSymbol {
    char *name;
    SymbolKind kind;
    AstType type;
    SemanticScope *scope;
    AstSourceSpan span;

    size_t parameter_count;
    AstType parameter_types[SEMANTIC_MAX_PARAMETERS];

    bool is_defined;
};

typedef struct {
    SemanticResult *result;
    SemanticScope *scope;
    AstType function_return_type;
    size_t loop_depth;
} SemanticContext;

static char *copy_string(const char *value) {
    if (value == NULL) {
        return NULL;
    }

    size_t length = strlen(value) + 1;
    char *copy = malloc(length);

    if (copy != NULL) {
        memcpy(copy, value, length);
    }

    return copy;
}

static bool append_pointer(
    void ***items,
    size_t *count,
    void *item
) {
    if (*count >= SIZE_MAX / sizeof(void *)) {
        return false;
    }

    void **new_items = realloc(
        *items,
        (*count + 1) * sizeof(void *)
    );

    if (new_items == NULL) {
        return false;
    }

    *items = new_items;
    (*items)[(*count)++] = item;

    return true;
}

static bool add_diagnostic(
    SemanticResult *result,
    SemanticDiagnosticCode code,
    AstSourceSpan span,
    const char *format,
    ...
) {
    if (result == NULL) {
        return false;
    }

    result->success = false;

    va_list args;
    va_start(args, format);

    va_list copy;
    va_copy(copy, args);

    int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);

    if (length < 0) {
        va_end(args);
        return false;
    }

    char *message = malloc((size_t)length + 1);

    if (message == NULL) {
        va_end(args);
        return false;
    }

    vsnprintf(message, (size_t)length + 1, format, args);
    va_end(args);

    if (result->diagnostic_count >=
        SIZE_MAX / sizeof(SemanticDiagnostic)) {
        free(message);
        return false;
    }

    SemanticDiagnostic *items = realloc(
        result->diagnostics,
        (result->diagnostic_count + 1) * sizeof(SemanticDiagnostic)
    );

    if (items == NULL) {
        free(message);
        return false;
    }

    result->diagnostics = items;

    result->diagnostics[result->diagnostic_count++] =
        (SemanticDiagnostic) {
            .code = code,
            .severity = SEMANTIC_SEVERITY_ERROR,
            .message = message,
            .span = span
        };

    return true;
}

static void report_internal_error(
    SemanticResult *result,
    AstSourceSpan span
) {
    (void)add_diagnostic(
        result,
        SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
        span,
        "out of memory during semantic analysis"
    );
}

void semantic_result_init(SemanticResult *result) {
    if (result == NULL) {
        return;
    }

    memset(result, 0, sizeof(*result));
    result->success = true;
}

const char *semantic_diagnostic_code_name(
    SemanticDiagnosticCode code
) {
    switch (code) {
        case SEMANTIC_DIAGNOSTIC_NAME_ERROR:
            return "NAME_ERROR";

        case SEMANTIC_DIAGNOSTIC_TYPE_ERROR:
            return "TYPE_ERROR";

        case SEMANTIC_DIAGNOSTIC_CALL_ERROR:
            return "CALL_ERROR";

        case SEMANTIC_DIAGNOSTIC_RETURN_ERROR:
            return "RETURN_ERROR";

        case SEMANTIC_DIAGNOSTIC_CONTROL_FLOW_ERROR:
            return "CONTROL_FLOW_ERROR";

        case SEMANTIC_DIAGNOSTIC_LIMIT_ERROR:
            return "LIMIT_ERROR";

        case SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR:
            return "INTERNAL_ERROR";
    }

    return "INTERNAL_ERROR";
}

static SemanticScope *create_scope(
    SemanticResult *result,
    SemanticScope *parent,
    AstSourceSpan span
) {
    SemanticScope *scope = calloc(1, sizeof(SemanticScope));

    if (scope == NULL) {
        report_internal_error(result, span);
        return NULL;
    }

    scope->parent = parent;
    scope->span = span;
    scope->depth = parent != NULL ? parent->depth + 1 : 0;

    if (!append_pointer(
            (void ***)&result->scopes,
            &result->scope_count,
            scope
        )) {
        free(scope);
        report_internal_error(result, span);
        return NULL;
    }

    return scope;
}

static SemanticSymbol *create_symbol(
    SemanticResult *result,
    const char *name,
    SymbolKind kind,
    AstType type,
    SemanticScope *scope,
    AstSourceSpan span
) {
    SemanticSymbol *symbol = calloc(1, sizeof(SemanticSymbol));

    if (symbol == NULL) {
        report_internal_error(result, span);
        return NULL;
    }

    symbol->name = copy_string(name);
    symbol->kind = kind;
    symbol->type = type;
    symbol->scope = scope;
    symbol->span = span;

    if (symbol->name == NULL ||
        !append_pointer(
            (void ***)&result->symbols,
            &result->symbol_count,
            symbol
        )) {
        free(symbol->name);
        free(symbol);
        report_internal_error(result, span);
        return NULL;
    }

    return symbol;
}

static SemanticSymbol *find_function(
    const SemanticResult *result,
    const char *name
) {
    for (size_t i = 0; i < result->symbol_count; i++) {
        SemanticSymbol *symbol = result->symbols[i];

        if (symbol->kind == SYMBOL_FUNCTION &&
            strcmp(symbol->name, name) == 0) {
            return symbol;
        }
    }

    return NULL;
}

static SemanticSymbol *find_in_scope(
    const SemanticScope *scope,
    const char *name
) {
    if (scope == NULL) {
        return NULL;
    }

    for (size_t i = 0; i < scope->symbol_count; i++) {
        SemanticSymbol *symbol = scope->symbols[i];

        if (strcmp(symbol->name, name) == 0) {
            return symbol;
        }
    }

    return NULL;
}

static SemanticSymbol *resolve_variable(
    const SemanticScope *scope,
    const char *name
) {
    for (const SemanticScope *current = scope;
         current != NULL;
         current = current->parent) {
        SemanticSymbol *symbol = find_in_scope(current, name);

        if (symbol != NULL) {
            return symbol;
        }
    }

    return NULL;
}

static bool add_to_scope(
    SemanticResult *result,
    SemanticScope *scope,
    SemanticSymbol *symbol
) {
    if (!append_pointer(
            (void ***)&scope->symbols,
            &scope->symbol_count,
            symbol
        )) {
        report_internal_error(result, symbol->span);
        return false;
    }

    return true;
}

static SemanticSymbol *declare_variable(
    SemanticContext *context,
    const char *name,
    SymbolKind kind,
    AstType type,
    AstSourceSpan span
) {
    const SemanticSymbol *earlier = find_in_scope(context->scope, name);

    if (earlier != NULL) {
        (void)add_diagnostic(
            context->result,
            SEMANTIC_DIAGNOSTIC_NAME_ERROR,
            span,
            "duplicate declaration of '%s' in the same scope "
            "(previous declaration at line %zu, column %zu)",
            name,
            earlier->span.start.line,
            earlier->span.start.column
        );
        return NULL;
    }

    SemanticSymbol *symbol = create_symbol(
        context->result,
        name,
        kind,
        type,
        context->scope,
        span
    );

    if (symbol == NULL) {
        return NULL;
    }

    if (!add_to_scope(context->result, context->scope, symbol)) {
        return NULL;
    }

    return symbol;
}

static bool require_integer(
    SemanticContext *context,
    AstExpr *expression,
    const char *usage
) {
    if (expression == NULL) {
        return false;
    }

    if (expression->semantic_type == AST_EXPR_TYPE_VOID) {
        (void)add_diagnostic(
            context->result,
            SEMANTIC_DIAGNOSTIC_TYPE_ERROR,
            expression->span,
            "void expression cannot be used as %s",
            usage
        );
        return false;
    }

    return expression->semantic_type == AST_EXPR_TYPE_INT;
}

static AstExprType analyze_expression(
    SemanticContext *context,
    AstExpr *expression
);

static AstExprType analyze_expression(
    SemanticContext *context,
    AstExpr *expression
) {
    if (expression == NULL) {
        return AST_EXPR_TYPE_UNKNOWN;
    }

    expression->semantic_type = AST_EXPR_TYPE_UNKNOWN;
    expression->is_modifiable_lvalue = false;
    expression->resolved_symbol = NULL;

    switch (expression->kind) {
        case AST_EXPR_INTEGER:
            expression->semantic_type = AST_EXPR_TYPE_INT;
            break;

        case AST_EXPR_IDENTIFIER: {
            SemanticSymbol *symbol = resolve_variable(
                context->scope,
                expression->as.identifier
            );

            if (symbol == NULL) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_NAME_ERROR,
                    expression->span,
                    "undeclared variable '%s'",
                    expression->as.identifier
                );
                break;
            }

            expression->resolved_symbol = symbol;
            expression->semantic_type = AST_EXPR_TYPE_INT;
            expression->is_modifiable_lvalue = true;
            break;
        }

        case AST_EXPR_GROUP: {
            AstExpr *inner = expression->as.group.expression;
            AstExprType type = analyze_expression(context, inner);

            expression->semantic_type = type;
            expression->is_modifiable_lvalue =
                inner != NULL && inner->is_modifiable_lvalue;
            expression->resolved_symbol =
                inner != NULL ? inner->resolved_symbol : NULL;
            break;
        }

        case AST_EXPR_UNARY: {
            AstExpr *operand = expression->as.unary.operand;
            AstExprType type = analyze_expression(context, operand);

            if (type == AST_EXPR_TYPE_INT) {
                expression->semantic_type = AST_EXPR_TYPE_INT;
            } else if (type == AST_EXPR_TYPE_VOID) {
                (void)require_integer(
                    context, operand, "a unary operator"
                );
            }
            break;
        }

        case AST_EXPR_BINARY: {
            AstExpr *left = expression->as.binary.left;
            AstExpr *right = expression->as.binary.right;

            AstExprType left_type = analyze_expression(context, left);
            AstExprType right_type = analyze_expression(context, right);

            bool left_valid = left_type == AST_EXPR_TYPE_INT;
            bool right_valid = right_type == AST_EXPR_TYPE_INT;

            if (left_type == AST_EXPR_TYPE_VOID) {
                (void)require_integer(context, left, "a binary operator");
            }

            if (right_type == AST_EXPR_TYPE_VOID) {
                (void)require_integer(context, right, "a binary operator");
            }

            if (left_valid && right_valid) {
                expression->semantic_type = AST_EXPR_TYPE_INT;
            }
            break;
        }

        case AST_EXPR_ASSIGNMENT: {
            AstExpr *target = expression->as.assignment.target;
            AstExpr *value = expression->as.assignment.value;

            AstExprType target_type = analyze_expression(context, target);
            AstExprType value_type = analyze_expression(context, value);

            if (!target->is_modifiable_lvalue) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_TYPE_ERROR,
                    target->span,
                    "assignment target is not a modifiable variable"
                );
            }

            if (target_type == AST_EXPR_TYPE_VOID) {
                (void)require_integer(
                    context, target, "an assignment target"
                );
            }

            if (value_type == AST_EXPR_TYPE_VOID) {
                (void)require_integer(
                    context, value, "an assignment value"
                );
            }

            if (target_type == AST_EXPR_TYPE_INT &&
                target->is_modifiable_lvalue &&
                value_type == AST_EXPR_TYPE_INT) {
                expression->semantic_type = AST_EXPR_TYPE_INT;
            }
            break;
        }

        case AST_EXPR_CALL: {
            SemanticSymbol *function = find_function(
                context->result,
                expression->as.call.callee
            );

            for (size_t i = 0;
                 i < expression->as.call.argument_count;
                 i++) {
                AstExpr *argument = expression->as.call.arguments[i];
                AstExprType argument_type =
                    analyze_expression(context, argument);

                if (argument_type == AST_EXPR_TYPE_VOID) {
                    (void)require_integer(
                        context, argument, "a function argument"
                    );
                }
            }

            if (resolve_variable(context->scope,
                                 expression->as.call.callee) != NULL) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_CALL_ERROR,
                    expression->span,
                    "'%s' is a variable here and cannot be called",
                    expression->as.call.callee
                );
                break;
            }

            if (function == NULL) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_NAME_ERROR,
                    expression->span,
                    "function '%s' has not been declared",
                    expression->as.call.callee
                );
                break;
            }

            expression->resolved_symbol = function;

            if (expression->as.call.argument_count !=
                function->parameter_count) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_CALL_ERROR,
                    expression->span,
                    "function '%s' expects %zu argument(s), but %zu provided",
                    function->name,
                    function->parameter_count,
                    expression->as.call.argument_count
                );
                break;
            }

            bool arguments_valid = true;

            for (size_t i = 0;
                 i < expression->as.call.argument_count;
                 i++) {
                AstExpr *argument = expression->as.call.arguments[i];

                if (argument->semantic_type != AST_EXPR_TYPE_INT) {
                    arguments_valid = false;
                }
            }

            if (!arguments_valid) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_CALL_ERROR,
                    expression->span,
                    "all arguments to '%s' must have type int",
                    function->name
                );
                break;
            }

            expression->semantic_type =
                function->type == AST_TYPE_INT
                    ? AST_EXPR_TYPE_INT
                    : AST_EXPR_TYPE_VOID;
            break;
        }
    }

    return expression->semantic_type;
}

static void analyze_declaration(
    SemanticContext *context,
    AstVarDecl *declaration
) {
    if (declaration == NULL) {
        return;
    }

    SemanticSymbol *symbol = declare_variable(
        context,
        declaration->name,
        SYMBOL_VARIABLE,
        declaration->type,
        declaration->span
    );

    declaration->symbol = symbol;

    if (declaration->initializer != NULL) {
        AstExprType type = analyze_expression(
            context,
            declaration->initializer
        );

        if (type == AST_EXPR_TYPE_VOID) {
            (void)require_integer(
                context,
                declaration->initializer,
                "a variable initializer"
            );
        }
    }
}

static void analyze_statement(
    SemanticContext *context,
    AstStmt *statement
);

static void analyze_block_contents(
    SemanticContext *context,
    AstBlock *block
) {
    if (block == NULL) {
        return;
    }

    for (size_t i = 0; i < block->item_count; i++) {
        AstBlockItem *item = &block->items[i];

        if (item->kind == AST_BLOCK_ITEM_DECL) {
            analyze_declaration(context, item->as.declaration);
        } else {
            analyze_statement(context, item->as.statement);
        }
    }
}

static void analyze_statement(
    SemanticContext *context,
    AstStmt *statement
) {
    if (statement == NULL) {
        return;
    }

    switch (statement->kind) {
        case AST_STMT_EMPTY:
            break;

        case AST_STMT_EXPR:
            (void)analyze_expression(
                context,
                statement->as.expression
            );
            break;

        case AST_STMT_BLOCK: {
            SemanticScope *previous_scope = context->scope;
            SemanticScope *scope = create_scope(
                context->result,
                previous_scope,
                statement->span
            );

            if (scope != NULL) {
                context->scope = scope;
                analyze_block_contents(context, statement->as.block);
                context->scope = previous_scope;
            }
            break;
        }

        case AST_STMT_IF: {
            AstExpr *condition = statement->as.if_stmt.condition;

            (void)analyze_expression(context, condition);
            (void)require_integer(context, condition, "an if condition");

            analyze_statement(
                context,
                statement->as.if_stmt.then_branch
            );

            analyze_statement(
                context,
                statement->as.if_stmt.else_branch
            );
            break;
        }

        case AST_STMT_WHILE: {
            AstExpr *condition = statement->as.while_stmt.condition;

            (void)analyze_expression(context, condition);
            (void)require_integer(context, condition, "a while condition");

            context->loop_depth++;
            analyze_statement(context, statement->as.while_stmt.body);
            context->loop_depth--;
            break;
        }

        case AST_STMT_FOR: {
            SemanticScope *previous_scope = context->scope;
            SemanticScope *for_scope = create_scope(
                context->result,
                previous_scope,
                statement->span
            );

            if (for_scope == NULL) {
                break;
            }

            context->scope = for_scope;

            AstForInit *initializer =
                &statement->as.for_stmt.initializer;

            if (initializer->kind == AST_FOR_INIT_DECL) {
                analyze_declaration(
                    context,
                    initializer->as.declaration
                );
            } else if (initializer->kind == AST_FOR_INIT_EXPR) {
                (void)analyze_expression(
                    context,
                    initializer->as.expression
                );
            }

            if (statement->as.for_stmt.condition != NULL) {
                AstExpr *condition = statement->as.for_stmt.condition;

                (void)analyze_expression(context, condition);
                (void)require_integer(
                    context, condition, "a for condition"
                );
            }

            if (statement->as.for_stmt.update != NULL) {
                (void)analyze_expression(
                    context,
                    statement->as.for_stmt.update
                );
            }

            context->loop_depth++;
            analyze_statement(context, statement->as.for_stmt.body);
            context->loop_depth--;

            context->scope = previous_scope;
            break;
        }

        case AST_STMT_BREAK:
        case AST_STMT_CONTINUE:
            if (context->loop_depth == 0) {
                (void)add_diagnostic(
                    context->result,
                    SEMANTIC_DIAGNOSTIC_CONTROL_FLOW_ERROR,
                    statement->span,
                    "'%s' is only allowed inside a loop",
                    statement->kind == AST_STMT_BREAK
                        ? "break" : "continue"
                );
            }
            break;

        case AST_STMT_RETURN: {
            AstExpr *expression =
                statement->as.return_stmt.expression;

            if (context->function_return_type == AST_TYPE_INT) {
                if (expression == NULL) {
                    (void)add_diagnostic(
                        context->result,
                        SEMANTIC_DIAGNOSTIC_RETURN_ERROR,
                        statement->span,
                        "int function must return an int expression"
                    );
                } else {
                    AstExprType type =
                        analyze_expression(context, expression);

                    if (type == AST_EXPR_TYPE_VOID) {
                        (void)require_integer(
                            context,
                            expression,
                            "an int return value"
                        );
                    }
                }
            } else {
                if (expression != NULL) {
                    (void)analyze_expression(context, expression);

                    (void)add_diagnostic(
                        context->result,
                        SEMANTIC_DIAGNOSTIC_RETURN_ERROR,
                        statement->span,
                        "void function cannot return a value"
                    );
                }
            }
            break;
        }
    }
}

static bool function_signature_matches(
    const SemanticSymbol *symbol,
    const AstFunction *function
) {
    if (symbol->type != function->return_type ||
        symbol->parameter_count != function->parameter_count) {
        return false;
    }

    for (size_t i = 0; i < function->parameter_count; i++) {
        if (symbol->parameter_types[i] != AST_TYPE_INT) {
            return false;
        }
    }

    return true;
}

static SemanticSymbol *register_function(
    SemanticResult *result,
    AstFunction *function
) {
    SemanticSymbol *symbol = find_function(result, function->name);
    bool compatible = true;

    if (symbol == NULL) {
        symbol = create_symbol(
            result,
            function->name,
            SYMBOL_FUNCTION,
            function->return_type,
            NULL,
            function->span
        );

        if (symbol == NULL) {
            return NULL;
        }

        symbol->parameter_count = function->parameter_count;

        for (size_t i = 0; i < function->parameter_count; i++) {
            symbol->parameter_types[i] = AST_TYPE_INT;
        }
    } else {
        compatible = function_signature_matches(symbol, function);

        if (!compatible) {
            (void)add_diagnostic(
                result,
                SEMANTIC_DIAGNOSTIC_TYPE_ERROR,
                function->span,
                "conflicting declaration of function '%s'",
                function->name
            );
        }
    }

    if (function->is_definition && compatible) {
        if (symbol->is_defined) {
            (void)add_diagnostic(
                result,
                SEMANTIC_DIAGNOSTIC_NAME_ERROR,
                function->span,
                "function '%s' has more than one definition",
                function->name
            );
        } else {
            symbol->is_defined = true;
        }
    }

    function->symbol = symbol;
    return symbol;
}

static void analyze_function_definition(
    SemanticResult *result,
    AstFunction *function
) {
    SemanticContext context = {
        .result = result,
        .scope = NULL,
        .function_return_type = function->return_type,
        .loop_depth = 0
    };

    context.scope = create_scope(result, NULL, function->span);

    if (context.scope == NULL) {
        return;
    }

    for (size_t i = 0; i < function->parameter_count; i++) {
        AstParameter *parameter = &function->parameters[i];

        if (parameter->name == NULL) {
            continue;
        }

        parameter->symbol = declare_variable(
            &context,
            parameter->name,
            SYMBOL_PARAMETER,
            AST_TYPE_INT,
            parameter->span
        );
    }

    AstBlock *body = function->body;

    if (body != NULL) {
        analyze_block_contents(&context, body);

        if (function->return_type == AST_TYPE_INT) {
            bool has_final_return = false;

            if (body->item_count > 0) {
                AstBlockItem *last =
                    &body->items[body->item_count - 1];

                has_final_return =
                    last->kind == AST_BLOCK_ITEM_STMT &&
                    last->as.statement != NULL &&
                    last->as.statement->kind == AST_STMT_RETURN &&
                    last->as.statement->as.return_stmt.expression != NULL;
            }

            if (!has_final_return) {
                (void)add_diagnostic(
                    result,
                    SEMANTIC_DIAGNOSTIC_RETURN_ERROR,
                    body->span,
                    "int function '%s' must end with a top-level return expression",
                    function->name
                );
            }
        }
    }
}

/* Definitions get this check from their parameter scope. */
static void check_prototype_parameters(
    SemanticResult *result,
    const AstFunction *function
) {
    for (size_t i = 1; i < function->parameter_count; i++) {
        const char *name = function->parameters[i].name;

        for (size_t j = 0; name != NULL && j < i; j++) {
            if (function->parameters[j].name != NULL &&
                strcmp(name, function->parameters[j].name) == 0) {
                (void)add_diagnostic(
                    result,
                    SEMANTIC_DIAGNOSTIC_NAME_ERROR,
                    function->parameters[i].span,
                    "duplicate parameter name '%s'",
                    name
                );
                break;
            }
        }
    }
}

static void validate_main(
    SemanticResult *result,
    const AstProgram *program
) {
    size_t main_definitions = 0;

    for (size_t i = 0; i < program->function_count; i++) {
        const AstFunction *function = program->functions[i];

        if (function == NULL || function->name == NULL) {
            continue;
        }

        if (strcmp(function->name, "main") != 0) {
            continue;
        }

        if (function->return_type != AST_TYPE_INT ||
            function->parameter_count != 0) {
            (void)add_diagnostic(
                result,
                SEMANTIC_DIAGNOSTIC_TYPE_ERROR,
                function->span,
                "main must have signature int main(void)"
            );
        }

        if (function->is_definition) {
            main_definitions++;
        }
    }

    if (main_definitions == 0) {
        (void)add_diagnostic(
            result,
            SEMANTIC_DIAGNOSTIC_NAME_ERROR,
            (AstSourceSpan){0},
            "program must define int main(void)"
        );
    } else if (main_definitions > 1) {
        (void)add_diagnostic(
            result,
            SEMANTIC_DIAGNOSTIC_NAME_ERROR,
            (AstSourceSpan){0},
            "program must contain exactly one main definition"
        );
    }
}

bool semantic_analyze(
    AstProgram *program,
    SemanticResult *result
) {
    if (program == NULL || result == NULL) {
        return false;
    }

    semantic_result_init(result);

    if (program->function_count > 0 && program->functions == NULL) {
        (void)add_diagnostic(
            result,
            SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
            (AstSourceSpan){0},
            "AST function array is missing"
        );
        return result->success;
    }

    /*
     * Process functions in source order.
     * Register each declaration before analyzing its own body.
     */
    for (size_t i = 0; i < program->function_count; i++) {
        AstFunction *function = program->functions[i];

        if (function == NULL || function->name == NULL) {
            (void)add_diagnostic(
                result,
                SEMANTIC_DIAGNOSTIC_INTERNAL_ERROR,
                (AstSourceSpan){0},
                "invalid function node in AST"
            );
            continue;
        }

        if (!function->is_definition) {
            check_prototype_parameters(result, function);
        }

        SemanticSymbol *symbol = register_function(result, function);

        if (symbol == NULL) {
            continue;
        }

        if (function->is_definition) {
            analyze_function_definition(result, function);
        }
    }

    for (size_t i = 0; i < result->symbol_count; i++) {
        SemanticSymbol *symbol = result->symbols[i];

        if (symbol->kind == SYMBOL_FUNCTION && !symbol->is_defined) {
            (void)add_diagnostic(
                result,
                SEMANTIC_DIAGNOSTIC_NAME_ERROR,
                symbol->span,
                "function '%s' was declared but never defined",
                symbol->name
            );
        }
    }

    validate_main(result, program);

    return result->success;
}

void semantic_result_free(SemanticResult *result) {
    if (result == NULL) {
        return;
    }

    for (size_t i = 0; i < result->symbol_count; i++) {
        SemanticSymbol *symbol = result->symbols[i];

        if (symbol != NULL) {
            free(symbol->name);
            free(symbol);
        }
    }

    for (size_t i = 0; i < result->scope_count; i++) {
        SemanticScope *scope = result->scopes[i];

        if (scope != NULL) {
            free(scope->symbols);
            free(scope);
        }
    }

    for (size_t i = 0; i < result->diagnostic_count; i++) {
        free(result->diagnostics[i].message);
    }

    free(result->symbols);
    free(result->scopes);
    free(result->diagnostics);

    memset(result, 0, sizeof(*result));
}

/* Public semantic result inspection API. */

size_t semantic_result_symbol_count(
    const SemanticResult *result
) {
    return result != NULL ? result->symbol_count : 0;
}

const SemanticSymbol *semantic_result_symbol_at(
    const SemanticResult *result,
    size_t index
) {
    if (result == NULL || index >= result->symbol_count) {
        return NULL;
    }

    return result->symbols[index];
}

size_t semantic_result_scope_count(
    const SemanticResult *result
) {
    return result != NULL ? result->scope_count : 0;
}

const SemanticScope *semantic_result_scope_at(
    const SemanticResult *result,
    size_t index
) {
    if (result == NULL || index >= result->scope_count) {
        return NULL;
    }

    return result->scopes[index];
}

/* Public symbol inspection API. */

const char *semantic_symbol_name(
    const SemanticSymbol *symbol
) {
    return symbol != NULL ? symbol->name : NULL;
}

SemanticSymbolKind semantic_symbol_kind(
    const SemanticSymbol *symbol
) {
    if (symbol == NULL) {
        return SEMANTIC_SYMBOL_VARIABLE;
    }

    switch (symbol->kind) {
        case SYMBOL_VARIABLE:
            return SEMANTIC_SYMBOL_VARIABLE;

        case SYMBOL_PARAMETER:
            return SEMANTIC_SYMBOL_PARAMETER;

        case SYMBOL_FUNCTION:
            return SEMANTIC_SYMBOL_FUNCTION;
    }

    return SEMANTIC_SYMBOL_VARIABLE;
}

const char *semantic_symbol_kind_name(
    SemanticSymbolKind kind
) {
    switch (kind) {
        case SEMANTIC_SYMBOL_VARIABLE:
            return "VARIABLE";

        case SEMANTIC_SYMBOL_PARAMETER:
            return "PARAMETER";

        case SEMANTIC_SYMBOL_FUNCTION:
            return "FUNCTION";
    }

    return "UNKNOWN";
}

AstType semantic_symbol_type(
    const SemanticSymbol *symbol
) {
    return symbol != NULL ? symbol->type : AST_TYPE_INT;
}

const SemanticScope *semantic_symbol_scope(
    const SemanticSymbol *symbol
) {
    return symbol != NULL ? symbol->scope : NULL;
}

AstSourceSpan semantic_symbol_span(
    const SemanticSymbol *symbol
) {
    return symbol != NULL ? symbol->span : (AstSourceSpan){0};
}

size_t semantic_symbol_parameter_count(
    const SemanticSymbol *symbol
) {
    if (symbol == NULL || symbol->kind != SYMBOL_FUNCTION) {
        return 0;
    }

    return symbol->parameter_count;
}

bool semantic_symbol_parameter_type(
    const SemanticSymbol *symbol,
    size_t index,
    AstType *type
) {
    if (symbol == NULL ||
        symbol->kind != SYMBOL_FUNCTION ||
        type == NULL ||
        index >= symbol->parameter_count) {
        return false;
    }

    *type = symbol->parameter_types[index];
    return true;
}

bool semantic_symbol_is_defined(
    const SemanticSymbol *symbol
) {
    return symbol != NULL &&
           symbol->kind == SYMBOL_FUNCTION &&
           symbol->is_defined;
}

bool semantic_result_find_symbol_index(
    const SemanticResult *result,
    const SemanticSymbol *symbol,
    size_t *index
) {
    if (result == NULL || symbol == NULL || index == NULL) {
        return false;
    }

    for (size_t i = 0; i < result->symbol_count; i++) {
        if (result->symbols[i] == symbol) {
            *index = i;
            return true;
        }
    }

    return false;
}

/* Public scope inspection API. */

const SemanticScope *semantic_scope_parent(
    const SemanticScope *scope
) {
    return scope != NULL ? scope->parent : NULL;
}

size_t semantic_scope_depth(
    const SemanticScope *scope
) {
    return scope != NULL ? scope->depth : 0;
}

AstSourceSpan semantic_scope_span(
    const SemanticScope *scope
) {
    return scope != NULL ? scope->span : (AstSourceSpan){0};
}

size_t semantic_scope_symbol_count(
    const SemanticScope *scope
) {
    return scope != NULL ? scope->symbol_count : 0;
}

const SemanticSymbol *semantic_scope_symbol_at(
    const SemanticScope *scope,
    size_t index
) {
    if (scope == NULL || index >= scope->symbol_count) {
        return NULL;
    }

    return scope->symbols[index];
}
