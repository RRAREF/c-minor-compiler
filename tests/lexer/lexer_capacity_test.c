#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int test_token_count(size_t identifier_count, int expected_success) {
    size_t length = identifier_count * 2;
    char *source = malloc(length + 1);

    if (source == NULL) {
        printf("FAIL: Memory allocation\n");
        return 0;
    }

    for (size_t i = 0; i < identifier_count; i++) {
        source[i * 2] = 'x';
        source[i * 2 + 1] = ' ';
    }

    source[length] = '\0';

    Lexer lexer = {0};
    TokenList tokens = {0};

    lexer_init(&lexer, source, "capacity_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    int passed = success == expected_success;

    if (expected_success && success) {
        passed = tokens.count == identifier_count + 1;
    }

    printf("%s: %zu identifier tokens %s\n",
        passed ? "PASS" : "FAIL",
        identifier_count,
        expected_success ? "accepted" : "rejected");

    if (!passed && lexer.error_message != NULL) {
        printf("  %s\n", lexer.error_message);
    }

    token_list_free(&tokens);
    lexer_free(&lexer);
    free(source);

    return passed;
}

int main(void) {
    int passed = 0;

    passed += test_token_count(4000, 1);
    passed += test_token_count(4001, 0);

    printf("\nLexer capacity tests: %d/2 passed.\n", passed);

    return passed == 2 ? 0 : 1;
}
