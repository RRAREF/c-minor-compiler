#include "lexer.h"

#include <stdio.h>

int main(void) {
    const char *source =
        "int main(void) {\n"
        "    int x = 10;\n"
        "    x = x + 2;\n"
        "    return x;\n"
        "}\n";

    Lexer lexer;
    TokenList tokens = {0};

    lexer_init(&lexer, source, "smoke.cm");

    if (!lexer_scan_tokens(&lexer, &tokens)) {
        fprintf(stderr, "%s\n", lexer.error_message);
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    for (size_t i = 0; i < tokens.count; i++) {
        printf("%-16s %-10s %zu:%zu\n",
               token_type_name(tokens.items[i].type),
               tokens.items[i].lexeme,
               tokens.items[i].line,
               tokens.items[i].column);
    }

    printf("\nTotal tokens: %zu\n", tokens.count);

    if (tokens.items[tokens.count - 1].type != TOK_EOF) {
        fprintf(stderr, "ERROR: EOF token missing\n");
        token_list_free(&tokens);
        lexer_free(&lexer);
        return 1;
    }

    token_list_free(&tokens);
    lexer_free(&lexer);

    puts("===== LEXER SMOKE TEST PASSED =====");
    return 0;
}
