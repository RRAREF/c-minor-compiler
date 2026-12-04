#include "semantic_dump.h"

#include <stdbool.h>
#include <stddef.h>

static bool find_scope_index(
    const SemanticResult *result,
    const SemanticScope *scope,
    size_t *index
) {
    if (result == NULL || scope == NULL || index == NULL) {
        return false;
    }

    for (size_t i = 0; i < semantic_result_scope_count(result); i++) {
        if (semantic_result_scope_at(result, i) == scope) {
            *index = i;
            return true;
        }
    }

    return false;
}

static bool print_symbol_reference(
    FILE *output,
    const SemanticResult *result,
    const SemanticSymbol *symbol
) {
    size_t index = 0;

    if (symbol == NULL ||
        !semantic_result_find_symbol_index(result, symbol, &index)) {
        return fprintf(output, "unresolved") >= 0;
    }

    return fprintf(output, "S%zu", index) >= 0;
}

static bool print_location(FILE *output, AstSourceSpan span) {
    const char *path = span.source_path != NULL
        ? span.source_path
        : "<unknown>";

    return fprintf(
        output,
        "%s:%zu:%zu",
        path,
        span.start.line,
        span.start.column
    ) >= 0;
}

static const char *type_name(AstType type) {
    switch (type) {
        case AST_TYPE_INT:
            return "int";

        case AST_TYPE_VOID:
            return "void";
    }

    return "unknown";
}

static bool dump_expression(
    FILE *output,
    const AstExpr *expression,
    const SemanticResult *result
);

static bool dump_declaration(
    FILE *output,
    const AstVarDecl *declaration,
    const SemanticResult *result
) {
    if (declaration == NULL) {
        return true;
    }

    if (fprintf(output, "  declaration %s -> ",
                declaration->name != NULL ? declaration->name : "<null>") < 0 ||
        !print_symbol_reference(output, result, declaration->symbol) ||
        fprintf(output, " at ") < 0 ||
        !print_location(output, declaration->span) ||
        fputc('\n', output) == EOF) {
        return false;
    }

    return dump_expression(output, declaration->initializer, result);
}

static bool dump_expression(
    FILE *output,
    const AstExpr *expression,
    const SemanticResult *result
) {
    if (expression == NULL) {
        return true;
    }

    switch (expression->kind) {
        case AST_EXPR_INTEGER:
            return true;

        case AST_EXPR_IDENTIFIER:
            if (fprintf(
                    output,
                    "  identifier %s -> ",
                    expression->as.identifier != NULL
                        ? expression->as.identifier
                        : "<null>"
                ) < 0 ||
                !print_symbol_reference(
                    output, result, expression->resolved_symbol
                ) ||
                fprintf(output, " at ") < 0 ||
                !print_location(output, expression->span) ||
                fputc('\n', output) == EOF) {
                return false;
            }
            return true;

        case AST_EXPR_GROUP:
            return dump_expression(
                output, expression->as.group.expression, result
            );

        case AST_EXPR_UNARY:
            return dump_expression(
                output, expression->as.unary.operand, result
            );

        case AST_EXPR_BINARY:
            return dump_expression(
                       output, expression->as.binary.left, result
                   ) &&
                   dump_expression(
                       output, expression->as.binary.right, result
                   );

        case AST_EXPR_ASSIGNMENT:
            return dump_expression(
                       output, expression->as.assignment.target, result
                   ) &&
                   dump_expression(
                       output, expression->as.assignment.value, result
                   );

        case AST_EXPR_CALL:
            if (fprintf(
                    output,
                    "  call %s -> ",
                    expression->as.call.callee != NULL
                        ? expression->as.call.callee
                        : "<null>"
                ) < 0 ||
                !print_symbol_reference(
                    output, result, expression->resolved_symbol
                ) ||
                fprintf(output, " at ") < 0 ||
                !print_location(output, expression->span) ||
                fputc('\n', output) == EOF) {
                return false;
            }

            for (size_t i = 0;
                 i < expression->as.call.argument_count;
                 i++) {
                if (expression->as.call.arguments == NULL ||
                    !dump_expression(
                        output,
                        expression->as.call.arguments[i],
                        result
                    )) {
                    return false;
                }
            }
            return true;
    }

    return true;
}

