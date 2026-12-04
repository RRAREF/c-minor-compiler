#include "lexer.h"
#include "parser.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *source =
        "int helper(int a, int b);\n"
        "int main(void) {\n"
        "    int x = helper(1, 2);\n"
        "    for (int i = 0; i < 3; i = i + 1) {\n"
        "        if (i == 2) continue;\n"
        "        x = x + i;\n"
        "    }\n"
        "    while (x > 0) {\n"
        "        x = x - 1;\n"
        "        if (x == 2) break;\n"
        "    }\n"
        "    return x;\n"
        "}\n";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};

    lexer_init(&lexer, source, "parser_integration_test.cm");

    assert(lexer_scan_tokens(&lexer, &tokens));

    parser_init(&parser, &tokens, "parser_integration_test.cm");

    if (!parser_parse(&parser, &program)) {
        fprintf(stderr, "Parser error: %s\n",
                parser.error_message != NULL
                    ? parser.error_message
                    : "Unknown error");

        parser_free(&parser);
        ast_program_free(&program);
        token_list_free(&tokens);
        lexer_free(&lexer);

        return 1;
    }

    assert(program.function_count == 2);

    AstFunction *helper = program.functions[0];
    AstFunction *main_function = program.functions[1];

    assert(strcmp(helper->name, "helper") == 0);
    assert(helper->return_type == AST_TYPE_INT);
    assert(!helper->is_definition);
    assert(helper->parameter_count == 2);
    assert(helper->body == NULL);

    assert(strcmp(main_function->name, "main") == 0);
    assert(main_function->return_type == AST_TYPE_INT);
    assert(main_function->is_definition);
    assert(main_function->parameter_count == 0);
    assert(main_function->body != NULL);

    assert(main_function->body->item_count == 4);

    assert(main_function->body->items[0].kind == AST_BLOCK_ITEM_DECL);
    assert(main_function->body->items[1].kind == AST_BLOCK_ITEM_STMT);
    assert(main_function->body->items[2].kind == AST_BLOCK_ITEM_STMT);
    assert(main_function->body->items[3].kind == AST_BLOCK_ITEM_STMT);

    assert(main_function->body->items[1].as.statement->kind == AST_STMT_FOR);
    assert(main_function->body->items[2].as.statement->kind == AST_STMT_WHILE);
    assert(main_function->body->items[3].as.statement->kind == AST_STMT_RETURN);

    puts("Parser integration test passed.");
    puts("Functions, parameters, declarations, loops, conditionals,");
    puts("function calls, and return statements parsed successfully.");

    parser_free(&parser);
    ast_program_free(&program);
    token_list_free(&tokens);
    lexer_free(&lexer);

    puts("AST and lexer memory cleanup completed.");

    return 0;
}
