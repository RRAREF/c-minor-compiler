#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check_source(
    const char *name,
    const char *source,
    int expected_success
) {
    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};

    lexer_init(&lexer, source, name);

    int success = lexer_scan_tokens(&lexer, &tokens);

    if (success) {
        parser_init(&parser, &tokens, name);
        success = parser_parse(&parser, &program);
    }

    int passed = success == expected_success;

    if (passed) {
        printf("PASS: %s\n", name);
    } else {
        printf("FAIL: %s (expected %s, got %s)\n",
               name,
               expected_success ? "accept" : "reject",
               success ? "accept" : "reject");

        if (lexer.error_message != NULL) {
            printf("      Lexer: %s\n", lexer.error_message);
        }

        if (parser.error_message != NULL) {
            printf("      Parser: %s\n", parser.error_message);
        }
    }

    parser_free(&parser);
    ast_program_free(&program);
    token_list_free(&tokens);
    lexer_free(&lexer);

    return passed;
}

static char *build_functions(size_t count) {
    char *source = calloc(1, 32768);
    if (source == NULL) return NULL;

    size_t position = 0;

    for (size_t i = 0; i + 1 < count; i++) {
        position += (size_t)sprintf(
            source + position,
            "void f%zu(void); ",
            i
        );
    }

    sprintf(
        source + position,
        "int main(void) { return 0; }"
    );

    return source;
}

static char *build_prototypes_and_definitions(size_t count) {
    char *source = calloc(1, 32768);
    if (source == NULL) return NULL;

    size_t position = 0;

    for (size_t i = 0; i < count; i++) {
        position += (size_t)sprintf(
            source + position,
            "void f%zu(void); ",
            i
        );
    }

    for (size_t i = 0; i < count; i++) {
        position += (size_t)sprintf(
            source + position,
            "void f%zu(void) {} ",
            i
        );
    }

    sprintf(
        source + position,
        "int main(void) { return 0; }"
    );

    return source;
}

static char *build_parameters(size_t count) {
    char *source = calloc(1, 4096);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(source + position, "void f(");

    for (size_t i = 0; i < count; i++) {
        position += (size_t)sprintf(
            source + position,
            "%sint p%zu",
            i == 0 ? "" : ", ",
            i
        );
    }

    position += (size_t)sprintf(
        source + position,
        "); int main(void) { return 0; }"
    );

    return source;
}

static char *build_locals(size_t count) {
    char *source = calloc(1, 8192);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) { "
    );

    for (size_t i = 0; i < count; i++) {
        position += (size_t)sprintf(
            source + position,
            "int v%zu; ",
            i
        );
    }

    sprintf(source + position, "return 0; }");

    return source;
}

static char *build_blocks(size_t depth) {
    char *source = calloc(1, 4096);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) { "
    );

    for (size_t i = 1; i < depth; i++) {
        source[position++] = '{';
        source[position++] = ' ';
    }

    position += (size_t)sprintf(
        source + position,
        "return 0; "
    );

    for (size_t i = 1; i < depth; i++) {
        source[position++] = '}';
        source[position++] = ' ';
    }

    sprintf(source + position, "}");

    return source;
}

static char *build_group_expression(size_t groups) {
    char *source = calloc(1, 4096);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) { return "
    );

    for (size_t i = 0; i < groups; i++) {
        source[position++] = '(';
    }

    source[position++] = '1';

    for (size_t i = 0; i < groups; i++) {
        source[position++] = ')';
    }

    sprintf(source + position, "; }");

    return source;
}

static char *build_unary_expression(size_t operators) {
    char *source = calloc(1, 4096);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) { return "
    );

    for (size_t i = 0; i < operators; i++) {
        source[position++] = '!';
    }

    sprintf(source + position, "1; }");

    return source;
}

static char *build_nested_unary_expression(size_t operators) {
    char *source = calloc(1, 4096);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) { return "
    );

    for (size_t i = 0; i < operators; i++) {
        source[position++] = '-';

        if (i + 1 < operators) {
            source[position++] = '(';
        }
    }

    source[position++] = '1';

    for (size_t i = 1; i < operators; i++) {
        source[position++] = ')';
    }

    sprintf(source + position, "; }");

    return source;
}

static char *build_token_source(size_t empty_statements) {
    char *source = calloc(1, 8192);
    if (source == NULL) return NULL;

    size_t position = 0;

    position += (size_t)sprintf(
        source + position,
        "int main(void) {\n"
    );

    for (size_t i = 0; i < empty_statements; i++) {
        source[position++] = ';';

        if ((i + 1) % 100 == 0) {
            source[position++] = '\n';
        }
    }

    sprintf(source + position, "\nreturn 0; }\n");

    return source;
}

