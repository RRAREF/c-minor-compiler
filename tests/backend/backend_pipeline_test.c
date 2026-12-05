#include "backend.h"
#include "ir.h"
#include "lexer.h"
#include "parser.h"
#include "semantic.h"

#include <stdio.h>

static const char *source =
    "int fact(int n) { "
    "    if (n <= 1) return 1; "
    "    return n * fact(n - 1); "
    "} "
    "int main(void) { "
    "    int sum = 0; "
    "    int touched = 0; "
    "    for (int i = 1; i <= 5; i = i + 1) { "
    "        if (i == 3) continue; "
    "        { int sum = 9; sum = sum + 1; } "
    "        sum = sum + i; "
    "    } "
    "    if (0 && (touched = 1)) return 1; "
    "    if (1 || (touched = 2)) { ; } "
    "    if (sum != 12) return 1; "
    "    if (touched != 0) return 1; "
    "    if (fact(5) != 120) return 1; "
    "    return 0; "
    "}";

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s output.ll\n", argv[0]);
        return 2;
    }

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;
    FILE *output = NULL;

    lexer_init(&lexer, source, "backend_acceptance.cm");
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (success) {
        parser_init(&parser, &tokens, "backend_acceptance.cm");
        success = parser_parse(&parser, &ast);
    }

    if (success) {
        success = semantic_analyze(&ast, &semantic);
    }

    if (success) {
        success = ir_lower_program(&ast, &semantic, &ir);
    }

    if (success) {
        success = ir_validate_program(&ir);
    }

    if (success) {
        output = fopen(argv[1], "w");
        success = output != NULL;
    }

    if (success) {
        success = backend_emit_llvm(&ir, output);
    }

    if (output != NULL && fclose(output) != 0) {
        success = false;
    }

    if (!success) {
        fprintf(stderr, "Backend pipeline test failed.\n");
    } else {
        printf("Lexer, parser, semantic analysis, student IR and LLVM emission passed.\n");
    }

    ir_program_free(&ir);
    semantic_result_free(&semantic);
    ast_program_free(&ast);
    token_list_free(&tokens);
    lexer_free(&lexer);

    if (success) {
        parser_free(&parser);
    }

    return success ? 0 : 1;
}
