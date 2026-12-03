#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const struct {
        const char *source;
        const char *expected;
        const char *label;
    } tests[] = {
        {"do", "UNSUPPORTED_RESERVED_WORD", "Reserved word"},
        {"@", "UNEXPECTED_CHARACTER", "Unknown character"},
        {"'a'", "UNSUPPORTED_CHARACTER_LITERAL", "Character literal"},
        {"?", "UNSUPPORTED_OPERATOR", "Unsupported operator"},
        {"int café;", "UNSUPPORTED_NON_ASCII_CHARACTER", "Non-ASCII character"}
    };

    size_t count = sizeof(tests) / sizeof(tests[0]);

    for (size_t i = 0; i < count; i++) {
        Lexer lexer;
        TokenList tokens = {0};

        lexer_init(&lexer, tests[i].source, "unsupported_test.cm");

        bool success = lexer_scan_tokens(&lexer, &tokens);

        if (success || lexer.error_message == NULL ||
            strstr(lexer.error_message, tests[i].expected) == NULL) {
            printf("FAIL: %s\n", tests[i].label);
            printf("Expected: %s\n", tests[i].expected);
            printf("Actual: %s\n",
                   lexer.error_message ? lexer.error_message : "No error");

            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }

        printf("PASS: %s -> %s\n",
               tests[i].label, tests[i].expected);

        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("\nAll %zu unsupported-input tests passed.\n", count);
    return 0;
}
