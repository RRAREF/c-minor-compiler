#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const char *invalid[] = {
        "00",
        "012",
        "0x10",
        "0b10",
        "4u",
        "1.0",
        "0.1",
        "123abc",
        "1e+3"
    };

    const size_t count = sizeof(invalid) / sizeof(invalid[0]);

    for (size_t i = 0; i < count; i++) {
        Lexer lexer;
        TokenList tokens = {0};

        lexer_init(&lexer, invalid[i], "number_test.cm");
        bool success = lexer_scan_tokens(&lexer, &tokens);

        if (success || lexer.error_message == NULL ||
            strstr(lexer.error_message, "INVALID_INTEGER_LITERAL") == NULL) {
            printf("FAIL: %s was not rejected as an invalid integer\n",
                   invalid[i]);
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }

        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("All %zu malformed integer tests passed.\n", count);
    return 0;
}
