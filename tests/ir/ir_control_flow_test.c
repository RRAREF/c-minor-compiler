#include "ir.h"
#include "lexer.h"
#include "parser.h"
#include "semantic.h"

#include <stdbool.h>
#include <stdio.h>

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

static bool lower_source(
    const char *source,
    const char *filename,
    IrProgram *ir
) {
    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;

    lexer_init(&lexer, source, filename);
    semantic_result_init(&semantic);
    ir_program_init(ir);

    bool lexed = lexer_scan_tokens(&lexer, &tokens);
    bool parsed = false;
    bool analyzed = false;
    bool lowered = false;

    if (lexed) {
        parser_init(&parser, &tokens, filename);
        parsed = parser_parse(&parser, &ast);
    }

    if (parsed) {
        analyzed = semantic_analyze(&ast, &semantic);
    }

    if (analyzed) {
        lowered = ir_lower_program(&ast, &semantic, ir);
    }

    if (lexed) {
        if (parsed) {
            parser_free(&parser);
        }
    }

    token_list_free(&tokens);
    lexer_free(&lexer);
    semantic_result_free(&semantic);
    ast_program_free(&ast);

    return lowered;
}

static bool label_exists(
    const IrFunction *function,
    IrLabelId label
) {
    for (size_t i = 0; i < function->instruction_count; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->kind == IR_INST_LABEL &&
            instruction->label == label) {
            return true;
        }
    }

    return false;
}

static size_t count_jumps_to(
    const IrFunction *function,
    IrLabelId label
) {
    size_t count = 0;

    for (size_t i = 0; i < function->instruction_count; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->kind == IR_INST_JUMP &&
            instruction->label == label) {
            count++;
        }
    }

    return count;
}

static const IrInstruction *find_branch(
    const IrFunction *function,
    size_t branch_number
) {
    size_t current = 0;

    for (size_t i = 0; i < function->instruction_count; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->kind == IR_INST_BRANCH) {
            if (current == branch_number) {
                return instruction;
            }

            current++;
        }
    }

    return NULL;
}

static void check_for_break_continue(void) {
    const char *source =
        "int main(void) {"
        " int x = 0;"
        " for (int i = 0; i < 4; i = i + 1) {"
        "   if (i == 1) continue;"
        "   if (i == 3) break;"
        "   x = x + 1;"
        " }"
        " return x;"
        "}";

    IrProgram ir;
    bool lowered = lower_source(
        source,
        "ir_for_break_continue_test.cm",
        &ir
    );

    CHECK(lowered,
          "For loop with declaration, break, and continue lowers successfully");

    if (lowered && ir.function_count == 1) {
        const IrFunction *function = &ir.functions[0];

        const IrInstruction *loop_branch = find_branch(function, 0);

        size_t branch_count = 0;
        size_t jump_count = 0;

        for (size_t i = 0; i < function->instruction_count; i++) {
            const IrInstruction *instruction =
                &function->instructions[i];

            if (instruction->kind == IR_INST_BRANCH) {
                branch_count++;
            }

            if (instruction->kind == IR_INST_JUMP) {
                jump_count++;
            }
        }

        CHECK(loop_branch != NULL &&
              loop_branch->left.kind != IR_OPERAND_NONE,
              "For loop emits a conditional BRANCH");

        CHECK(branch_count == 3,
              "For loop and two nested if statements emit three BRANCH instructions");

        CHECK(jump_count == 3,
              "Continue, break, and loop-back emit three JUMP instructions");

        bool targets_valid = false;

        if (loop_branch != NULL) {
            IrLabelId condition_label = 0;
            bool condition_found = false;

            for (size_t i = 0; i < function->instruction_count; i++) {
                const IrInstruction *instruction =
                    &function->instructions[i];

                if (instruction->kind == IR_INST_LABEL) {
                    condition_label = instruction->label;
                    condition_found = true;
                    break;
                }
            }

            IrLabelId body_label = loop_branch->true_label;
            IrLabelId exit_label = loop_branch->false_label;

            IrLabelId update_label = 0;
            bool update_found = false;

            for (size_t i = 0; i < function->instruction_count; i++) {
                const IrInstruction *instruction =
                    &function->instructions[i];

                if (instruction->kind == IR_INST_JUMP &&
                    instruction->label != condition_label &&
                    instruction->label != exit_label) {
                    update_label = instruction->label;
                    update_found = true;
                    break;
                }
            }

            targets_valid =
                condition_found &&
                update_found &&
                body_label != exit_label &&
                update_label != body_label &&
                label_exists(function, condition_label) &&
                label_exists(function, body_label) &&
                label_exists(function, update_label) &&
                label_exists(function, exit_label) &&
                count_jumps_to(function, condition_label) == 1 &&
                count_jumps_to(function, update_label) == 1 &&
                count_jumps_to(function, exit_label) == 1;
        }

        CHECK(targets_valid,
              "Continue targets update, break targets exit, and loop-back targets condition");

    } else {
        CHECK(false, "For loop emits a conditional BRANCH");
        CHECK(false, "For loop and two nested if statements emit three BRANCH instructions");
        CHECK(false, "Continue, break, and loop-back emit three JUMP instructions");
        CHECK(false, "Continue targets update, break targets exit, and loop-back targets condition");
    }

    ir_program_free(&ir);
}

