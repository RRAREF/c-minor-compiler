#include "lexer.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    const char *reserved[] = {
        "alignas", "alignof", "auto", "bool", "case", "char",
        "const", "constexpr", "default", "do", "double",
        "enum", "extern", "false", "float", "goto", "inline",
        "long", "nullptr", "register", "restrict", "short",
        "signed", "sizeof", "static", "static_assert",
        "struct", "switch", "thread_local", "true", "typedef",
        "typeof", "typeof_unqual", "union", "unsigned",
        "volatile", "_Alignas", "_Alignof", "_Atomic",
        "_BitInt", "_Bool", "_Complex", "_Decimal32",
        "_Decimal64", "_Decimal128", "_Generic",
        "_Imaginary", "_Noreturn", "_Static_assert",
        "_Thread_local"
    };

    size_t count = sizeof(reserved) / sizeof(reserved[0]);

    for (size_t i = 0; i < count; i++) {
        Lexer lexer;
        TokenList tokens = {0};

        lexer_init(&lexer, reserved[i], "keyword_test.cm");
        bool success = lexer_scan_tokens(&lexer, &tokens);

        if (success || lexer.error_message == NULL ||
            strstr(lexer.error_message, "UNSUPPORTED_RESERVED_WORD") == NULL) {
            printf("FAIL: %s was not rejected correctly\n", reserved[i]);
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }

        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("All %zu reserved words rejected correctly.\n", count);

    const char *supported[] = {
        "int", "void", "if", "else", "while",
        "for", "break", "continue", "return"
    };

    const TokenType expected[] = {
        TOK_INT, TOK_VOID, TOK_IF, TOK_ELSE, TOK_WHILE,
        TOK_FOR, TOK_BREAK, TOK_CONTINUE, TOK_RETURN
    };

    for (size_t i = 0; i < sizeof(supported) / sizeof(supported[0]); i++) {
        Lexer lexer;
        TokenList tokens = {0};

        lexer_init(&lexer, supported[i], "keyword_test.cm");
        bool success = lexer_scan_tokens(&lexer, &tokens);

        if (!success || tokens.count != 2 ||
            tokens.items[0].type != expected[i]) {
            printf("FAIL: Supported keyword %s\n", supported[i]);
            token_list_free(&tokens);
            lexer_free(&lexer);
            return 1;
        }

        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("All 9 supported keywords recognized correctly.\n");
    return 0;
}
