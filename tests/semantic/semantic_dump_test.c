#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "semantic_dump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int passed = 0;
static int failed = 0;

#define CHECK(condition, description) \
    do { \
        if (condition) { \
            printf("[PASS] %s\n", description); \
            passed++; \
        } else { \
            printf("[FAIL] %s\n", description); \
            failed++; \
        } \
    } while (0)

int main(void) {
    const char *source =
        "int helper(int p);\n"
        "int helper(int q) {\n"
        "    int x = q;\n"
        "    { int x = 2; x = x + 1; }\n"
        "    return x;\n"
        "}\n"
        "int main(void) {\n"
        "    int y = helper(3);\n"
        "    return y;\n"
        "}\n";

    Lexer lexer = {0};
    TokenList tokens = {0};
    Parser parser = {0};
    AstProgram program = {0};
    SemanticResult semantic = {0};

    lexer_init(&lexer, source, "semantic_dump_test.cm");

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    CHECK(lexed, "Dump test source passes lexer");

    bool parsed = false;

    if (lexed) {
        parser_init(&parser, &tokens, "semantic_dump_test.cm");
        parsed = parser_parse(&parser, &program);
    }

    CHECK(parsed, "Dump test source passes parser");

    bool analyzed = false;

    if (parsed) {
        analyzed = semantic_analyze(&program, &semantic);
    }

    CHECK(analyzed, "Dump test source passes semantic analysis");

    FILE *output = tmpfile();
    CHECK(output != NULL, "Temporary output stream is created");

    if (output != NULL && analyzed) {
        bool dumped = semantic_dump_symbols(
            output, &program, &semantic
        );

        CHECK(dumped, "Semantic symbol dump succeeds");

        CHECK(
            fflush(output) == 0 && fseek(output, 0, SEEK_END) == 0,
            "Dump output can be inspected"
        );

        long length = ftell(output);
        CHECK(length > 0, "Dump output is not empty");

        if (length > 0 && fseek(output, 0, SEEK_SET) == 0) {
            char *buffer = calloc((size_t)length + 1, 1);

            if (buffer != NULL) {
                size_t bytes = fread(
                    buffer, 1, (size_t)length, output
                );

                CHECK(
                    bytes == (size_t)length,
                    "Complete dump output is readable"
                );

                CHECK(
                    strstr(buffer, "[SYMBOLS]") != NULL,
                    "Dump contains symbol section"
                );

                CHECK(
                    strstr(buffer, "[SCOPES]") != NULL,
                    "Dump contains scope section"
                );

                CHECK(
                    strstr(buffer, "[RESOLUTIONS]") != NULL,
                    "Dump contains resolution section"
                );

                CHECK(
                    strstr(buffer, "name=helper kind=FUNCTION") != NULL,
                    "Dump includes function symbol"
                );

                CHECK(
                    strstr(buffer, "name=x kind=VARIABLE") != NULL,
                    "Dump includes local variable symbols"
                );

                CHECK(
                    strstr(buffer, "identifier q -> S") != NULL,
                    "Dump includes parameter identifier resolution"
                );

                CHECK(
                    strstr(buffer, "call helper -> S") != NULL,
                    "Dump includes function call resolution"
                );

                CHECK(
                    strstr(buffer, "parent=C") != NULL,
                    "Dump includes parent scope relationships"
                );

                free(buffer);
            } else {
                CHECK(false, "Dump inspection buffer allocation");
            }
        } else {
            CHECK(false, "Dump output rewind");
        }
    }

    if (output != NULL) {
        fclose(output);
    }

    CHECK(
        !semantic_dump_symbols(NULL, &program, &semantic),
        "Dump rejects null output stream"
    );

    semantic_result_free(&semantic);
    ast_program_free(&program);
    parser_free(&parser);
    token_list_free(&tokens);
    lexer_free(&lexer);

    printf("\nPassed: %d\nFailed: %d\n", passed, failed);

    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
