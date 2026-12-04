#include "lexer.h"
#include "parser.h"

#include <stdio.h>

typedef struct {
    const char *name;
    const char *source;
} PositiveTest;

int main(void) {
    const PositiveTest tests[] = {
        {"Minimal main", "int main(void) { return 0; }"},
        {"Empty function body", "int main(void) {}"},
        {"Void function", "void helper(void) { return; } int main(void) { return 0; }"},
        {"Function prototype", "int helper(void); int main(void) { return 0; }"},
        {"Unnamed prototype parameter", "int helper(int); int main(void) { return 0; }"},
        {"Named prototype parameter", "int helper(int x); int main(void) { return 0; }"},
        {"Multiple parameters", "int helper(int x, int y); int main(void) { return 0; }"},
        {"Function definition with parameter", "int helper(int x) { return x; } int main(void) { return 0; }"},
        {"Multiple function definitions", "int first(void) { return 1; } int main(void) { return first(); }"},
        {"Local declaration", "int main(void) { int x; return 0; }"},
        {"Initialized declaration", "int main(void) { int x = 10; return x; }"},
        {"Multiple local declarations", "int main(void) { int x = 1; int y = 2; return x + y; }"},
        {"Nested block", "int main(void) { { int x = 1; } return 0; }"},
        {"Empty statement", "int main(void) { ; return 0; }"},
        {"Expression statement", "int main(void) { int x = 1; x = x + 1; return x; }"},
        {"If statement", "int main(void) { if (1) return 1; return 0; }"},
        {"If else statement", "int main(void) { if (1) return 1; else return 0; }"},
        {"Nested if statement", "int main(void) { if (1) if (0) return 1; else return 2; return 0; }"},
        {"While loop", "int main(void) { int x = 2; while (x > 0) x = x - 1; return x; }"},
        {"Empty for loop", "int main(void) { for (;;) ; return 0; }"},
        {"For loop with declaration", "int main(void) { for (int i = 0; i < 5; i = i + 1) ; return 0; }"},
        {"For loop with expression initializer", "int main(void) { int i = 0; for (i = 0; i < 5; i = i + 1) ; return i; }"},
        {"For loop with empty condition", "int main(void) { int i = 0; for (; ; i = i + 1) break; return i; }"},
        {"Break statement", "int main(void) { while (1) break; return 0; }"},
        {"Continue statement", "int main(void) { while (1) continue; return 0; }"},
        {"Return without expression", "void helper(void) { return; } int main(void) { return 0; }"},
        {"Zero argument function call", "int helper(void) { return 1; } int main(void) { return helper(); }"},
        {"Multiple call arguments", "int helper(int x, int y) { return x + y; } int main(void) { return helper(1, 2); }"},
        {"Unary expressions", "int main(void) { int x = -1; return !x; }"},
        {"Arithmetic precedence", "int main(void) { return 1 + 2 * 3 - 4 / 2 % 2; }"},
        {"Relational and equality operators", "int main(void) { return 1 < 2 && 3 >= 2 || 4 != 5; }"},
        {"Grouped expression", "int main(void) { return (1 + 2) * (3 - 1); }"},
        {"Right associative assignment", "int main(void) { int x; int y; x = y = 5; return x; }"},
        {"Logical operators", "int main(void) { return (1 && 0) || (2 && 3); }"},
        {"Nested function calls", "int helper(int x) { return x; } int main(void) { return helper(helper(1)); }"}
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
            fprintf(stderr, "SETUP ERROR: Lexer rejected test %zu: %s\n",
                    i + 1, tests[i].name);
            lexer_free(&lexer);
            token_list_free(&tokens);
            return 2;
        }

        parser_init(&parser, &tokens, tests[i].name);

        if (!parser_parse(&parser, &program)) {
            fprintf(stderr, "FAIL: Parser rejected valid input %zu: %s\n",
                    i + 1, tests[i].name);
            if (parser.error_message != NULL) {
                fprintf(stderr, "      %s\n", parser.error_message);
            }
        } else {
            printf("PASS: Accepted valid input %zu: %s\n",
                   i + 1, tests[i].name);
            passed++;
        }

        parser_free(&parser);
        ast_program_free(&program);
        token_list_free(&tokens);
        lexer_free(&lexer);
    }

    printf("\nParser positive tests: %zu/%zu passed.\n",
           passed, test_count);

    if (passed != test_count) {
        fprintf(stderr, "Some valid inputs were rejected.\n");
        return 1;
    }

    puts("All valid syntax cases were accepted successfully.");
    return 0;
}