static bool dump_block(
    FILE *output,
    const AstBlock *block,
    const SemanticResult *result
);

static bool dump_statement(
    FILE *output,
    const AstStmt *statement,
    const SemanticResult *result
) {
    if (statement == NULL) {
        return true;
    }

    switch (statement->kind) {
        case AST_STMT_EMPTY:
        case AST_STMT_BREAK:
        case AST_STMT_CONTINUE:
            return true;

        case AST_STMT_EXPR:
            return dump_expression(
                output, statement->as.expression, result
            );

        case AST_STMT_BLOCK:
            return dump_block(
                output, statement->as.block, result
            );

        case AST_STMT_IF:
            return dump_expression(
                       output, statement->as.if_stmt.condition, result
                   ) &&
                   dump_statement(
                       output, statement->as.if_stmt.then_branch, result
                   ) &&
                   dump_statement(
                       output, statement->as.if_stmt.else_branch, result
                   );

        case AST_STMT_WHILE:
            return dump_expression(
                       output, statement->as.while_stmt.condition, result
                   ) &&
                   dump_statement(
                       output, statement->as.while_stmt.body, result
                   );

        case AST_STMT_FOR:
            if (statement->as.for_stmt.initializer.kind ==
                AST_FOR_INIT_DECL) {
                if (!dump_declaration(
                    output,
                    statement->as.for_stmt.initializer.as.declaration,
                    result
                )) {
                    return false;
                }
            } else if (statement->as.for_stmt.initializer.kind ==
                       AST_FOR_INIT_EXPR) {
                if (!dump_expression(
                    output,
                    statement->as.for_stmt.initializer.as.expression,
                    result
                )) {
                    return false;
                }
            }

            return dump_expression(
                       output, statement->as.for_stmt.condition, result
                   ) &&
                   dump_expression(
                       output, statement->as.for_stmt.update, result
                   ) &&
                   dump_statement(
                       output, statement->as.for_stmt.body, result
                   );

        case AST_STMT_RETURN:
            return dump_expression(
                output, statement->as.return_stmt.expression, result
            );
    }

    return true;
}

static bool dump_block(
    FILE *output,
    const AstBlock *block,
    const SemanticResult *result
) {
    if (block == NULL) {
        return true;
    }

    for (size_t i = 0; i < block->item_count; i++) {
        const AstBlockItem *item = &block->items[i];

        if (item->kind == AST_BLOCK_ITEM_DECL) {
            if (!dump_declaration(
                output, item->as.declaration, result
            )) {
                return false;
            }
        } else if (item->kind == AST_BLOCK_ITEM_STMT) {
            if (!dump_statement(
                output, item->as.statement, result
            )) {
                return false;
            }
        }
    }

    return true;
}

static bool dump_resolutions(
    FILE *output,
    const AstProgram *program,
    const SemanticResult *result
) {
    if (fprintf(output, "\n[RESOLUTIONS]\n") < 0) {
        return false;
    }

    for (size_t i = 0; i < program->function_count; i++) {
        const AstFunction *function = program->functions[i];

        if (function == NULL) {
            continue;
        }

        if (fprintf(
                output,
                "function declaration %s -> ",
                function->name != NULL ? function->name : "<null>"
            ) < 0 ||
            !print_symbol_reference(output, result, function->symbol) ||
            fprintf(output, " at ") < 0 ||
            !print_location(output, function->span) ||
            fputc('\n', output) == EOF) {
            return false;
        }

        for (size_t j = 0; j < function->parameter_count; j++) {
            const AstParameter *parameter = &function->parameters[j];

            if (fprintf(
                    output,
                    "  parameter %s -> ",
                    parameter->name != NULL
                        ? parameter->name
                        : "<null>"
                ) < 0 ||
                !print_symbol_reference(
                    output, result, parameter->symbol
                ) ||
                fprintf(output, " at ") < 0 ||
                !print_location(output, parameter->span) ||
                fputc('\n', output) == EOF) {
                return false;
            }
        }

        if (!dump_block(output, function->body, result)) {
            return false;
        }
    }

    return true;
}

