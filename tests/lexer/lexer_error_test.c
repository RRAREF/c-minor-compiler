#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const struct {
        const char *source;
        const char *expected;
    } tests[] = {
        {"012", "INVALID_INTEGER_LITERAL"},
        {"0x10", "INVALID_INTEGER_LITERAL"},
        {"2147483648", "INTEGER_LITERAL_OUT_OF_RANGE"},
        {"123abc", "INVALID_INTEGER_LITERAL"},
        {"++", "UNSUPPORTED_OPERATOR"},
        {"#include <stdio.h>", "UNSUPPORTED_PREPROCESSING_DIRECTIVE"},
        {"/* unfinished", "UNTERMINATED_BLOCK_COMMENT"},
        {"\"hello\"", "UNSUPPORTED_STRING_LITERAL"}
    };

    size_t count = sizeof(tests) / sizeof(tests[0]);

    for (size_t i = 0; i < count; i++) {
        Lexer lexer;
        TokenList tokens = {0};

        lexer_init(&lexer, tests[i].source, "error_test.cm");

        bool success = lexer_scan_tokens(&lexer, &tokens);

        if (success || lexer.error_message == NULL ||
            strstr(lexer.error_message, tests[i].expected) == NULL) {
            printf("FAIL: %s\n", tests[i].source);
            printf("Expected: %s\n", tests[i].expected);
            printf("Actual: %s\n",
                   lexer.error_message ? lexer.error_message : "No error");
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }

        printf("PASS: %-22s -> %s\n",
               tests[i].source, tests[i].expected);

        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("\n%d/%zu invalid input tests passed.\n", (int)count, count);
    return 0;
}
