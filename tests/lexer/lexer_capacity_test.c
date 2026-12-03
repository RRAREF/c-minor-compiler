#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    size_t length = 32768;
    char *source = malloc(length + 1);

    if (source == NULL) {
        printf("FAIL: Memory allocation\n");
        return 1;
    }

    for (size_t i = 0; i < length; i += 2) {
        source[i] = 'x';
        source[i + 1] = ' ';
    }

    source[length] = '\0';

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "capacity_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (!success) {
        printf("FAIL: %s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        free(source);
        return 1;
    }

    size_t identifier_count = tokens.count - 1;

    printf("Input size: %zu bytes\n", length);
    printf("Identifier tokens: %zu\n", identifier_count);
    printf("Total tokens including EOF: %zu\n", tokens.count);

    if (identifier_count < 4000) {
        printf("FAIL: Did not reach 4000 tokens\n");
        token_list_free(&tokens);
        lexer_free(&lexer);
        free(source);
        return 1;
    }

    printf("PASS: 32 KiB input and 4000+ tokens handled.\n");

    token_list_free(&tokens);
    lexer_free(&lexer);
    free(source);

    return 0;
}
