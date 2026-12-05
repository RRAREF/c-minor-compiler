#include "backend.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool backend_emit_operand(FILE *output, IrOperand operand) {
    switch (operand.kind) {
        case IR_OPERAND_CONSTANT:
            return fprintf(
                output, "%" PRId32, operand.as.constant
            ) >= 0;

        case IR_OPERAND_TEMP:
            return fprintf(
                output, "%%t%" PRIu32, operand.as.temp
            ) >= 0;

        default:
            return false;
    }
}

static const char *backend_binary_opcode(IrBinaryOperator op) {
    switch (op) {
        case IR_BINARY_ADD: return "add";
        case IR_BINARY_SUB: return "sub";
        case IR_BINARY_MUL: return "mul";
        case IR_BINARY_DIV: return "sdiv";
        case IR_BINARY_REM: return "srem";
        default: return NULL;
    }
}

static const char *backend_compare_predicate(IrBinaryOperator op) {
    switch (op) {
        case IR_BINARY_LESS: return "slt";
        case IR_BINARY_LESS_EQUAL: return "sle";
        case IR_BINARY_GREATER: return "sgt";
        case IR_BINARY_GREATER_EQUAL: return "sge";
        case IR_BINARY_EQUAL: return "eq";
        case IR_BINARY_NOT_EQUAL: return "ne";
        default: return NULL;
    }
}

static bool backend_emit_binary(
    FILE *output,
    const IrInstruction *instruction
) {
    const char *opcode =
        backend_binary_opcode(instruction->binary_operator);

    if (opcode != NULL) {
        return fprintf(
            output, "  %%t%" PRIu32 " = %s i32 ",
            instruction->result, opcode
        ) >= 0 &&
        backend_emit_operand(output, instruction->left) &&
        fprintf(output, ", ") >= 0 &&
        backend_emit_operand(output, instruction->right) &&
        fprintf(output, "\n") >= 0;
    }

    const char *predicate =
        backend_compare_predicate(instruction->binary_operator);

    if (predicate == NULL) {
        return false;
    }

    return fprintf(
        output,
        "  %%cmp%" PRIu32 " = icmp %s i32 ",
        instruction->result, predicate
    ) >= 0 &&
    backend_emit_operand(output, instruction->left) &&
    fprintf(output, ", ") >= 0 &&
    backend_emit_operand(output, instruction->right) &&
    fprintf(
        output,
        "\n  %%t%" PRIu32 " = zext i1 %%cmp%" PRIu32 " to i32\n",
        instruction->result,
        instruction->result
    ) >= 0;
}

static bool backend_emit_call(
    FILE *output,
    const IrInstruction *instruction
) {
    bool has_result = instruction->result != IR_NO_TEMP;

    if (has_result) {
        if (fprintf(
                output, "  %%t%" PRIu32 " = ",
                instruction->result
            ) < 0) {
            return false;
        }
    } else if (fprintf(output, "  ") < 0) {
        return false;
    }

    if (fprintf(
            output, "call %s @%s(",
            has_result ? "i32" : "void",
            instruction->callee
        ) < 0) {
        return false;
    }

    for (size_t i = 0; i < instruction->argument_count; i++) {
        if (i > 0 && fprintf(output, ", ") < 0) {
            return false;
        }

        if (fprintf(output, "i32 ") < 0 ||
            !backend_emit_operand(output, instruction->arguments[i])) {
            return false;
        }
    }

    return fprintf(output, ")\n") >= 0;
}

