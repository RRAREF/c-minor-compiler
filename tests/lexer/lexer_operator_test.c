#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const char *source =
        "a+b-c*d/e%f "
        "a<b a<=b a>b a>=b "
        "a==b a!=b !a a&&b a||b a=b "
        "/* comment # %: */ "
        "x/**/y // line comment # %:\n"
        "z";

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "operator_test.cm");

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: %s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    const TokenType expected[] = {
        TOK_IDENTIFIER,
        TOK_PLUS, TOK_IDENTIFIER,
        TOK_MINUS, TOK_IDENTIFIER,
        TOK_STAR, TOK_IDENTIFIER,
        TOK_SLASH, TOK_IDENTIFIER,
        TOK_PERCENT, TOK_IDENTIFIER,

        TOK_IDENTIFIER, TOK_LESS, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_LESS_EQUAL, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_GREATER, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_GREATER_EQUAL, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_EQUAL_EQUAL, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_BANG_EQUAL, TOK_IDENTIFIER,
        TOK_BANG, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_AND_AND, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_OR_OR, TOK_IDENTIFIER,
        TOK_IDENTIFIER, TOK_ASSIGN, TOK_IDENTIFIER,

        TOK_IDENTIFIER, TOK_IDENTIFIER,
        TOK_IDENTIFIER,
        TOK_EOF
    };

    size_t expected_count = sizeof(expected) / sizeof(expected[0]);

    if (tokens.count != expected_count) {
        printf("FAIL: Expected %zu tokens, got %zu\n",
               expected_count, tokens.count);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    for (size_t i = 0; i < expected_count; i++) {
        if (tokens.items[i].type != expected[i]) {
            printf("FAIL at token %zu: expected %s, got %s\n",
                   i,
                   token_type_name(expected[i]),
                   token_type_name(tokens.items[i].type));
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }
    }

    printf("All %zu expected tokens matched.\n", expected_count);
    printf("Comment handling and operator recognition passed.\n");

    token_list_free(&tokens);
    lexer_free(&lexer);

    return 0;
}
