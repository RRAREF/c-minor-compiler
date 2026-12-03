#include "lexer.h"

#include <stdio.h>
#include <string.h>

static int expect_success(const char *source, const char *label) {
    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "edge_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (!success) {
        printf("FAIL: %s -> %s\n", label, lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: %s\n", label);
    token_list_free(&tokens);
    lexer_free(&lexer);
    return 0;
}

static int expect_error(const char *source,
                        const char *expected,
                        const char *label) {
    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "edge_test.cm");
    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (success || lexer.error_message == NULL ||
        strstr(lexer.error_message, expected) == NULL) {
        printf("FAIL: %s -> expected %s, got %s\n",
               label, expected,
               lexer.error_message ? lexer.error_message : "No error");
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    printf("PASS: %s\n", label);
    token_list_free(&tokens);
    lexer_free(&lexer);
    return 0;
}

int main(void) {
    int failures = 0;

    failures += expect_success("int x;\r\nint y;", "CRLF newline");
    failures += expect_success("/* #include %: */ int x;", "Directive symbols inside block comment");
    failures += expect_success("// #include %:\nint x;", "Directive symbols inside line comment");

    failures += expect_error("#include <stdio.h>", "UNSUPPORTED_PREPROCESSING_DIRECTIVE", "Hash directive");
    failures += expect_error("%:include <stdio.h>", "UNSUPPORTED_PREPROCESSING_DIRECTIVE", "Digraph directive");
    failures += expect_error("int x; #include", "UNEXPECTED_CHARACTER", "Hash after a token");
    failures += expect_error("\\\nint x;", "UNSUPPORTED_LINE_SPLICING", "LF line splicing");
    failures += expect_error("\\\r\nint x;", "UNSUPPORTED_LINE_SPLICING", "CRLF line splicing");

    if (failures != 0) {
        printf("\n%d edge tests failed.\n", failures);
        return 1;
    }

    printf("\nAll 8 edge tests passed.\n");
    return 0;
}