static char *build_size_source(size_t target_size) {
    const char *program = "int main(void) { return 0; }";

    size_t program_length = strlen(program);

    if (target_size < program_length + 4) {
        return NULL;
    }

    char *source = malloc(target_size + 1);
    if (source == NULL) return NULL;

    size_t comment_content = target_size - program_length - 4;

    source[0] = '/';
    source[1] = '*';

    for (size_t i = 0; i < comment_content; i++) {
        source[2 + i] = ((i + 1) % 1000 == 0) ? '\n' : 'a';
    }

    size_t position = 2 + comment_content;

    source[position++] = '*';
    source[position++] = '/';

    memcpy(source + position, program, program_length);

    source[target_size] = '\0';

    return source;
}

int main(void) {
    size_t passed = 0;
    size_t total = 0;

    char *source;

#define RUN_TEST(name, input, expected)             \
    do {                                            \
        total++;                                    \
        passed += (size_t)check_source(             \
            name, input, expected                   \
        );                                          \
    } while (0)

    puts("\nFUNCTION LIMIT TESTS");

    source = build_functions(32);
    if (source == NULL) return 2;
    RUN_TEST("32 functions accepted", source, 1);
    free(source);

    source = build_functions(33);
    if (source == NULL) return 2;
    RUN_TEST("33 functions rejected", source, 0);
    free(source);

    source = build_prototypes_and_definitions(31);
    if (source == NULL) return 2;
    RUN_TEST(
        "31 prototypes and definitions plus main accepted",
        source,
        1
    );
    free(source);

    source = build_prototypes_and_definitions(32);
    if (source == NULL) return 2;
    RUN_TEST(
        "32 prototypes and definitions plus main rejected",
        source,
        0
    );
    free(source);

    puts("\nPARAMETER LIMIT TESTS");

    source = build_parameters(6);
    if (source == NULL) return 2;
    RUN_TEST("6 parameters accepted", source, 1);
    free(source);

    source = build_parameters(7);
    if (source == NULL) return 2;
    RUN_TEST("7 parameters rejected", source, 0);
    free(source);

    puts("\nLOCAL DECLARATION LIMIT TESTS");

    source = build_locals(64);
    if (source == NULL) return 2;
    RUN_TEST("64 local declarations accepted", source, 1);
    free(source);

    source = build_locals(65);
    if (source == NULL) return 2;
    RUN_TEST("65 local declarations rejected", source, 0);
    free(source);

    puts("\nBLOCK NESTING TESTS");

    source = build_blocks(16);
    if (source == NULL) return 2;
    RUN_TEST("16 nested block levels accepted", source, 1);
    free(source);

    source = build_blocks(17);
    if (source == NULL) return 2;
    RUN_TEST("17 nested block levels rejected", source, 0);
    free(source);

    puts("\nGROUP EXPRESSION DEPTH TESTS");

    source = build_group_expression(16);
    if (source == NULL) return 2;
    RUN_TEST("16 nested parentheses accepted", source, 1);
    free(source);

    source = build_group_expression(17);
    if (source == NULL) return 2;
    RUN_TEST("17 nested parentheses rejected", source, 0);
    free(source);

    puts("\nUNARY EXPRESSION DEPTH TESTS");

    source = build_unary_expression(16);
    if (source == NULL) return 2;
    RUN_TEST("16 unary operators accepted", source, 1);
    free(source);

    source = build_unary_expression(17);
    if (source == NULL) return 2;
    RUN_TEST("17 unary operators rejected", source, 0);
    free(source);

    source = build_nested_unary_expression(16);
    if (source == NULL) return 2;
    RUN_TEST("16 nested unary operators accepted", source, 1);
    free(source);

    puts("\nTOKEN LIMIT TESTS");

    source = build_token_source(3990);
    if (source == NULL) return 2;
    RUN_TEST("4000 tokens accepted", source, 1);
    free(source);

    source = build_token_source(3991);
    if (source == NULL) return 2;
    RUN_TEST("4001 tokens rejected", source, 0);
    free(source);

    puts("\nSOURCE SIZE LIMIT TESTS");

    source = build_size_source(CMINOR_MAX_SOURCE_BYTES);
    if (source == NULL) return 2;
    RUN_TEST("32 KiB source accepted", source, 1);
    free(source);

    source = build_size_source(CMINOR_MAX_SOURCE_BYTES + 1);
    if (source == NULL) return 2;
    RUN_TEST("32 KiB plus one byte rejected", source, 0);
    free(source);

    printf("\nParser limit tests: %zu/%zu passed.\n", passed, total);

    if (passed != total) {
        puts("Some boundary tests failed.");
        return 1;
    }

    puts("All parser boundary tests passed.");

    return 0;
}