static bool backend_emit_instruction(
    FILE *output,
    const IrInstruction *instruction,
    size_t instruction_index
) {
    switch (instruction->kind) {
        case IR_INST_CONST:
            return fprintf(
                output, "  %%t%" PRIu32 " = add i32 0, ",
                instruction->result
            ) >= 0 &&
            backend_emit_operand(output, instruction->left) &&
            fprintf(output, "\n") >= 0;

        case IR_INST_LOAD:
            return fprintf(
                output,
                "  %%t%" PRIu32 " = load i32, ptr %%v%" PRIu32 "\n",
                instruction->result,
                instruction->variable
            ) >= 0;

        case IR_INST_STORE:
            return fprintf(output, "  store i32 ") >= 0 &&
            backend_emit_operand(output, instruction->left) &&
            fprintf(
                output, ", ptr %%v%" PRIu32 "\n",
                instruction->variable
            ) >= 0;

        case IR_INST_UNARY:
            if (instruction->unary_operator == IR_UNARY_PLUS) {
                return fprintf(
                    output, "  %%t%" PRIu32 " = add i32 0, ",
                    instruction->result
                ) >= 0 &&
                backend_emit_operand(output, instruction->left) &&
                fprintf(output, "\n") >= 0;
            }

            if (instruction->unary_operator == IR_UNARY_MINUS) {
                return fprintf(
                    output, "  %%t%" PRIu32 " = sub i32 0, ",
                    instruction->result
                ) >= 0 &&
                backend_emit_operand(output, instruction->left) &&
                fprintf(output, "\n") >= 0;
            }

            if (instruction->unary_operator == IR_UNARY_LOGICAL_NOT) {
                return fprintf(
                    output,
                    "  %%cmp%" PRIu32 " = icmp eq i32 ",
                    instruction->result
                ) >= 0 &&
                backend_emit_operand(output, instruction->left) &&
                fprintf(
                    output,
                    ", 0\n  %%t%" PRIu32
                    " = zext i1 %%cmp%" PRIu32 " to i32\n",
                    instruction->result,
                    instruction->result
                ) >= 0;
            }

            return false;

        case IR_INST_BINARY:
            return backend_emit_binary(output, instruction);

        case IR_INST_BOOL_NORMALIZE:
            return fprintf(
                output,
                "  %%cmp%" PRIu32 " = icmp ne i32 ",
                instruction->result
            ) >= 0 &&
            backend_emit_operand(output, instruction->left) &&
            fprintf(
                output,
                ", 0\n  %%t%" PRIu32
                " = zext i1 %%cmp%" PRIu32 " to i32\n",
                instruction->result,
                instruction->result
            ) >= 0;

        case IR_INST_CALL:
            return backend_emit_call(output, instruction);

        case IR_INST_LABEL:
            return fprintf(
                output, "L%" PRIu32 ":\n",
                instruction->label
            ) >= 0;

        case IR_INST_JUMP:
            return fprintf(
                output, "  br label %%L%" PRIu32 "\n",
                instruction->label
            ) >= 0;

        case IR_INST_BRANCH:
            return fprintf(
                output, "  %%cond%zu = icmp ne i32 ",
                instruction_index
            ) >= 0 &&
            backend_emit_operand(output, instruction->left) &&
            fprintf(
                output,
                ", 0\n  br i1 %%cond%zu"
                ", label %%L%" PRIu32
                ", label %%L%" PRIu32 "\n",
                instruction_index,
                instruction->true_label,
                instruction->false_label
            ) >= 0;

        case IR_INST_RETURN:
            if (instruction->left.kind == IR_OPERAND_NONE) {
                return fprintf(output, "  ret void\n") >= 0;
            }

            return fprintf(output, "  ret i32 ") >= 0 &&
            backend_emit_operand(output, instruction->left) &&
            fprintf(output, "\n") >= 0;

        default:
            return false;
    }
}

static bool backend_emit_function(
    const IrFunction *function,
    FILE *output
) {
    const char *return_type =
        function->return_type == IR_TYPE_INT ? "i32" : "void";

    if (fprintf(
            output, "define %s%s @%s(",
            /* Only main is exported, so user names such as _start
               cannot clash with system symbols at link time. */
            strcmp(function->name, "main") == 0 ? "" : "internal ",
            return_type, function->name
        ) < 0) {
        return false;
    }

    for (size_t i = 0; i < function->parameter_count; i++) {
        if (i > 0 && fprintf(output, ", ") < 0) {
            return false;
        }

        if (fprintf(
                output, "i32 %%arg%zu", i
            ) < 0) {
            return false;
        }
    }

    if (fprintf(output, ") {\nentry:\n") < 0) {
        return false;
    }

    for (size_t i = 0; i < function->variable_count; i++) {
        if (fprintf(
                output, "  %%v%zu = alloca i32\n", i
            ) < 0) {
            return false;
        }
    }

    for (size_t i = 0; i < function->parameter_count; i++) {
        if (fprintf(
                output,
                "  store i32 %%arg%zu, ptr %%v%" PRIu32 "\n",
                i,
                function->parameter_ids[i]
            ) < 0) {
            return false;
        }
    }

    bool terminated = false;
    size_t dead_block = 0;

    for (size_t i = 0; i < function->instruction_count; i++) {
        const IrInstruction *instruction = &function->instructions[i];

        if (instruction->kind == IR_INST_LABEL) {
            if (!terminated &&
                fprintf(
                    output,
                    "  br label %%L%" PRIu32 "\n",
                    instruction->label
                ) < 0) {
                return false;
            }

            if (!backend_emit_instruction(output, instruction, i)) {
                return false;
            }

            terminated = false;
            continue;
        }

        if (terminated) {
            if (fprintf(
                    output, "dead%zu:\n", dead_block++
                ) < 0) {
                return false;
            }

            terminated = false;
        }

        if (!backend_emit_instruction(output, instruction, i)) {
            return false;
        }

        if (instruction->kind == IR_INST_JUMP ||
            instruction->kind == IR_INST_BRANCH ||
            instruction->kind == IR_INST_RETURN) {
            terminated = true;
        }
    }

    if (!terminated) {
        if (function->return_type == IR_TYPE_VOID) {
            if (fprintf(output, "  ret void\n") < 0) {
                return false;
            }
        } else if (fprintf(output, "  unreachable\n") < 0) {
            return false;
        }
    }

    return fprintf(output, "}\n\n") >= 0;
}

bool backend_emit_llvm(const IrProgram *program, FILE *output) {
    if (program == NULL ||
        output == NULL ||
        !ir_validate_program(program) ||
        program->function_count == 0 ||
        program->functions == NULL) {
        return false;
    }

    if (fprintf(
            output,
            "; Generated from validated C Minor student IR\n"
            "source_filename = \"cminor\"\n"
            "target triple = \"x86_64-pc-linux-gnu\"\n\n"
        ) < 0) {
        return false;
    }

    for (size_t i = 0; i < program->function_count; i++) {
        if (!backend_emit_function(
                &program->functions[i], output)) {
            return false;
        }
    }

    return !ferror(output);
}
