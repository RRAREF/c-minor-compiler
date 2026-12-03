#include "lexer.h"

#include <stdio.h>

int main(void) {
    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, "", NULL);

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: Empty input: %s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    if (tokens.count != 1 || tokens.items[0].type != TOK_EOF) {
        printf("FAIL: Empty input should produce only EOF.\n");
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: Empty input produces EOF.\n");

    token_list_free(&tokens);
    lexer_free(&lexer);

    tokens = (TokenList){0};
    lexer_init(&lexer, NULL, NULL);

    if (lexer_scan_tokens(&lexer, &tokens)) {
        printf("FAIL: NULL source should be rejected.\n");
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    if (lexer.error_message == NULL) {
        printf("FAIL: NULL source error message missing.\n");
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: NULL source rejected safely: %s\n",
           lexer.error_message);

    token_list_free(&tokens);
    lexer_free(&lexer);

    return 0;
}
