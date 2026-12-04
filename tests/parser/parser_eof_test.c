#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

static int run_test(const char *name, int remove_eof) {
    const char *source = "int main(void) { return 0; }";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};

    lexer_init(&lexer, source, name);

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: %s - lexer failed\n", name);
        lexer_free(&lexer);
        token_list_free(&tokens);
        return 0;
    }

    if (remove_eof) {
        free(tokens.items[tokens.count - 1].lexeme);
        tokens.items[tokens.count - 1].lexeme = NULL;
        tokens.count--;
    } else {
        tokens.items[0].type = TOK_EOF;
    }

    parser_init(&parser, &tokens, name);

    int success = parser_parse(&parser, &program);
    int passed = !success && parser.error_count > 0;

    printf("%s: %s\n", passed ? "PASS" : "FAIL", name);

    if (!passed && parser.error_message != NULL) {
        printf("  %s\n", parser.error_message);
    }

    parser_free(&parser);
    ast_program_free(&program);
    token_list_free(&tokens);
    lexer_free(&lexer);

    return passed;
}

int main(void) {
    int passed = 0;

    passed += run_test("Missing EOF token rejected", 1);
    passed += run_test("Early EOF token rejected", 0);

    printf("\nEOF tests: %d/2 passed.\n", passed);

    return passed == 2 ? 0 : 1;
}
