
#include "../../src/parser/ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *allocate(size_t size) {
    void *memory = calloc(1, size);
    if (memory == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }
    return memory;
}

static char *copy_string(const char *text) {
    size_t length = strlen(text) + 1;
    char *copy = allocate(length);
    memcpy(copy, text, length);
    return copy;
}

static AstExpr *make_integer(int value) {
    AstExpr *expr = allocate(sizeof(AstExpr));
    expr->kind = AST_EXPR_INTEGER;
    expr->as.integer_value = value;
    return expr;
}

static AstExpr *make_identifier(const char *name) {
    AstExpr *expr = allocate(sizeof(AstExpr));
    expr->kind = AST_EXPR_IDENTIFIER;
    expr->as.identifier = copy_string(name);
    return expr;
}

static AstExpr *make_binary(TokenType op, AstExpr *left, AstExpr *right) {
    AstExpr *expr = allocate(sizeof(AstExpr));
    expr->kind = AST_EXPR_BINARY;
    expr->as.binary.operator = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    return expr;
}

int main(void) {
    AstProgram program = {0};

    program.functions = allocate(sizeof(AstFunction *));
    program.function_count = 1;

    AstFunction *function = allocate(sizeof(AstFunction));
    program.functions[0] = function;

    function->name = copy_string("main");
    function->return_type = AST_TYPE_INT;
    function->is_definition = true;

    function->parameter_count = 1;
    function->parameters = allocate(sizeof(AstParameter));
    function->parameters[0].name = copy_string("x");

    function->body = allocate(sizeof(AstBlock));
    function->body->item_count = 3;
    function->body->items = allocate(3 * sizeof(AstBlockItem));

    AstVarDecl *declaration = allocate(sizeof(AstVarDecl));
    declaration->name = copy_string("result");
    declaration->type = AST_TYPE_INT;
    declaration->initializer = make_binary(
        TOK_PLUS,
        make_identifier("x"),
        make_integer(10)
    );

    function->body->items[0].kind = AST_BLOCK_ITEM_DECL;
    function->body->items[0].as.declaration = declaration;

    AstStmt *if_statement = allocate(sizeof(AstStmt));
    if_statement->kind = AST_STMT_IF;
    if_statement->as.if_stmt.condition = make_binary(
        TOK_GREATER,
        make_identifier("result"),
        make_integer(0)
    );

    if_statement->as.if_stmt.then_branch = allocate(sizeof(AstStmt));
    if_statement->as.if_stmt.then_branch->kind = AST_STMT_RETURN;
    if_statement->as.if_stmt.then_branch->as.return_stmt.expression =
        make_identifier("result");

    if_statement->as.if_stmt.else_branch = allocate(sizeof(AstStmt));
    if_statement->as.if_stmt.else_branch->kind = AST_STMT_RETURN;
    if_statement->as.if_stmt.else_branch->as.return_stmt.expression =
        make_integer(0);

    function->body->items[1].kind = AST_BLOCK_ITEM_STMT;
    function->body->items[1].as.statement = if_statement;

    AstStmt *for_statement = allocate(sizeof(AstStmt));
    for_statement->kind = AST_STMT_FOR;
    for_statement->as.for_stmt.initializer.kind = AST_FOR_INIT_DECL;

    AstVarDecl *loop_variable = allocate(sizeof(AstVarDecl));
    loop_variable->name = copy_string("i");
    loop_variable->type = AST_TYPE_INT;
    loop_variable->initializer = make_integer(0);
    for_statement->as.for_stmt.initializer.as.declaration = loop_variable;

    for_statement->as.for_stmt.condition = make_binary(
        TOK_LESS,
        make_identifier("i"),
        make_integer(5)
    );

    for_statement->as.for_stmt.update = make_identifier("i");

    for_statement->as.for_stmt.body = allocate(sizeof(AstStmt));
    for_statement->as.for_stmt.body->kind = AST_STMT_CONTINUE;

    function->body->items[2].kind = AST_BLOCK_ITEM_STMT;
    function->body->items[2].as.statement = for_statement;

    ast_program_free(&program);

    if (program.functions != NULL || program.function_count != 0) {
        return 1;
    }

    ast_program_free(NULL);

    return 0;
}
