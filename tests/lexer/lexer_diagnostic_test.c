#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const char *source = "int x;\n@";
    const char *expected =
        "error[LEXICAL_ERROR]: Unrecognized character "
        "at diagnostic_test.cm:2:1";

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "diagnostic_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (success || lexer.error_message == NULL ||
        strcmp(lexer.error_message, expected) != 0) {
        printf("FAIL: diagnostic format\n");
        printf("Expected: %s\n", expected);
        printf("Actual: %s\n",
               lexer.error_message != NULL
                   ? lexer.error_message : "No error");

        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: severity, category, message, path, line and column\n");

    token_list_free(&tokens);
    lexer_free(&lexer);
    return 0;
}
