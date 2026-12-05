
#include "parser.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef AstExpr *(*ExpressionParser)(Parser *);

static const Token *peek(const Parser *parser) {
    if (parser == NULL || parser->tokens == NULL ||
        parser->tokens->items == NULL ||
        parser->tokens->count == 0) {
        return NULL;
    }

    if (parser->current >= parser->tokens->count) {
        return &parser->tokens->items[parser->tokens->count - 1];
    }

    return &parser->tokens->items[parser->current];
}

static const Token *previous(const Parser *parser) {
    if (parser == NULL || parser->tokens == NULL ||
        parser->tokens->items == NULL || parser->current == 0) {
        return NULL;
    }

    return &parser->tokens->items[parser->current - 1];
}

static bool check(const Parser *parser, TokenType type) {
    const Token *token = peek(parser);
    return token != NULL && token->type == type;
}

static const Token *advance(Parser *parser) {
    const Token *token = peek(parser);

    if (token != NULL && token->type != TOK_EOF) {
        parser->current++;
    }

    return token;
}

static bool match(Parser *parser, TokenType type) {
    if (!check(parser, type)) {
        return false;
    }

    advance(parser);
    return true;
}

/*
 * Messages are joined with newlines. While panic is set, further errors
 * belong to the same broken construct and are ignored.
 */
static void set_error(
    Parser *parser,
    const char *code,
    const char *message
) {
    if (parser == NULL || parser->panic) {
        return;
    }

    const Token *token = peek(parser);
    const char *path = parser->source_path != NULL
        ? parser->source_path : "<input>";

    size_t line = token != NULL ? token->line : 0;
    size_t column = token != NULL ? token->column : 0;

    int length = snprintf(
        NULL, 0, "error[%s]: %s at %s:%zu:%zu",
        code, message, path, line, column
    );

    parser->panic = true;
    parser->error_count++;

    if (length < 0) {
        return;
    }

    size_t used = parser->error_message != NULL
        ? strlen(parser->error_message) + 1 : 0;
    char *joined = realloc(
        parser->error_message, used + (size_t)length + 1
    );

    if (joined == NULL) {
        return;
    }

    if (used != 0) {
        joined[used - 1] = '\n';
    }

    parser->error_message = joined;

    snprintf(
        joined + used,
        (size_t)length + 1,
        "error[%s]: %s at %s:%zu:%zu",
        code, message, path, line, column
    );
}

static void set_syntax_error(Parser *parser, const char *message) {
    set_error(parser, "SYNTAX_ERROR", message);
}

static void set_limit_error(Parser *parser, const char *message) {
    set_error(parser, "LIMIT_ERROR", message);
}

static void set_internal_error(Parser *parser, const char *message) {
    set_error(parser, "INTERNAL_ERROR", message);
}

static bool expect(
    Parser *parser,
    TokenType type,
    const char *message
) {
    if (match(parser, type)) {
        return true;
    }

    set_syntax_error(parser, message);
    return false;
}

static AstSourceSpan make_span(
    const Parser *parser,
    const Token *start,
    const Token *end
) {
    AstSourceSpan span = {0};

    span.source_path = parser->source_path;

    if (start != NULL) {
        span.start.line = start->line;
        span.start.column = start->column;
    }

    if (end != NULL) {
        span.end.line = end->line;
        span.end.column = end->column;

        if (end->lexeme != NULL) {
            span.end.column += strlen(end->lexeme);
        }
    }

    return span;
}

static void *allocate_zeroed(size_t count, size_t size) {
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }

    return calloc(count, size);
}

static char *copy_token_lexeme(const Token *token) {
    if (token == NULL || token->lexeme == NULL) {
        return NULL;
    }

    size_t length = strlen(token->lexeme) + 1;
    char *copy = malloc(length);

    if (copy != NULL) {
        memcpy(copy, token->lexeme, length);
    }

    return copy;
}

/* AST cleanup used for incomplete parsing results. */

static void free_expression(AstExpr *expression);
static void free_statement(AstStmt *statement);
static void free_block(AstBlock *block);

static void free_expression(AstExpr *expression) {
    if (expression == NULL) {
        return;
    }

    switch (expression->kind) {
        case AST_EXPR_INTEGER:
            break;

        case AST_EXPR_IDENTIFIER:
            free(expression->as.identifier);
            break;

        case AST_EXPR_GROUP:
            free_expression(expression->as.group.expression);
            break;

        case AST_EXPR_UNARY:
            free_expression(expression->as.unary.operand);
            break;

        case AST_EXPR_BINARY:
            free_expression(expression->as.binary.left);
            free_expression(expression->as.binary.right);
            break;

        case AST_EXPR_ASSIGNMENT:
            free_expression(expression->as.assignment.target);
            free_expression(expression->as.assignment.value);
            break;

        case AST_EXPR_CALL:
            free(expression->as.call.callee);

            for (size_t i = 0; i < expression->as.call.argument_count; i++) {
                free_expression(expression->as.call.arguments[i]);
            }

            free(expression->as.call.arguments);
            break;
    }

    free(expression);
}

