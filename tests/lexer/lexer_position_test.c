#include "lexer.h"

#include <stdio.h>

int main(void) {
    const char *source =
        "int x;\n"
        "  return x;\n"
        "z";

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "position_test.cm");

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: %s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    const size_t expected_lines[] = {1, 1, 1, 2, 2, 2, 3, 3};
    const size_t expected_columns[] = {1, 5, 6, 3, 10, 11, 1, 2};

    if (tokens.count != 8) {
        printf("FAIL: Expected 8 tokens, got %zu\n", tokens.count);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    for (size_t i = 0; i < tokens.count; i++) {
        if (tokens.items[i].line != expected_lines[i] ||
            tokens.items[i].column != expected_columns[i]) {
            printf("FAIL at token %zu (%s): expected %zu:%zu, got %zu:%zu\n",
                   i, token_type_name(tokens.items[i].type),
                   expected_lines[i], expected_columns[i],
                   tokens.items[i].line, tokens.items[i].column);

            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }
    }

    printf("All token line/column positions are correct.\n");

    token_list_free(&tokens);
    lexer_free(&lexer);
    return 0;
}
