#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const char *source = "int main(void) { return 1 + ; }";
    const char *expected_prefix = "error[SYNTAX_ERROR]:";
    const char *expected_location = "at parser_diagnostic_test.cm:1:29";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};

    lexer_init(&lexer, source, "parser_diagnostic_test.cm");

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        fprintf(stderr, "FAIL: Lexer rejected diagnostic test input\n");
        lexer_free(&lexer);
        token_list_free(&tokens);
        return 1;
    }

    parser_init(&parser, &tokens, "parser_diagnostic_test.cm");

    bool success = parser_parse(&parser, &program);

    if (success || parser.error_message == NULL ||
        strstr(parser.error_message, expected_prefix) == NULL ||
        strstr(parser.error_message, expected_location) == NULL) {
        fprintf(stderr, "FAIL: Parser diagnostic format\n");
        fprintf(stderr, "Expected prefix: %s\n", expected_prefix);
        fprintf(stderr, "Expected location: %s\n", expected_location);
        fprintf(stderr, "Actual: %s\n",
                parser.error_message != NULL
                    ? parser.error_message : "No error");

        parser_free(&parser);
        ast_program_free(&program);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: severity, category, file path, line and column\n");
    printf("Diagnostic: %s\n", parser.error_message);

    parser_free(&parser);
    ast_program_free(&program);
    token_list_free(&tokens);
    lexer_free(&lexer);

    return 0;
}
