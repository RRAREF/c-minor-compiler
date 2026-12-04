#include "ast.h"

#include <stdlib.h>

/* Expression cleanup */

static void ast_expr_free(AstExpr *expression) {
    if (expression == NULL) {
        return;
    }

    switch (expression->kind) {
        case AST_EXPR_IDENTIFIER:
            free(expression->as.identifier);
            break;

        case AST_EXPR_GROUP:
            ast_expr_free(expression->as.group.expression);
            break;

        case AST_EXPR_UNARY:
            ast_expr_free(expression->as.unary.operand);
            break;

        case AST_EXPR_BINARY:
            ast_expr_free(expression->as.binary.left);
            ast_expr_free(expression->as.binary.right);
            break;

        case AST_EXPR_ASSIGNMENT:
            ast_expr_free(expression->as.assignment.target);
            ast_expr_free(expression->as.assignment.value);
            break;

        case AST_EXPR_CALL:
            free(expression->as.call.callee);

            for (size_t i = 0; i < expression->as.call.argument_count; i++) {
                ast_expr_free(expression->as.call.arguments[i]);
            }

            free(expression->as.call.arguments);
            break;

        case AST_EXPR_INTEGER:
            break;
    }

    free(expression);
}

/* Variable declaration cleanup */

static void ast_var_decl_free(AstVarDecl *declaration) {
    if (declaration == NULL) {
        return;
    }

    free(declaration->name);
    ast_expr_free(declaration->initializer);
    free(declaration);
}

/* Block cleanup */

static void ast_block_free(AstBlock *block);

static void ast_stmt_free(AstStmt *statement) {
    if (statement == NULL) {
        return;
    }

    switch (statement->kind) {
        case AST_STMT_EMPTY:
        case AST_STMT_BREAK:
        case AST_STMT_CONTINUE:
            break;

        case AST_STMT_EXPR:
            ast_expr_free(statement->as.expression);
            break;

        case AST_STMT_BLOCK:
            ast_block_free(statement->as.block);
            break;

        case AST_STMT_IF:
            ast_expr_free(statement->as.if_stmt.condition);
            ast_stmt_free(statement->as.if_stmt.then_branch);
            ast_stmt_free(statement->as.if_stmt.else_branch);
            break;

        case AST_STMT_WHILE:
            ast_expr_free(statement->as.while_stmt.condition);
            ast_stmt_free(statement->as.while_stmt.body);
            break;

        case AST_STMT_FOR:
            if (statement->as.for_stmt.initializer.kind == AST_FOR_INIT_EXPR) {
                ast_expr_free(statement->as.for_stmt.initializer.as.expression);
            } else if (statement->as.for_stmt.initializer.kind == AST_FOR_INIT_DECL) {
                ast_var_decl_free(statement->as.for_stmt.initializer.as.declaration);
            }

            ast_expr_free(statement->as.for_stmt.condition);
            ast_expr_free(statement->as.for_stmt.update);
            ast_stmt_free(statement->as.for_stmt.body);
            break;

        case AST_STMT_RETURN:
            ast_expr_free(statement->as.return_stmt.expression);
            break;
    }

    free(statement);
}

static void ast_block_free(AstBlock *block) {
    if (block == NULL) {
        return;
    }

    for (size_t i = 0; i < block->item_count; i++) {
        if (block->items[i].kind == AST_BLOCK_ITEM_DECL) {
            ast_var_decl_free(block->items[i].as.declaration);
        } else if (block->items[i].kind == AST_BLOCK_ITEM_STMT) {
            ast_stmt_free(block->items[i].as.statement);
        }
    }

    free(block->items);
    free(block);
}

/* Function cleanup */

void ast_function_free(AstFunction *function) {
    if (function == NULL) {
        return;
    }

    free(function->name);

    for (size_t i = 0; i < function->parameter_count; i++) {
        free(function->parameters[i].name);
    }

    free(function->parameters);
    ast_block_free(function->body);
    free(function);
}

/* Program cleanup */

void ast_program_free(AstProgram *program) {
    if (program == NULL) {
        return;
    }

    for (size_t i = 0; i < program->function_count; i++) {
        ast_function_free(program->functions[i]);
    }

    free(program->functions);

    program->functions = NULL;
    program->function_count = 0;
}