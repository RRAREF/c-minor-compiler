#include "lexer.h"
#include "parser.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *source =
        "int main(void) {\n"
        "    int a;\n"
        "    int b;\n"
        "    int c;\n"
        "    a + b;\n"
        "    a = b;\n"
        "    a + b * c;\n"
        "    return 0;\n"
        "}\n";

    const char *source_path = "parser_span_test.cm";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};

    lexer_init(&lexer, source, source_path);
    assert(lexer_scan_tokens(&lexer, &tokens));

    parser_init(&parser, &tokens, source_path);
    assert(parser_parse(&parser, &program));

    AstBlock *body = program.functions[0]->body;

    assert(body->items[3].kind == AST_BLOCK_ITEM_STMT);
    AstExpr *binary =
        body->items[3].as.statement->as.expression;

    assert(binary->kind == AST_EXPR_BINARY);
    assert(binary->span.start.line == 5);
    assert(binary->span.start.column == 5);
    assert(binary->span.end.line == 5);
    assert(binary->span.end.column == 10);
    assert(strcmp(binary->span.source_path, source_path) == 0);

    AstExpr *assignment =
        body->items[4].as.statement->as.expression;

    assert(assignment->kind == AST_EXPR_ASSIGNMENT);
    assert(assignment->span.start.line == 6);
    assert(assignment->span.start.column == 5);
    assert(assignment->span.end.line == 6);
    assert(assignment->span.end.column == 10);
    assert(strcmp(assignment->span.source_path, source_path) == 0);

    AstExpr *outer =
        body->items[5].as.statement->as.expression;

    assert(outer->kind == AST_EXPR_BINARY);
    assert(outer->as.binary.right->kind == AST_EXPR_BINARY);

    assert(outer->span.start.line == 7);
    assert(outer->span.start.column == 5);
    assert(outer->span.end.line == 7);
    assert(outer->span.end.column == 14);

    AstExpr *inner = outer->as.binary.right;

    assert(inner->span.start.line == 7);
    assert(inner->span.start.column == 9);
    assert(inner->span.end.line == 7);
    assert(inner->span.end.column == 14);

    puts("Parser source span tests passed.");

    parser_free(&parser);
    ast_program_free(&program);
    token_list_free(&tokens);
    lexer_free(&lexer);

    return 0;
}
