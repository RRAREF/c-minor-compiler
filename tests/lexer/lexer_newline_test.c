#include "lexer.h"

#include <stdio.h>
#include <string.h>

static int test(const char *name, const char *source,
                int expected_success, const char *expected_error) {
    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "newline_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    int passed = (success == expected_success);

    if (expected_error != NULL) {
        passed = passed && lexer.error_message != NULL &&
                 strstr(lexer.error_message, expected_error) != NULL;
    }

    printf("%s: %s\n", passed ? "PASS" : "FAIL", name);

    token_list_free(&tokens);
    lexer_free(&lexer);

    return passed;
}

int main(void) {
    int passed = 0;

    passed += test("LF accepted", "int\nx;", 1, NULL);
    passed += test("CRLF accepted", "int\r\nx;", 1, NULL);
    passed += test("Standalone CR rejected", "int\rx;",
                   0, "UNEXPECTED_CHARACTER");

    printf("%d/3 newline tests passed.\n", passed);

    return passed == 3 ? 0 : 1;
}
