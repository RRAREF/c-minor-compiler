#include "lexer.h"
#include "parser.h"

#include <stdio.h>

typedef struct {
    const char *name;
    const char *source;
} NegativeTest;

int main(void) {
    const NegativeTest tests[] = {
        {
            "Empty function parameter syntax",
            "int main() { return 0; }"
        },
        {
            "Missing function closing parenthesis",
            "int main(void { return 0; }"
        },
        {
            "Missing function opening brace",
            "int main(void) return 0; }"
        },
        {
            "Missing function closing brace",
            "int main(void) { return 0;"
        },
        {
            "Missing local declaration semicolon",
            "int main(void) { int x = 1 return 0; }"
        },
        {
            "Missing variable initializer",
            "int main(void) { int x = ; return 0; }"
        },
        {
            "Missing return semicolon",
            "int main(void) { return 0 }"
        },
        {
            "Missing if opening parenthesis",
            "int main(void) { if 1 return 0; }"
        },
        {
            "Missing if condition",
            "int main(void) { if () return 0; }"
        },
        {
            "Missing while condition",
            "int main(void) { while () return 0; }"
        },
        {
            "Missing while closing parenthesis",
            "int main(void) { while (1 return 0; }"
        },
        {
            "Missing for initializer semicolon",
            "int main(void) { for (int i = 0 i < 3; i = i + 1) ; return 0; }"
        },
        {
            "Missing for closing parenthesis",
            "int main(void) { for (;; return 0; }"
        },
        {
            "Missing break semicolon",
            "int main(void) { break return 0; }"
        },
        {
            "Unexpected expression after break",
            "int main(void) { break 1; return 0; }"
        },
        {
            "Unexpected expression after continue",
            "int main(void) { continue 1; return 0; }"
        },
        {
            "Trailing comma in function arguments",
            "int main(void) { foo(1,); return 0; }"
        },
        {
            "Leading comma in function arguments",
            "int main(void) { foo(,1); return 0; }"
        },
        {
            "Missing function call closing parenthesis",
            "int main(void) { foo(1; return 0; }"
        },
        {
            "Comma operator is unsupported",
            "int main(void) { return 1, 2; }"
        },
        {
            "Unary operator without operand",
            "int main(void) { return !; }"
        },
        {
            "Binary operator without right operand",
            "int main(void) { return 1 + * 2; }"
        },
        {
            "Missing grouped expression closing parenthesis",
            "int main(void) { return (1 + 2; }"
        },
        {
            "Unexpected adjacent expressions",
            "int main(void) { return 1 2; }"
        },
        {
            "Unexpected token after function definition",
            "int main(void) { return 0; } garbage"
        }
    };

    const size_t test_count = sizeof(tests) / sizeof(tests[0]);
    size_t passed = 0;

    for (size_t i = 0; i < test_count; i++) {
        Lexer lexer = {0};
        TokenList tokens = {0};
        Parser parser = {0};
        AstProgram program = {0};

        lexer_init(&lexer, tests[i].source, tests[i].name);

        if (!lexer_scan_tokens(&lexer, &tokens)) {
            fprintf(stderr,
                    "SETUP ERROR: Lexer rejected test %zu: %s\n",
                    i + 1, tests[i].name);

            lexer_free(&lexer);
            token_list_free(&tokens);
            return 2;
        }

        parser_init(&parser, &tokens, tests[i].name);

        if (parser_parse(&parser, &program)) {
            fprintf(stderr,
                    "FAIL: Parser accepted invalid input %zu: %s\n",
                    i + 1, tests[i].name);
        } else {
            printf("PASS: Rejected invalid input %zu: %s\n",
                   i + 1, tests[i].name);
            passed++;
        }

        parser_free(&parser);
        ast_program_free(&program);
        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("\nParser negative tests: %zu/%zu passed.\n",
           passed, test_count);

    if (passed != test_count) {
        fprintf(stderr, "Some invalid inputs were accepted.\n");
        return 1;
    }

    puts("All invalid syntax cases were rejected successfully.");

    return 0;
}