static void check_infinite_for_loop(void) {
    const char *source =
        "int main(void) {"
        " for (;;) {"
        "   break;"
        " }"
        " return 0;"
        "}";

    IrProgram ir;
    bool lowered = lower_source(
        source,
        "ir_infinite_for_test.cm",
        &ir
    );

    CHECK(lowered,
          "For loop with omitted initializer, condition, and update lowers successfully");

    if (lowered && ir.function_count == 1) {
        const IrFunction *function = &ir.functions[0];
        const IrInstruction *branch = find_branch(function, 0);

        CHECK(branch != NULL &&
              branch->left.kind == IR_OPERAND_CONSTANT &&
              branch->left.as.constant == 1,
              "Omitted for condition lowers to constant true");

        bool break_targets_exit =
            branch != NULL &&
            count_jumps_to(function, branch->false_label) == 1 &&
            label_exists(function, branch->false_label);

        CHECK(break_targets_exit,
              "Break in an infinite for loop targets its exit label");

    } else {
        CHECK(false, "Omitted for condition lowers to constant true");
        CHECK(false, "Break in an infinite for loop targets its exit label");
    }

    ir_program_free(&ir);
}

static void check_nested_loop_context(void) {
    const char *source =
        "int main(void) {"
        " int x = 0;"
        " while (x < 2) {"
        "   for (int i = 0; i < 2; i = i + 1) {"
        "     break;"
        "   }"
        "   x = x + 1;"
        "   continue;"
        " }"
        " return x;"
        "}";

    IrProgram ir;
    bool lowered = lower_source(
        source,
        "ir_nested_loop_test.cm",
        &ir
    );

    CHECK(lowered,
          "Nested while and for loops with break and continue lower successfully");

    if (lowered && ir.function_count == 1) {
        const IrFunction *function = &ir.functions[0];

        const IrInstruction *outer_branch = find_branch(function, 0);
        const IrInstruction *inner_branch = find_branch(function, 1);

        CHECK(outer_branch != NULL && inner_branch != NULL,
              "Nested loops emit separate conditional BRANCH instructions");

        bool nested_targets_valid = false;

        if (outer_branch != NULL && inner_branch != NULL) {
            IrLabelId outer_condition = 0;
            bool outer_condition_found = false;

            for (size_t i = 0; i < function->instruction_count; i++) {
                const IrInstruction *instruction =
                    &function->instructions[i];

                if (instruction->kind == IR_INST_LABEL) {
                    outer_condition = instruction->label;
                    outer_condition_found = true;
                    break;
                }
            }

            IrLabelId inner_exit = inner_branch->false_label;

            nested_targets_valid =
                outer_condition_found &&
                label_exists(function, outer_condition) &&
                label_exists(function, inner_exit) &&
                count_jumps_to(function, inner_exit) == 1 &&
                count_jumps_to(function, outer_condition) == 2;
        }

        CHECK(nested_targets_valid,
              "Inner break exits the inner loop and outer continue targets the outer condition");

    } else {
        CHECK(false, "Nested loops emit separate conditional BRANCH instructions");
        CHECK(false, "Inner break exits the inner loop and outer continue targets the outer condition");
    }

    ir_program_free(&ir);
}

int main(void) {
    printf("===== IR control-flow tests =====\n\n");

    check_for_break_continue();
    printf("\n");

    check_infinite_for_loop();
    printf("\n");

    check_nested_loop_context();

    printf("\nPassed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