static void free_declaration(AstVarDecl *declaration) {
    if (declaration == NULL) {
        return;
    }

    free(declaration->name);
    free_expression(declaration->initializer);
    free(declaration);
}

static void free_statement(AstStmt *statement) {
    if (statement == NULL) {
        return;
    }

    switch (statement->kind) {
        case AST_STMT_EMPTY:
        case AST_STMT_BREAK:
        case AST_STMT_CONTINUE:
            break;

        case AST_STMT_EXPR:
            free_expression(statement->as.expression);
            break;

        case AST_STMT_BLOCK:
            free_block(statement->as.block);
            break;

        case AST_STMT_IF:
            free_expression(statement->as.if_stmt.condition);
            free_statement(statement->as.if_stmt.then_branch);
            free_statement(statement->as.if_stmt.else_branch);
            break;

        case AST_STMT_WHILE:
            free_expression(statement->as.while_stmt.condition);
            free_statement(statement->as.while_stmt.body);
            break;

        case AST_STMT_FOR:
            if (statement->as.for_stmt.initializer.kind == AST_FOR_INIT_EXPR) {
                free_expression(
                    statement->as.for_stmt.initializer.as.expression
                );
            } else if (statement->as.for_stmt.initializer.kind == AST_FOR_INIT_DECL) {
                free_declaration(
                    statement->as.for_stmt.initializer.as.declaration
                );
            }

            free_expression(statement->as.for_stmt.condition);
            free_expression(statement->as.for_stmt.update);
            free_statement(statement->as.for_stmt.body);
            break;

        case AST_STMT_RETURN:
            free_expression(statement->as.return_stmt.expression);
            break;
    }

    free(statement);
}

static void free_block(AstBlock *block) {
    if (block == NULL) {
        return;
    }

    for (size_t i = 0; i < block->item_count; i++) {
        if (block->items[i].kind == AST_BLOCK_ITEM_DECL) {
            free_declaration(block->items[i].as.declaration);
        } else {
            free_statement(block->items[i].as.statement);
        }
    }

    free(block->items);
    free(block);
}

/* AST constructors. */

static AstExpr *new_expression(
    Parser *parser,
    AstExprKind kind,
    const Token *start,
    const Token *end
) {
    AstExpr *expression = allocate_zeroed(1, sizeof(AstExpr));

    if (expression == NULL) {
        set_internal_error(parser, "out of memory");
        return NULL;
    }

    expression->kind = kind;
    expression->span = make_span(parser, start, end);

    return expression;
}

static AstStmt *new_statement(
    Parser *parser,
    AstStmtKind kind,
    const Token *start,
    const Token *end
) {
    AstStmt *statement = allocate_zeroed(1, sizeof(AstStmt));

    if (statement == NULL) {
        set_internal_error(parser, "out of memory");
        return NULL;
    }

    statement->kind = kind;
    statement->span = make_span(parser, start, end);

    return statement;
}

/* Forward declarations. */

static AstExpr *parse_assignment(Parser *parser);
static AstExpr *parse_nested_expression(Parser *parser);
static AstExpr *parse_unary(Parser *parser);
static AstStmt *parse_statement(Parser *parser);
static AstBlock *parse_block(Parser *parser);
static AstVarDecl *parse_local_declaration(Parser *parser);

/* Expressions. */

