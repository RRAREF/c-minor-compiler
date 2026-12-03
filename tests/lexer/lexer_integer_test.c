#include "lexer.h"

#include <stdio.h>
#include <stdint.h>

int main(void) {
    const char *source = "0 1 9 10 999 2147483646 2147483647";

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "integer_test.cm");

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: %s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    const int32_t expected[] = {
        0, 1, 9, 10, 999, 2147483646, 2147483647
    };

    size_t count = sizeof(expected) / sizeof(expected[0]);

    if (tokens.count != count + 1) {
        printf("FAIL: Expected %zu tokens, got %zu\n",
               count + 1, tokens.count);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    for (size_t i = 0; i < count; i++) {
        if (tokens.items[i].type != TOK_INT_LITERAL ||
            tokens.items[i].int_value != expected[i]) {
            printf("FAIL at integer %zu\n", i);
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }
    }

    if (tokens.items[count].type != TOK_EOF) {
        printf("FAIL: EOF token missing\n");
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("All %zu integer boundary tests passed.\n", count);

    token_list_free(&tokens);
    lexer_free(&lexer);

    return 0;
}