bool semantic_dump_symbols(
    FILE *output,
    const AstProgram *program,
    const SemanticResult *result
) {
    if (output == NULL || program == NULL || result == NULL ||
        (program->function_count > 0 && program->functions == NULL)) {
        return false;
    }

    if (fprintf(output, "[SYMBOLS]\n") < 0) {
        return false;
    }

    for (size_t i = 0;
         i < semantic_result_symbol_count(result);
         i++) {
        const SemanticSymbol *symbol =
            semantic_result_symbol_at(result, i);

        if (symbol == NULL) {
            return false;
        }

        if (fprintf(
                output,
                "S%zu name=%s kind=%s type=%s",
                i,
                semantic_symbol_name(symbol) != NULL
                    ? semantic_symbol_name(symbol)
                    : "<null>",
                semantic_symbol_kind_name(
                    semantic_symbol_kind(symbol)
                ),
                type_name(semantic_symbol_type(symbol))
            ) < 0) {
            return false;
        }

        if (semantic_symbol_kind(symbol) ==
            SEMANTIC_SYMBOL_FUNCTION) {
            if (fprintf(
                    output,
                    " signature=("
                ) < 0) {
                return false;
            }

            size_t count = semantic_symbol_parameter_count(symbol);

            for (size_t j = 0; j < count; j++) {
                AstType parameter_type = AST_TYPE_INT;

                if (j > 0 && fprintf(output, ",") < 0) {
                    return false;
                }

                if (!semantic_symbol_parameter_type(
                    symbol, j, &parameter_type
                ) ||
                    fprintf(
                        output, "%s", type_name(parameter_type)
                    ) < 0) {
                    return false;
                }
            }

            if (fprintf(
                    output,
                    ") defined=%s",
                    semantic_symbol_is_defined(symbol)
                        ? "yes"
                        : "no"
                ) < 0) {
                return false;
            }
        } else {
            size_t scope_index = 0;

            if (fprintf(output, " scope=") < 0) {
                return false;
            }

            if (find_scope_index(
                result,
                semantic_symbol_scope(symbol),
                &scope_index
            )) {
                if (fprintf(output, "C%zu", scope_index) < 0) {
                    return false;
                }
            } else if (fprintf(output, "none") < 0) {
                return false;
            }
        }

        if (fprintf(output, " at ") < 0 ||
            !print_location(
                output, semantic_symbol_span(symbol)
            ) ||
            fputc('\n', output) == EOF) {
            return false;
        }
    }

    if (fprintf(output, "\n[SCOPES]\n") < 0) {
        return false;
    }

    for (size_t i = 0;
         i < semantic_result_scope_count(result);
         i++) {
        const SemanticScope *scope =
            semantic_result_scope_at(result, i);
        const SemanticScope *parent =
            semantic_scope_parent(scope);
        size_t parent_index = 0;

        if (fprintf(
                output,
                "C%zu depth=%zu parent=",
                i,
                semantic_scope_depth(scope)
            ) < 0) {
            return false;
        }

        if (parent == NULL) {
            if (fprintf(output, "none") < 0) {
                return false;
            }
        } else if (find_scope_index(
                       result, parent, &parent_index
                   )) {
            if (fprintf(output, "C%zu", parent_index) < 0) {
                return false;
            }
        } else if (fprintf(output, "unknown") < 0) {
            return false;
        }

        if (fprintf(output, " at ") < 0 ||
            !print_location(
                output, semantic_scope_span(scope)
            ) ||
            fputc('\n', output) == EOF) {
            return false;
        }

        for (size_t j = 0;
             j < semantic_scope_symbol_count(scope);
             j++) {
            const SemanticSymbol *symbol =
                semantic_scope_symbol_at(scope, j);

            if (fprintf(output, "  ") < 0 ||
                !print_symbol_reference(output, result, symbol) ||
                fputc('\n', output) == EOF) {
                return false;
            }
        }
    }

    return dump_resolutions(output, program, result) &&
           !ferror(output);
}