static AstExpr *parse_primary(Parser *parser) {
    const Token *start = peek(parser);

    if (match(parser, TOK_INT_LITERAL)) {
        const Token *end = previous(parser);

        AstExpr *expression = new_expression(
            parser, AST_EXPR_INTEGER, start, end
        );

        if (expression != NULL) {
            expression->as.integer_value = end->int_value;
        }

        return expression;
    }

    if (check(parser, TOK_IDENTIFIER)) {
        const Token *name_token = advance(parser);
        char *name = copy_token_lexeme(name_token);

        if (name == NULL) {
            set_internal_error(parser, "out of memory");
            return NULL;
        }

        if (match(parser, TOK_LPAREN)) {
            AstExpr *call = new_expression(
                parser, AST_EXPR_CALL, start, NULL
            );

            if (call == NULL) {
                free(name);
                return NULL;
            }

            call->as.call.callee = name;

            if (!check(parser, TOK_RPAREN)) {
                while (true) {
                    AstExpr *argument = parse_nested_expression(parser);

                    if (argument == NULL) {
                        free_expression(call);
                        return NULL;
                    }

                    if (call->as.call.argument_count >=
                        SIZE_MAX / sizeof(AstExpr *)) {
                        free_expression(argument);
                        free_expression(call);
                        set_internal_error(parser, "too many function arguments");
                        return NULL;
                    }

                    AstExpr **new_arguments = realloc(
                        call->as.call.arguments,
                        (call->as.call.argument_count + 1) *
                            sizeof(AstExpr *)
                    );

                    if (new_arguments == NULL) {
                        free_expression(argument);
                        free_expression(call);
                        set_internal_error(parser, "out of memory");
                        return NULL;
                    }

                    call->as.call.arguments = new_arguments;
                    call->as.call.arguments[
                        call->as.call.argument_count++
                    ] = argument;

                    if (!match(parser, TOK_COMMA)) {
                        break;
                    }
                }
            }

            if (!expect(parser, TOK_RPAREN,
                        "expected ')' after function arguments")) {
                free_expression(call);
                return NULL;
            }

            call->span = make_span(parser, start, previous(parser));
            return call;
        }

        AstExpr *expression = new_expression(
            parser, AST_EXPR_IDENTIFIER, start, name_token
        );

        if (expression == NULL) {
            free(name);
            return NULL;
        }

        expression->as.identifier = name;
        return expression;
    }

    if (match(parser, TOK_LPAREN)) {
        AstExpr *inner = parse_nested_expression(parser);

        if (inner == NULL) {
            return NULL;
        }

        if (!expect(parser, TOK_RPAREN, "expected ')' after expression")) {
            free_expression(inner);
            return NULL;
        }

        AstExpr *group = new_expression(
            parser, AST_EXPR_GROUP, start, previous(parser)
        );

        if (group == NULL) {
            free_expression(inner);
            return NULL;
        }

        group->as.group.expression = inner;
        return group;
    }

    set_syntax_error(parser, "expected expression");
    return NULL;
}

static AstExpr *parse_unary_impl(Parser *parser) {
    const Token *start = peek(parser);

    if (check(parser, TOK_PLUS) ||
        check(parser, TOK_MINUS) ||
        check(parser, TOK_BANG)) {
        TokenType operator = advance(parser)->type;

        AstExpr *operand = parse_unary(parser);

        if (operand == NULL) {
            return NULL;
        }

        AstExpr *expression = new_expression(
            parser, AST_EXPR_UNARY, start, previous(parser)
        );

        if (expression == NULL) {
            free_expression(operand);
            return NULL;
        }

        expression->as.unary.operator = operator;
        expression->as.unary.operand = operand;

        return expression;
    }

    return parse_primary(parser);
}

static AstExpr *parse_unary(Parser *parser) {
    bool is_unary_operator =
        check(parser, TOK_PLUS) ||
        check(parser, TOK_MINUS) ||
        check(parser, TOK_BANG);

    if (!is_unary_operator) {
        return parse_unary_impl(parser);
    }

    if (parser->unary_depth >= CMINOR_MAX_NESTING_DEPTH) {
        set_limit_error(parser, "maximum unary nesting depth of 16 exceeded");
        return NULL;
    }

    parser->unary_depth++;

    AstExpr *expression = parse_unary_impl(parser);

    parser->unary_depth--;

    return expression;
}

static AstExpr *parse_binary_level(
    Parser *parser,
    ExpressionParser operand_parser,
    const TokenType *operators,
    size_t operator_count
) {
    AstExpr *left = operand_parser(parser);

    if (left == NULL) {
        return NULL;
    }

    while (true) {
        TokenType operator = TOK_EOF;
        bool found = false;

        for (size_t i = 0; i < operator_count; i++) {
            if (check(parser, operators[i])) {
                operator = operators[i];
                found = true;
                break;
            }
        }

        if (!found) {
            break;
        }

        advance(parser);

        AstExpr *right = operand_parser(parser);

        if (right == NULL) {
            free_expression(left);
            return NULL;
        }

        AstExpr *combined = new_expression(
            parser,
            AST_EXPR_BINARY,
            NULL,
            previous(parser)
        );

        if (combined == NULL) {
            free_expression(left);
            free_expression(right);
            return NULL;
        }

        combined->span.source_path = left->span.source_path;
        combined->span.start = left->span.start;
        combined->span.end = right->span.end;
        combined->as.binary.operator = operator;
        combined->as.binary.left = left;
        combined->as.binary.right = right;

        left = combined;
    }

    return left;
}

