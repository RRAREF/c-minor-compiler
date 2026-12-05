#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>

static int test_token_count(size_t identifier_count, int expected_success) {
    size_t capacity = identifier_count * 3 + 1;
    char *source = malloc(capacity);

    if (source == NULL) {
        printf("FAIL: Memory allocation\n");
        return 0;
    }

    size_t length = 0;

    for (size_t i = 0; i < identifier_count; i++) {
        source[length++] = 'x';
        source[length++] = ' ';

        if ((i + 1) % 100 == 0 && i + 1 < identifier_count) {
            source[length++] = '\n';
        }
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

static int test_line_length(size_t line_length, int expected_success) {
    char *source = malloc(line_length + 2);

    if (source == NULL) {
        printf("FAIL: Memory allocation\n");
        return 0;
    }

    for (size_t i = 0; i < line_length; i++) {
        source[i] = ' ';
    }

    source[line_length] = '\n';
    source[line_length + 1] = '\0';

    Lexer lexer = {0};
    TokenList tokens = {0};

    lexer_init(&lexer, source, "line_length_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    int passed = success == expected_success;

    printf("%s: %zu-character source line %s\n",
        passed ? "PASS" : "FAIL",
        line_length,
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

    passed += test_line_length(2048, 1);
    passed += test_line_length(2049, 0);

    printf("\nLexer capacity tests: %d/4 passed.\n", passed);

    return passed == 4 ? 0 : 1;
}