static AstExpr *parse_multiplicative(Parser *parser) {
    static const TokenType operators[] = {
        TOK_STAR, TOK_SLASH, TOK_PERCENT
    };

    return parse_binary_level(
        parser, parse_unary, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_additive(Parser *parser) {
    static const TokenType operators[] = {
        TOK_PLUS, TOK_MINUS
    };

    return parse_binary_level(
        parser, parse_multiplicative, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_relational(Parser *parser) {
    static const TokenType operators[] = {
        TOK_LESS, TOK_LESS_EQUAL, TOK_GREATER, TOK_GREATER_EQUAL
    };

    return parse_binary_level(
        parser, parse_additive, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_equality(Parser *parser) {
    static const TokenType operators[] = {
        TOK_EQUAL_EQUAL, TOK_BANG_EQUAL
    };

    return parse_binary_level(
        parser, parse_relational, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_logical_and(Parser *parser) {
    static const TokenType operators[] = { TOK_AND_AND };

    return parse_binary_level(
        parser, parse_equality, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_logical_or(Parser *parser) {
    static const TokenType operators[] = { TOK_OR_OR };

    return parse_binary_level(
        parser, parse_logical_and, operators,
        sizeof(operators) / sizeof(operators[0])
    );
}

static AstExpr *parse_assignment_impl(Parser *parser) {
    AstExpr *left = parse_logical_or(parser);

    if (left == NULL) {
        return NULL;
    }

    if (!match(parser, TOK_ASSIGN)) {
        return left;
    }

    AstExpr *right = parse_assignment(parser);

    if (right == NULL) {
        free_expression(left);
        return NULL;
    }

    AstExpr *assignment = new_expression(
        parser,
        AST_EXPR_ASSIGNMENT,
        NULL,
        previous(parser)
    );

    if (assignment == NULL) {
        free_expression(left);
        free_expression(right);
        return NULL;
    }

    assignment->span.source_path = left->span.source_path;
    assignment->span.start = left->span.start;
    assignment->span.end = right->span.end;
    assignment->as.assignment.target = left;
    assignment->as.assignment.value = right;

    return assignment;
}

static AstExpr *parse_assignment(Parser *parser) {
    return parse_assignment_impl(parser);
}

/* An expression nesting level is a parenthesis pair or a call's argument list. */
static AstExpr *parse_nested_expression(Parser *parser) {
    if (parser->expression_depth >= CMINOR_MAX_NESTING_DEPTH) {
        set_limit_error(parser, "maximum expression nesting depth of 16 exceeded");
        return NULL;
    }

    parser->expression_depth++;

    AstExpr *expression = parse_assignment(parser);

    parser->expression_depth--;

    return expression;
}

/* Declarations. */

static AstVarDecl *parse_local_declaration(Parser *parser) {
    const Token *start = peek(parser);

    if (!expect(parser, TOK_INT, "expected 'int' in local declaration")) {
        return NULL;
    }

    if (check(parser, TOK_STAR)) {
        set_error(parser, "UNSUPPORTED_FEATURE", "pointers are not supported");
        return NULL;
    }

    if (!check(parser, TOK_IDENTIFIER)) {
        set_syntax_error(parser, "expected variable name");
        return NULL;
    }

    const Token *name_token = advance(parser);

    AstVarDecl *declaration = allocate_zeroed(
        1, sizeof(AstVarDecl)
    );

    if (declaration == NULL) {
        set_internal_error(parser, "out of memory");
        return NULL;
    }

    declaration->name = copy_token_lexeme(name_token);
    declaration->type = AST_TYPE_INT;

    if (declaration->name == NULL) {
        set_internal_error(parser, "out of memory");
        free(declaration);
        return NULL;
    }

    if (match(parser, TOK_ASSIGN)) {
        declaration->initializer = parse_assignment(parser);

        if (declaration->initializer == NULL) {
            free_declaration(declaration);
            return NULL;
        }
    }

    if (check(parser, TOK_COMMA)) {
        set_error(parser, "UNSUPPORTED_FEATURE",
                  "a declaration may declare only one variable");
        free_declaration(declaration);
        return NULL;
    }

    if (!expect(parser, TOK_SEMICOLON,
                "expected ';' after variable declaration")) {
        free_declaration(declaration);
        return NULL;
    }

    declaration->span = make_span(parser, start, previous(parser));

    return declaration;
}

/* Statements. */

static AstStmt *parse_expression_statement(Parser *parser) {
    const Token *start = peek(parser);

    if (match(parser, TOK_SEMICOLON)) {
        return new_statement(
            parser, AST_STMT_EMPTY, start, previous(parser)
        );
    }

    AstExpr *expression = parse_assignment(parser);

    if (expression == NULL) {
        return NULL;
    }

    if (!expect(parser, TOK_SEMICOLON,
                "expected ';' after expression")) {
        free_expression(expression);
        return NULL;
    }

    AstStmt *statement = new_statement(
        parser, AST_STMT_EXPR, start, previous(parser)
    );

    if (statement == NULL) {
        free_expression(expression);
        return NULL;
    }

    statement->as.expression = expression;
    return statement;
}

static AstStmt *parse_if_statement(Parser *parser) {
    const Token *start = advance(parser);

    if (!expect(parser, TOK_LPAREN, "expected '(' after 'if'")) {
        return NULL;
    }

    AstExpr *condition = parse_assignment(parser);

    if (condition == NULL) {
        return NULL;
    }

    if (!expect(parser, TOK_RPAREN, "expected ')' after if condition")) {
        free_expression(condition);
        return NULL;
    }

    AstStmt *then_branch = parse_statement(parser);

    if (then_branch == NULL) {
        free_expression(condition);
        return NULL;
    }

    AstStmt *else_branch = NULL;

    if (match(parser, TOK_ELSE)) {
        else_branch = parse_statement(parser);

        if (else_branch == NULL) {
            free_expression(condition);
            free_statement(then_branch);
            return NULL;
        }
    }

    AstStmt *statement = new_statement(
        parser, AST_STMT_IF, start, previous(parser)
    );

    if (statement == NULL) {
        free_expression(condition);
        free_statement(then_branch);
        free_statement(else_branch);
        return NULL;
    }

    statement->as.if_stmt.condition = condition;
    statement->as.if_stmt.then_branch = then_branch;
    statement->as.if_stmt.else_branch = else_branch;

    return statement;
}

static AstStmt *parse_while_statement(Parser *parser) {
    const Token *start = advance(parser);

    if (!expect(parser, TOK_LPAREN, "expected '(' after 'while'")) {
        return NULL;
    }

    AstExpr *condition = parse_assignment(parser);

    if (condition == NULL) {
        return NULL;
    }

    if (!expect(parser, TOK_RPAREN,
                "expected ')' after while condition")) {
        free_expression(condition);
        return NULL;
    }

    AstStmt *body = parse_statement(parser);

    if (body == NULL) {
        free_expression(condition);
        return NULL;
    }

    AstStmt *statement = new_statement(
        parser, AST_STMT_WHILE, start, previous(parser)
    );

    if (statement == NULL) {
        free_expression(condition);
        free_statement(body);
        return NULL;
    }

    statement->as.while_stmt.condition = condition;
    statement->as.while_stmt.body = body;

    return statement;
}

static AstStmt *parse_for_statement(Parser *parser) {
    const Token *start = advance(parser);

    if (!expect(parser, TOK_LPAREN, "expected '(' after 'for'")) {
        return NULL;
    }

    AstForInit initializer = {0};

    if (check(parser, TOK_INT)) {
        initializer.kind = AST_FOR_INIT_DECL;
        initializer.as.declaration = parse_local_declaration(parser);

        if (initializer.as.declaration == NULL) {
            return NULL;
        }
    } else if (match(parser, TOK_SEMICOLON)) {
        initializer.kind = AST_FOR_INIT_EMPTY;
    } else {
        initializer.kind = AST_FOR_INIT_EXPR;
        initializer.as.expression = parse_assignment(parser);

        if (initializer.as.expression == NULL) {
            return NULL;
        }

        if (!expect(parser, TOK_SEMICOLON,
                    "expected ';' after for initializer")) {
            free_expression(initializer.as.expression);
            return NULL;
        }
    }

    AstExpr *condition = NULL;

    if (!check(parser, TOK_SEMICOLON)) {
        condition = parse_assignment(parser);

        if (condition == NULL) {
            if (initializer.kind == AST_FOR_INIT_EXPR) {
                free_expression(initializer.as.expression);
            } else if (initializer.kind == AST_FOR_INIT_DECL) {
                free_declaration(initializer.as.declaration);
            }
            return NULL;
        }
    }

    if (!expect(parser, TOK_SEMICOLON,
                "expected ';' after for condition")) {
        if (initializer.kind == AST_FOR_INIT_EXPR) {
            free_expression(initializer.as.expression);
        } else if (initializer.kind == AST_FOR_INIT_DECL) {
            free_declaration(initializer.as.declaration);
        }
        free_expression(condition);
        return NULL;
    }

    AstExpr *update = NULL;

    if (!check(parser, TOK_RPAREN)) {
        update = parse_assignment(parser);

        if (update == NULL) {
            if (initializer.kind == AST_FOR_INIT_EXPR) {
                free_expression(initializer.as.expression);
            } else if (initializer.kind == AST_FOR_INIT_DECL) {
                free_declaration(initializer.as.declaration);
            }
            free_expression(condition);
            return NULL;
        }
    }

    if (!expect(parser, TOK_RPAREN,
                "expected ')' after for clauses")) {
        if (initializer.kind == AST_FOR_INIT_EXPR) {
            free_expression(initializer.as.expression);
        } else if (initializer.kind == AST_FOR_INIT_DECL) {
            free_declaration(initializer.as.declaration);
        }
        free_expression(condition);
        free_expression(update);
        return NULL;
    }

    AstStmt *body = parse_statement(parser);

    if (body == NULL) {
        if (initializer.kind == AST_FOR_INIT_EXPR) {
            free_expression(initializer.as.expression);
        } else if (initializer.kind == AST_FOR_INIT_DECL) {
            free_declaration(initializer.as.declaration);
        }
        free_expression(condition);
        free_expression(update);
        return NULL;
    }

    AstStmt *statement = new_statement(
        parser, AST_STMT_FOR, start, previous(parser)
    );

    if (statement == NULL) {
        if (initializer.kind == AST_FOR_INIT_EXPR) {
            free_expression(initializer.as.expression);
        } else if (initializer.kind == AST_FOR_INIT_DECL) {
            free_declaration(initializer.as.declaration);
        }
        free_expression(condition);
        free_expression(update);
        free_statement(body);
        return NULL;
    }

    statement->as.for_stmt.initializer = initializer;
    statement->as.for_stmt.condition = condition;
    statement->as.for_stmt.update = update;
    statement->as.for_stmt.body = body;

    return statement;
}

static AstStmt *parse_return_statement(Parser *parser) {
    const Token *start = advance(parser);
    AstExpr *expression = NULL;

    if (!check(parser, TOK_SEMICOLON)) {
        expression = parse_assignment(parser);

        if (expression == NULL) {
            return NULL;
        }
    }

    if (!expect(parser, TOK_SEMICOLON,
                "expected ';' after return statement")) {
        free_expression(expression);
        return NULL;
    }

    AstStmt *statement = new_statement(
        parser, AST_STMT_RETURN, start, previous(parser)
    );

    if (statement == NULL) {
        free_expression(expression);
        return NULL;
    }

    statement->as.return_stmt.expression = expression;

    return statement;
}

static AstStmt *parse_statement(Parser *parser) {
    if (check(parser, TOK_LBRACE)) {
        const Token *start = peek(parser);
        AstBlock *block = parse_block(parser);

        if (block == NULL) {
            return NULL;
        }

        AstStmt *statement = new_statement(
            parser, AST_STMT_BLOCK, start, previous(parser)
        );

        if (statement == NULL) {
            free_block(block);
            return NULL;
        }

        statement->as.block = block;
        return statement;
    }

    if (check(parser, TOK_IF)) {
        return parse_if_statement(parser);
    }

    if (check(parser, TOK_WHILE)) {
        return parse_while_statement(parser);
    }

    if (check(parser, TOK_FOR)) {
        return parse_for_statement(parser);
    }

    if (check(parser, TOK_BREAK) || check(parser, TOK_CONTINUE)) {
        const Token *start = advance(parser);
        AstStmtKind kind = start->type == TOK_BREAK
            ? AST_STMT_BREAK : AST_STMT_CONTINUE;

        if (!expect(parser, TOK_SEMICOLON,
                    "expected ';' after jump statement")) {
            return NULL;
        }

        return new_statement(
            parser, kind, start, previous(parser)
        );
    }

    if (check(parser, TOK_RETURN)) {
        return parse_return_statement(parser);
    }

    if (check(parser, TOK_INT)) {
        set_syntax_error(parser,
            "local declarations are allowed only inside blocks or for initializers");
        return NULL;
    }

    return parse_expression_statement(parser);
}

/* Blocks. */

static bool append_block_item(
    Parser *parser,
    AstBlock *block,
    AstBlockItem item
) {
    if (block->item_count >= SIZE_MAX / sizeof(AstBlockItem)) {
        set_internal_error(parser, "too many block items");
        return false;
    }

    AstBlockItem *new_items = realloc(
        block->items,
        (block->item_count + 1) * sizeof(AstBlockItem)
    );

    if (new_items == NULL) {
        set_internal_error(parser, "out of memory");
        return false;
    }

    block->items = new_items;
    block->items[block->item_count++] = item;

    return true;
}

static AstBlock *parse_block_impl(Parser *parser) {
    const Token *start = peek(parser);

    if (!expect(parser, TOK_LBRACE, "expected '{' to start block")) {
        return NULL;
    }

    AstBlock *block = allocate_zeroed(1, sizeof(AstBlock));

    if (block == NULL) {
        set_internal_error(parser, "out of memory");
        return NULL;
    }

    size_t local_count = 0;

    while (!check(parser, TOK_RBRACE) && !check(parser, TOK_EOF)) {
        AstBlockItem item = {0};

        if (check(parser, TOK_INT)) {
            if (local_count >= CMINOR_MAX_LOCALS_PER_BLOCK) {
                set_limit_error(
                    parser,
                    "maximum 64 local declarations per block exceeded"
                );
                free_block(block);
                return NULL;
            }

            local_count++;

            item.kind = AST_BLOCK_ITEM_DECL;
            item.as.declaration = parse_local_declaration(parser);

            if (item.as.declaration == NULL) {
                free_block(block);
                return NULL;
            }

            item.span = item.as.declaration->span;
        } else {
            item.kind = AST_BLOCK_ITEM_STMT;
            item.as.statement = parse_statement(parser);

            if (item.as.statement == NULL) {
                free_block(block);
                return NULL;
            }

            item.span = item.as.statement->span;
        }

        if (!append_block_item(parser, block, item)) {
            if (item.kind == AST_BLOCK_ITEM_DECL) {
                free_declaration(item.as.declaration);
            } else {
                free_statement(item.as.statement);
            }

            free_block(block);
            return NULL;
        }
    }

    if (!expect(parser, TOK_RBRACE, "expected '}' to close block")) {
        free_block(block);
        return NULL;
    }

    block->span = make_span(parser, start, previous(parser));

    return block;
}

static AstBlock *parse_block(Parser *parser) {
    if (parser->block_depth >= CMINOR_MAX_NESTING_DEPTH) {
        set_limit_error(parser, "maximum block nesting depth of 16 exceeded");
        return NULL;
    }

    parser->block_depth++;

    AstBlock *block = parse_block_impl(parser);

    parser->block_depth--;

    return block;
}

/* Function parameters and functions. */

static bool parse_parameters(
    Parser *parser,
    AstParameter **parameters,
    size_t *parameter_count,
    bool definition
) {
    *parameters = NULL;
    *parameter_count = 0;

    if (match(parser, TOK_VOID)) {
        if (!check(parser, TOK_RPAREN)) {
            set_syntax_error(parser,
                "expected ')' after void parameter list");
            return false;
        }

        return true;
    }

    if (check(parser, TOK_RPAREN)) {
        set_syntax_error(parser,
            "use 'void' for an empty parameter list");
        return false;
    }

    while (true) {
        const Token *type_token = peek(parser);

        if (!expect(parser, TOK_INT, "expected 'int' parameter")) {
            return false;
        }

        const Token *name_token = NULL;

        if (check(parser, TOK_IDENTIFIER)) {
            name_token = advance(parser);
        } else if (definition) {
            set_syntax_error(parser, "expected parameter name in definition");
            return false;
        }

        if (*parameter_count >= CMINOR_MAX_PARAMETERS) {
            set_limit_error(parser, "maximum 6 parameters are allowed");
            return false;
        }

        if (*parameter_count >= SIZE_MAX / sizeof(AstParameter)) {
            set_internal_error(parser, "too many parameters");
            return false;
        }

        AstParameter *new_parameters = realloc(
            *parameters,
            (*parameter_count + 1) * sizeof(AstParameter)
        );

        if (new_parameters == NULL) {
            set_internal_error(parser, "out of memory");
            return false;
        }

        *parameters = new_parameters;

        AstParameter *parameter = &new_parameters[*parameter_count];
        memset(parameter, 0, sizeof(*parameter));

        if (name_token != NULL) {
            parameter->name = copy_token_lexeme(name_token);

            if (parameter->name == NULL) {
                set_internal_error(parser, "out of memory");
                return false;
            }
        }

        parameter->span = make_span(
            parser,
            type_token,
            name_token != NULL ? name_token : type_token
        );

        (*parameter_count)++;

        if (!match(parser, TOK_COMMA)) {
            break;
        }
    }

    return true;
}

static AstFunction *parse_function(Parser *parser) {
    const Token *start = peek(parser);
    AstType return_type;

    if (match(parser, TOK_INT)) {
        return_type = AST_TYPE_INT;
    } else if (match(parser, TOK_VOID)) {
        return_type = AST_TYPE_VOID;
    } else {
        set_syntax_error(parser, "expected function return type");
        return NULL;
    }

    if (check(parser, TOK_STAR)) {
        set_error(parser, "UNSUPPORTED_FEATURE", "pointers are not supported");
        return NULL;
    }

    if (!check(parser, TOK_IDENTIFIER)) {
        set_syntax_error(parser, "expected function name");
        return NULL;
    }

    const Token *name_token = advance(parser);

    AstFunction *function = allocate_zeroed(
        1, sizeof(AstFunction)
    );

    if (function == NULL) {
        set_internal_error(parser, "out of memory");
        return NULL;
    }

    function->name = copy_token_lexeme(name_token);
    function->return_type = return_type;

    if (function->name == NULL) {
        set_internal_error(parser, "out of memory");
        ast_function_free(function);
        return NULL;
    }

    if (check(parser, TOK_SEMICOLON) || check(parser, TOK_ASSIGN) ||
        check(parser, TOK_COMMA)) {
        set_error(parser, "UNSUPPORTED_FEATURE",
                  "global variables are not supported");
        ast_function_free(function);
        return NULL;
    }

    if (!expect(parser, TOK_LPAREN,
                "expected '(' after function name")) {
        ast_function_free(function);
        return NULL;
    }

    if (!parse_parameters(
        parser,
        &function->parameters,
        &function->parameter_count,
        false
    )) {
        ast_function_free(function);
        return NULL;
    }

    if (!expect(parser, TOK_RPAREN,
                "expected ')' after function parameters")) {
        ast_function_free(function);
        return NULL;
    }

    if (match(parser, TOK_SEMICOLON)) {
        function->is_definition = false;
        function->span = make_span(parser, start, previous(parser));
        return function;
    }

    function->is_definition = true;

    for (size_t i = 0; i < function->parameter_count; i++) {
        if (function->parameters[i].name == NULL) {
            set_syntax_error(parser,
                "function definition requires parameter names");
            ast_function_free(function);
            return NULL;
        }
    }

    function->body = parse_block(parser);

    if (function->body == NULL) {
        ast_function_free(function);
        return NULL;
    }

    function->span = make_span(parser, start, previous(parser));

    return function;
}

/*
 * Skip the rest of a broken top-level construct: either through its ';'
 * or through the '}' matching its first '{', then to the next return type.
 */
static void synchronize(Parser *parser, size_t function_start) {
    size_t depth = 0;
    size_t failed_at = parser->current;

    parser->current = function_start;

    while (!check(parser, TOK_EOF)) {
        const Token *token = advance(parser);

        if (token->type == TOK_LBRACE) {
            depth++;
        } else if (token->type == TOK_RBRACE) {
            if (depth <= 1) {
                break;
            }
            depth--;
        } else if (token->type == TOK_SEMICOLON && depth == 0) {
            break;
        }
    }

    if (parser->current < failed_at) {
        parser->current = failed_at;
    }

    while (!check(parser, TOK_EOF) &&
           !check(parser, TOK_INT) && !check(parser, TOK_VOID)) {
        advance(parser);
    }

    parser->panic = false;
}

/* Public parser interface. */

void parser_init(
    Parser *parser,
    const TokenList *tokens,
    const char *source_path
) {
    if (parser == NULL) {
        return;
    }

    parser->tokens = tokens;
    parser->current = 0;
    parser->source_path = source_path;
    parser->error_message = NULL;
    parser->error_count = 0;
    parser->block_depth = 0;
    parser->expression_depth = 0;
    parser->unary_depth = 0;
    parser->panic = false;
}

bool parser_parse(Parser *parser, AstProgram *program) {
    if (parser == NULL || program == NULL ||
        parser->tokens == NULL ||
        parser->tokens->items == NULL ||
        parser->tokens->count == 0) {
        return false;
    }

    program->functions = NULL;
    program->function_count = 0;

    if (parser->error_message != NULL) {
        free(parser->error_message);
        parser->error_message = NULL;
    }

    parser->error_count = 0;
    parser->panic = false;
    parser->current = 0;
    parser->block_depth = 0;
    parser->expression_depth = 0;
    parser->unary_depth = 0;

    if (parser->tokens->items[parser->tokens->count - 1].type != TOK_EOF) {
        set_internal_error(parser, "token stream must end with EOF");
        return false;
    }

    for (size_t i = 0; i + 1 < parser->tokens->count; i++) {
        if (parser->tokens->items[i].type == TOK_EOF) {
            set_internal_error(parser, "unexpected EOF token inside token stream");
            return false;
        }
    }

    size_t token_count = parser->tokens->count - 1;

    if (token_count > CMINOR_MAX_TOKENS) {
        set_limit_error(parser, "source exceeds the 4000-token limit");
        return false;
    }

    size_t unique_function_count = 0;

    while (!check(parser, TOK_EOF)) {
        size_t function_start = parser->current;
        AstFunction *function = parse_function(parser);

        if (function == NULL) {
            if (parser->error_count >= CMINOR_MAX_SYNTAX_ERRORS) {
                break;
            }
            synchronize(parser, function_start);
            continue;
        }

        bool is_new_function = true;

        for (size_t i = 0; i < program->function_count; i++) {
            if (strcmp(
                    program->functions[i]->name,
                    function->name
                ) == 0) {
                is_new_function = false;
                break;
            }
        }

        if (is_new_function &&
            unique_function_count >= CMINOR_MAX_FUNCTIONS) {
            ast_function_free(function);
            set_limit_error(parser, "maximum 32 unique functions are allowed");
            ast_program_free(program);
            return false;
        }

        if (program->function_count >=
            SIZE_MAX / sizeof(AstFunction *)) {
            ast_function_free(function);
            ast_program_free(program);
            set_internal_error(parser, "too many function declarations");
            return false;
        }

        AstFunction **new_functions = realloc(
            program->functions,
            (program->function_count + 1) * sizeof(AstFunction *)
        );

        if (new_functions == NULL) {
            ast_function_free(function);
            ast_program_free(program);
            set_internal_error(parser, "out of memory");
            return false;
        }

        program->functions = new_functions;
        program->functions[program->function_count++] = function;

        if (is_new_function) {
            unique_function_count++;
        }
    }

    /* Never hand a partial AST of an invalid program to later stages. */
    if (parser->error_count != 0) {
        ast_program_free(program);
        return false;
    }

    return true;
}

void parser_free(Parser *parser) {
    if (parser == NULL) {
        return;
    }

    free(parser->error_message);
    parser->error_message = NULL;
    parser->error_count = 0;
    parser->current = 0;
    parser->tokens = NULL;
    parser->source_path = NULL;
    parser->block_depth = 0;
    parser->expression_depth = 0;
    parser->unary_depth = 0;
}
