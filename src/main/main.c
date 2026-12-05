#define _POSIX_C_SOURCE 200809L

#include "../lexer/lexer.h"
#include "../parser/parser.h"
#include "../semantic/semantic.h"
#include "../semantic/semantic_dump.h"
#include "../ir/ir.h"
#include "../backend/backend.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

typedef enum {
    MODE_COMPILE,
    MODE_CHECK,
    MODE_TOKENS,
    MODE_AST,
    MODE_SYMBOLS,
    MODE_IR,
    MODE_BACKEND_IR
} Mode;

static void print_help(const char *program) {
    printf(
        "C Minor Compiler\n"
        "Usage: %s [options] input.cm\n\n"
        "Options:\n"
        "  -o FILE                 Output file\n"
        "  --check                 Check source without generating assembly\n"
        "  --dump-tokens           Print lexer tokens\n"
        "  --dump-ast              Print AST summary\n"
        "  --dump-symbols          Print semantic symbols and scopes\n"
        "  --dump-ir               Print student IR\n"
        "  --emit-backend-ir       Emit LLVM IR instead of assembly\n"
        "  --backend=llvm          Select LLVM backend\n"
        "  --capabilities          Show compiler capabilities\n"
        "  --version               Show compiler version\n"
        "  --help                  Show this help\n",
        program
    );
}

/* Ask the installed llc for its version; no shell is involved. */
static void print_llc_version(void) {
    int fd[2];
    char text[4096];
    size_t used = 0;

    fflush(stdout);

    if (pipe(fd) == 0) {
        pid_t child = fork();

        if (child == 0) {
            dup2(fd[1], STDOUT_FILENO);
            close(fd[0]);
            close(fd[1]);
            execlp("llc", "llc", "--version", (char *)NULL);
            _exit(127);
        }

        close(fd[1]);

        ssize_t got;
        while (used < sizeof(text) - 1 &&
               (got = read(fd[0], text + used,
                           sizeof(text) - 1 - used)) > 0) {
            used += (size_t)got;
        }

        close(fd[0]);

        if (child > 0) {
            waitpid(child, NULL, 0);
        }
    }

    text[used] = '\0';
    const char *found = strstr(text, "LLVM version ");

    if (found == NULL) {
        puts("Installed backend version: llc not available");
    } else {
        printf("Installed backend version: %.*s\n",
               (int)strcspn(found, "\n"), found);
    }
}

static void print_capabilities(void) {
    puts("C Minor Compiler capabilities");
    puts("Implementation language: C11");
    puts("Target: x86_64-pc-linux-gnu");
    puts("Object format: ELF");
    puts("ABI: System V AMD64");
    puts("Backend: LLVM llc");
    print_llc_version();
    puts("C Minor language profile: SRS 1.0");
    puts("Source extensions: .cm, .c");
    puts("Maximum source size: 32768 bytes");
    puts("Maximum source line length: 2048 characters");
    puts("Maximum tokens: 4000");
    puts("Maximum block nesting: 16");
    puts("Maximum expression nesting: 16");
    puts("Maximum user functions: 32");
    puts("Maximum function parameters: 6");
    puts("Maximum local declarations per block: 64");
    puts("Preprocessing: unsupported");
    puts("Optional language extensions: none");
    puts("Student IR: supported");
    puts("LLVM textual IR emission: supported");
    puts("Native assembly emission: supported");
}

static char *read_source(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        fprintf(stderr, "error[IO_ERROR]: cannot open '%s': %s\n",
                path, strerror(errno));
        return NULL;
    }

    char *source = malloc(32769);
    if (source == NULL) {
        fclose(file);
        fprintf(stderr, "error[IO_ERROR]: out of memory\n");
        return NULL;
    }

    size_t count = fread(source, 1, 32769, file);

    if (ferror(file)) {
        fprintf(stderr, "error[IO_ERROR]: cannot read '%s'\n", path);
        free(source);
        fclose(file);
        return NULL;
    }

    fclose(file);

    if (count > 32768) {
        fprintf(stderr,
                "error[LIMIT_ERROR]: source exceeds 32768 bytes at %s:1:1\n",
                path);
        free(source);
        return NULL;
    }

    const char *nul = memchr(source, '\0', count);

    if (nul != NULL) {
        size_t line = 1;
        size_t column = 1;

        for (const char *p = source; p < nul; p++) {
            if (*p == '\n') {
                line++;
                column = 1;
            } else {
                column++;
            }
        }

        fprintf(stderr,
                "error[LEXICAL_ERROR]: source contains a NUL byte "
                "at %s:%zu:%zu\n", path, line, column);
        free(source);
        return NULL;
    }

    source[count] = '\0';
    return source;
}

static void print_semantic_diagnostics(const SemanticResult *result,
                                       const char *input_path) {
    for (size_t i = 0; i < result->diagnostic_count; i++) {
        const SemanticDiagnostic *d = &result->diagnostics[i];
        const char *path = d->span.source_path != NULL
            ? d->span.source_path : input_path;

        /* Whole-file errors (no main) have no span: report 1:1. */
        fprintf(stderr, "%s:%zu:%zu: error[%s]: %s\n",
                path,
                d->span.start.line != 0 ? d->span.start.line : 1,
                d->span.start.column != 0 ? d->span.start.column : 1,
                semantic_diagnostic_code_name(d->code),
                d->message != NULL ? d->message : "semantic error");
    }
}

static void dump_tokens(const TokenList *tokens) {
    puts("[TOKENS]");

    for (size_t i = 0; i < tokens->count; i++) {
        const Token *token = &tokens->items[i];

        printf("%-20s %-20s %zu:%zu",
               token_type_name(token->type),
               token->lexeme != NULL ? token->lexeme : "",
               token->line,
               token->column);

        if (token->type == TOK_INT_LITERAL) {
            printf(" value=%d", token->int_value);
        }

        putchar('\n');
    }
}


static void ast_indent(int depth) {
    for (int i = 0; i < depth; i++) {
        printf("  ");
    }
}

static void ast_print_span(const AstSourceSpan *span) {
    const char *path = span->source_path != NULL
        ? span->source_path : "<input>";

    printf(" [%s:%zu:%zu-%zu:%zu]",
           path,
           span->start.line,
           span->start.column,
           span->end.line,
           span->end.column);
}

static const char *ast_type_name(AstType type) {
    return type == AST_TYPE_INT ? "int" : "void";
}

static void dump_ast_expr(const AstExpr *expr, int depth);
static void dump_ast_stmt(const AstStmt *stmt, int depth);
static void dump_ast_block(const AstBlock *block, int depth);

static void dump_ast_expr(const AstExpr *expr, int depth) {
    ast_indent(depth);

    if (expr == NULL) {
        puts("<null expression>");
        return;
    }

    switch (expr->kind) {
        case AST_EXPR_INTEGER:
            printf("Integer(%d)", expr->as.integer_value);
            ast_print_span(&expr->span);
            putchar('\n');
            break;

        case AST_EXPR_IDENTIFIER:
            printf("Identifier(%s)", expr->as.identifier);
            ast_print_span(&expr->span);
            putchar('\n');
            break;

        case AST_EXPR_GROUP:
            printf("Group");
            ast_print_span(&expr->span);
            putchar('\n');
            ast_indent(depth + 1);
            puts("Expression:");
            dump_ast_expr(expr->as.group.expression, depth + 2);
            break;

        case AST_EXPR_UNARY:
            printf("Unary(operator=%s)",
                   token_type_name(expr->as.unary.operator));
            ast_print_span(&expr->span);
            putchar('\n');
            ast_indent(depth + 1);
            puts("Operand:");
            dump_ast_expr(expr->as.unary.operand, depth + 2);
            break;

        case AST_EXPR_BINARY:
            printf("Binary(operator=%s)",
                   token_type_name(expr->as.binary.operator));
            ast_print_span(&expr->span);
            putchar('\n');
            ast_indent(depth + 1);
            puts("Left:");
            dump_ast_expr(expr->as.binary.left, depth + 2);
            ast_indent(depth + 1);
            puts("Right:");
            dump_ast_expr(expr->as.binary.right, depth + 2);
            break;

        case AST_EXPR_ASSIGNMENT:
            printf("Assignment");
            ast_print_span(&expr->span);
            putchar('\n');
            ast_indent(depth + 1);
            puts("Target:");
            dump_ast_expr(expr->as.assignment.target, depth + 2);
            ast_indent(depth + 1);
            puts("Value:");
            dump_ast_expr(expr->as.assignment.value, depth + 2);
            break;

        case AST_EXPR_CALL:
            printf("Call(callee=%s, arguments=%zu)",
                   expr->as.call.callee,
                   expr->as.call.argument_count);
            ast_print_span(&expr->span);
            putchar('\n');

            for (size_t i = 0; i < expr->as.call.argument_count; i++) {
                ast_indent(depth + 1);
                printf("Argument %zu:\n", i + 1);
                dump_ast_expr(expr->as.call.arguments[i], depth + 2);
            }
            break;
    }
}

static void dump_ast_block(const AstBlock *block, int depth) {
    ast_indent(depth);

    if (block == NULL) {
        puts("<null block>");
        return;
    }

    printf("Block(items=%zu)", block->item_count);
    ast_print_span(&block->span);
    putchar('\n');

    for (size_t i = 0; i < block->item_count; i++) {
        const AstBlockItem *item = &block->items[i];

        ast_indent(depth + 1);

        if (item->kind == AST_BLOCK_ITEM_DECL) {
            const AstVarDecl *decl = item->as.declaration;

            if (decl == NULL) {
                puts("Declaration(<null>)");
                continue;
            }

            printf("VariableDeclaration(type=%s, name=%s)",
                   ast_type_name(decl->type),
                   decl->name);
            ast_print_span(&decl->span);
            putchar('\n');

            if (decl->initializer != NULL) {
                ast_indent(depth + 2);
                puts("Initializer:");
                dump_ast_expr(decl->initializer, depth + 3);
            }
        } else {
            puts("Statement:");
            dump_ast_stmt(item->as.statement, depth + 2);
        }
    }
}

static void dump_ast_stmt(const AstStmt *stmt, int depth) {
    if (stmt == NULL) {
        ast_indent(depth);
        puts("<null statement>");
        return;
    }

    if (stmt->kind == AST_STMT_BLOCK) {
        dump_ast_block(stmt->as.block, depth);
        return;
    }

    ast_indent(depth);

    switch (stmt->kind) {
        case AST_STMT_EMPTY:
            printf("EmptyStatement");
            ast_print_span(&stmt->span);
            putchar('\n');
            break;

        case AST_STMT_EXPR:
            printf("ExpressionStatement");
            ast_print_span(&stmt->span);
            putchar('\n');
            dump_ast_expr(stmt->as.expression, depth + 1);
            break;

        case AST_STMT_BLOCK:
            dump_ast_block(stmt->as.block, depth);
            break;

        case AST_STMT_IF:
            printf("IfStatement");
            ast_print_span(&stmt->span);
            putchar('\n');

            ast_indent(depth + 1);
            puts("Condition:");
            dump_ast_expr(stmt->as.if_stmt.condition, depth + 2);

            ast_indent(depth + 1);
            puts("Then:");
            dump_ast_stmt(stmt->as.if_stmt.then_branch, depth + 2);

            if (stmt->as.if_stmt.else_branch != NULL) {
                ast_indent(depth + 1);
                puts("Else:");
                dump_ast_stmt(stmt->as.if_stmt.else_branch, depth + 2);
            }
            break;

        case AST_STMT_WHILE:
            printf("WhileStatement");
            ast_print_span(&stmt->span);
            putchar('\n');

            ast_indent(depth + 1);
            puts("Condition:");
            dump_ast_expr(stmt->as.while_stmt.condition, depth + 2);

            ast_indent(depth + 1);
            puts("Body:");
            dump_ast_stmt(stmt->as.while_stmt.body, depth + 2);
            break;

        case AST_STMT_FOR:
            printf("ForStatement");
            ast_print_span(&stmt->span);
            putchar('\n');

            ast_indent(depth + 1);
            puts("Initializer:");

            if (stmt->as.for_stmt.initializer.kind == AST_FOR_INIT_EMPTY) {
                ast_indent(depth + 2);
                puts("<empty>");
            } else if (stmt->as.for_stmt.initializer.kind == AST_FOR_INIT_EXPR) {
                dump_ast_expr(
                    stmt->as.for_stmt.initializer.as.expression,
                    depth + 2
                );
            } else {
                const AstVarDecl *decl =
                    stmt->as.for_stmt.initializer.as.declaration;

                ast_indent(depth + 2);
                if (decl == NULL) {
                    puts("<null declaration>");
                } else {
                    printf("VariableDeclaration(type=%s, name=%s)",
                           ast_type_name(decl->type), decl->name);
                    ast_print_span(&decl->span);
                    putchar('\n');

                    if (decl->initializer != NULL) {
                        ast_indent(depth + 3);
                        puts("Initializer:");
                        dump_ast_expr(decl->initializer, depth + 4);
                    }
                }
            }

            ast_indent(depth + 1);
            puts("Condition:");
            if (stmt->as.for_stmt.condition != NULL) {
                dump_ast_expr(stmt->as.for_stmt.condition, depth + 2);
            } else {
                ast_indent(depth + 2);
                puts("<omitted>");
            }

            ast_indent(depth + 1);
            puts("Update:");
            if (stmt->as.for_stmt.update != NULL) {
                dump_ast_expr(stmt->as.for_stmt.update, depth + 2);
            } else {
                ast_indent(depth + 2);
                puts("<omitted>");
            }

            ast_indent(depth + 1);
            puts("Body:");
            dump_ast_stmt(stmt->as.for_stmt.body, depth + 2);
            break;

        case AST_STMT_BREAK:
            printf("BreakStatement");
            ast_print_span(&stmt->span);
            putchar('\n');
            break;

        case AST_STMT_CONTINUE:
            printf("ContinueStatement");
            ast_print_span(&stmt->span);
            putchar('\n');
            break;

        case AST_STMT_RETURN:
            printf("ReturnStatement");
            ast_print_span(&stmt->span);
            putchar('\n');

            if (stmt->as.return_stmt.expression != NULL) {
                ast_indent(depth + 1);
                puts("Value:");
                dump_ast_expr(stmt->as.return_stmt.expression, depth + 2);
            }
            break;
    }
}

static void dump_ast(const AstProgram *program) {
    puts("[AST]");
    printf("Program(functions=%zu)\n", program->function_count);

    for (size_t i = 0; i < program->function_count; i++) {
        const AstFunction *function = program->functions[i];

        if (function == NULL) {
            puts("  <null function>");
            continue;
        }

        ast_indent(1);
        printf("Function(name=%s, return=%s, kind=%s)",
               function->name,
               ast_type_name(function->return_type),
               function->is_definition ? "definition" : "prototype");
        ast_print_span(&function->span);
        putchar('\n');

        for (size_t j = 0; j < function->parameter_count; j++) {
            const AstParameter *parameter = &function->parameters[j];

            ast_indent(2);
            printf("Parameter(type=int, name=%s)",
                   parameter->name != NULL ? parameter->name : "<unnamed>");
            ast_print_span(&parameter->span);
            putchar('\n');
        }

        if (function->is_definition) {
            ast_indent(2);
            puts("Body:");
            dump_ast_block(function->body, 3);
        }
    }
}

static void dump_operand(const IrOperand *operand) {
    if (operand->kind == IR_OPERAND_CONSTANT) {
        printf("%d", operand->as.constant);
    } else if (operand->kind == IR_OPERAND_TEMP) {
        printf("t%u", operand->as.temp);
    } else {
        printf("-");
    }
}

static void dump_ir(const IrProgram *program) {
    puts("[STUDENT IR]");

    for (size_t f = 0; f < program->function_count; f++) {
        const IrFunction *function = &program->functions[f];

        printf("\nfunction %s -> %s\n",
               function->name,
               ir_type_name(function->return_type));

        for (size_t v = 0; v < function->variable_count; v++) {
            const IrVariable *variable = &function->variables[v];

            printf("  variable v%u %s (%s)\n",
                   variable->id,
                   variable->name,
                   ir_variable_kind_name(variable->kind));
        }

        for (size_t i = 0; i < function->instruction_count; i++) {
            const IrInstruction *instruction = &function->instructions[i];

            printf("  ");

            if (instruction->result != IR_NO_TEMP) {
                printf("t%u = ", instruction->result);
            }

            printf("%s", ir_instruction_kind_name(instruction->kind));

            switch (instruction->kind) {
                case IR_INST_CONST:
                    printf(" ");
                    dump_operand(&instruction->left);
                    break;

                case IR_INST_LOAD:
                    printf(" v%u", instruction->variable);
                    break;

                case IR_INST_STORE:
                    printf(" v%u, ", instruction->variable);
                    dump_operand(&instruction->left);
                    break;

                case IR_INST_UNARY:
                    printf(" %s ",
                           ir_unary_operator_name(instruction->unary_operator));
                    dump_operand(&instruction->left);
                    break;

                case IR_INST_BINARY:
                    printf(" %s ",
                           ir_binary_operator_name(instruction->binary_operator));
                    dump_operand(&instruction->left);
                    printf(", ");
                    dump_operand(&instruction->right);
                    break;

                case IR_INST_BOOL_NORMALIZE:
                    printf(" ");
                    dump_operand(&instruction->left);
                    break;

                case IR_INST_CALL:
                    printf(" %s(", instruction->callee);
                    for (size_t a = 0; a < instruction->argument_count; a++) {
                        if (a != 0) printf(", ");
                        dump_operand(&instruction->arguments[a]);
                    }
                    printf(")");
                    break;

                case IR_INST_LABEL:
                    printf(" L%u", instruction->label);
                    break;

                case IR_INST_JUMP:
                    printf(" L%u", instruction->label);
                    break;

                case IR_INST_BRANCH:
                    printf(" ");
                    dump_operand(&instruction->left);
                    printf(" ? L%u : L%u",
                           instruction->true_label,
                           instruction->false_label);
                    break;

                case IR_INST_RETURN:
                    if (instruction->left.kind != IR_OPERAND_NONE) {
                        printf(" ");
                        dump_operand(&instruction->left);
                    }
                    break;
            }

            putchar('\n');
        }
    }
}

static bool run_llc(const char *llvm_path, const char *assembly_path) {
    char *const arguments[] = {
        "llc",
        "-O0",
        "-mtriple=x86_64-pc-linux-gnu",
        "-filetype=asm",
        (char *)llvm_path,
        "-o",
        (char *)assembly_path,
        NULL
    };
    int status = 0;
    pid_t child = fork();

    if (child == 0) {
        execvp("llc", arguments);
        fprintf(stderr, "cannot execute llc: %s\n", strerror(errno));
        _exit(127);
    }

    if (child > 0) {
        while (waitpid(child, &status, 0) < 0) {
            if (errno != EINTR) {
                child = -1;
                break;
            }
        }
    }

    if (child > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return true;
    }

    fprintf(stderr, "error[BACKEND_ERROR]: llc failed; command:");

    for (size_t i = 0; arguments[i] != NULL; i++) {
        fprintf(stderr, " %s", arguments[i]);
    }

    if (child <= 0) {
        fprintf(stderr, "; could not start the process\n");
    } else if (WIFEXITED(status)) {
        fprintf(stderr, "; exit status %d\n", WEXITSTATUS(status));
    } else {
        fprintf(stderr, "; terminated by signal %d\n", WTERMSIG(status));
    }

    return false;
}

static bool emit_llvm_file(const IrProgram *ir, const char *path) {
    FILE *output = fopen(path, "w");

    if (output == NULL) {
        fprintf(stderr, "error[IO_ERROR]: cannot create '%s': %s\n",
                path, strerror(errno));
        return false;
    }

    bool success = backend_emit_llvm(ir, output);

    if (fclose(output) != 0) {
        success = false;
    }

    if (!success) {
        fprintf(stderr, "error[IO_ERROR]: cannot write LLVM IR to '%s'\n",
                path);
    }

    return success;
}

/* Create an empty private file next to the destination. */
static char *create_temporary_beside(const char *output_path) {
    size_t size = strlen(output_path) + 16;
    char *name = malloc(size);

    if (name == NULL) {
        fprintf(stderr, "error[IO_ERROR]: out of memory\n");
        return NULL;
    }

    snprintf(name, size, "%s.tmp.XXXXXX", output_path);

    int fd = mkstemp(name);

    if (fd < 0) {
        fprintf(stderr,
                "error[IO_ERROR]: cannot create a temporary file for "
                "'%s': %s\n", output_path, strerror(errno));
        free(name);
        return NULL;
    }

    close(fd);
    return name;
}

/* Atomically move a finished temporary file over the destination. */
static bool publish_output(const char *temporary, const char *output_path) {
    mode_t mask = umask(0);

    umask(mask);

    /* mkstemp creates 0600; give the result normal file permissions. */
    if (chmod(temporary, 0666 & ~mask) != 0 ||
        rename(temporary, output_path) != 0) {
        fprintf(stderr, "error[IO_ERROR]: cannot replace '%s': %s\n",
                output_path, strerror(errno));
        return false;
    }

    return true;
}

static bool write_llvm_output(const IrProgram *ir, const char *output_path) {
    char *temporary = create_temporary_beside(output_path);

    if (temporary == NULL) {
        return false;
    }

    bool success = emit_llvm_file(ir, temporary) &&
                   publish_output(temporary, output_path);

    if (!success) {
        unlink(temporary);
    }

    free(temporary);
    return success;
}

static bool compile_assembly(const IrProgram *ir, const char *output_path) {
    char llvm_template[] = "/tmp/cminorcc-llvm-XXXXXX";
    int llvm_fd = mkstemp(llvm_template);

    if (llvm_fd < 0) {
        fprintf(stderr,
                "error[IO_ERROR]: cannot create temporary LLVM file: %s\n",
                strerror(errno));
        return false;
    }

    close(llvm_fd);

    char *temporary = create_temporary_beside(output_path);

    if (temporary == NULL) {
        unlink(llvm_template);
        return false;
    }

    bool success = emit_llvm_file(ir, llvm_template) &&
                   run_llc(llvm_template, temporary) &&
                   publish_output(temporary, output_path);

    unlink(llvm_template);

    if (!success) {
        unlink(temporary);
    }

    free(temporary);
    return success;
}

/* An explicit -o must not destroy the source or replace a special file. */
static int check_destination(const char *input_path, const char *output_path) {
    struct stat input;
    struct stat output;

    if (stat(output_path, &output) != 0) {
        return 0;
    }

    if (stat(input_path, &input) == 0 &&
        input.st_dev == output.st_dev && input.st_ino == output.st_ino) {
        fprintf(stderr, "error[COMMAND_ERROR]: output '%s' would overwrite "
                        "the input file\n", output_path);
        return 2;
    }

    if (!S_ISREG(output.st_mode)) {
        fprintf(stderr, "error[IO_ERROR]: output '%s' is not a regular "
                        "file\n", output_path);
        return 1;
    }

    return 0;
}

int main(int argc, char **argv) {
    Mode mode = MODE_COMPILE;
    const char *input_path = NULL;
    const char *output_path = NULL;
    bool mode_selected = false;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "--help") == 0) {
            print_help(argv[0]);
            return 0;
        }

        if (strcmp(arg, "--version") == 0) {
            puts("C Minor Compiler 1.0.0");
            return 0;
        }

        if (strcmp(arg, "--capabilities") == 0) {
            print_capabilities();
            return 0;
        }

        if (strcmp(arg, "--check") == 0 ||
            strcmp(arg, "--dump-tokens") == 0 ||
            strcmp(arg, "--dump-ast") == 0 ||
            strcmp(arg, "--dump-symbols") == 0 ||
            strcmp(arg, "--dump-ir") == 0 ||
            strcmp(arg, "--emit-backend-ir") == 0) {

            if (mode_selected) {
                fprintf(stderr, "error[COMMAND_ERROR]: compiler modes are mutually exclusive\n");
                return 2;
            }

            mode_selected = true;

            if (strcmp(arg, "--check") == 0) {
                mode = MODE_CHECK;
            } else if (strcmp(arg, "--dump-tokens") == 0) {
                mode = MODE_TOKENS;
            } else if (strcmp(arg, "--dump-ast") == 0) {
                mode = MODE_AST;
            } else if (strcmp(arg, "--dump-symbols") == 0) {
                mode = MODE_SYMBOLS;
            } else if (strcmp(arg, "--dump-ir") == 0) {
                mode = MODE_IR;
            } else {
                mode = MODE_BACKEND_IR;
            }
        } else if (strcmp(arg, "--backend=llvm") == 0) {
        } else if (strncmp(arg, "--backend=", 10) == 0) {
            fprintf(stderr, "error[COMMAND_ERROR]: unsupported backend '%s'\n", arg + 10);
            return 2;
        } else if (strcmp(arg, "-o") == 0) {
            if (++i >= argc || argv[i][0] == '\0') {
                fprintf(stderr, "error[COMMAND_ERROR]: -o requires an output filename\n");
                return 2;
            }
            output_path = argv[i];
        } else if (arg[0] == '-') {
            fprintf(stderr, "error[COMMAND_ERROR]: unknown option '%s'\n", arg);
            return 2;
        } else if (input_path == NULL) {
            input_path = arg;
        } else {
            fprintf(stderr, "error[COMMAND_ERROR]: multiple input files are not supported\n");
            return 2;
        }
    }

    if (input_path == NULL) {
        fprintf(stderr, "error[COMMAND_ERROR]: no input file specified\n");
        return 2;
    }

    const char *base_name = strrchr(input_path, '/');
    base_name = base_name != NULL ? base_name + 1 : input_path;
    const char *extension = strrchr(base_name, '.');

    if (extension == NULL ||
        (strcmp(extension, ".cm") != 0 && strcmp(extension, ".c") != 0)) {
        fprintf(stderr, "error[COMMAND_ERROR]: input file must have a .cm or .c extension\n");
        return 2;
    }

    if (mode != MODE_COMPILE && mode != MODE_BACKEND_IR &&
        output_path != NULL) {
        fprintf(stderr, "error[COMMAND_ERROR]: -o is only supported with compilation modes\n");
        return 2;
    }

    if (output_path != NULL &&
        !(mode == MODE_BACKEND_IR && strcmp(output_path, "-") == 0)) {
        int status = check_destination(input_path, output_path);

        if (status != 0) {
            return status;
        }
    }

    char *source = read_source(input_path);
    if (source == NULL) {
        return 1;
    }

    Lexer lexer;
    TokenList tokens = {0};
    Parser parser;
    AstProgram ast = {0};
    SemanticResult semantic;
    IrProgram ir;

    lexer_init(&lexer, source, input_path);
    semantic_result_init(&semantic);
    ir_program_init(&ir);

    bool parser_initialized = false;
    bool success = lexer_scan_tokens(&lexer, &tokens);

    if (!success) {
        fprintf(stderr, "%s\n",
                lexer.error_message != NULL
                    ? lexer.error_message : "error[INTERNAL_ERROR]: lexical analysis failed");
    }

    if (success && mode == MODE_TOKENS) {
        dump_tokens(&tokens);
        goto cleanup;
    }

    if (success) {
        parser_init(&parser, &tokens, input_path);
        parser_initialized = true;
        success = parser_parse(&parser, &ast);

        if (!success) {
            fprintf(stderr, "%s\n",
                    parser.error_message != NULL
                        ? parser.error_message : "error[INTERNAL_ERROR]: syntax analysis failed");
        }
    }

    if (success && mode == MODE_AST) {
        dump_ast(&ast);
        goto cleanup;
    }

    if (success) {
        success = semantic_analyze(&ast, &semantic);

        if (!success) {
            print_semantic_diagnostics(&semantic, input_path);
        }
    }

    if (success && mode == MODE_SYMBOLS) {
        success = semantic_dump_symbols(stdout, &ast, &semantic);
        goto cleanup;
    }

    if (success && mode == MODE_CHECK) {
        goto cleanup;
    }

    if (success) {
        success = ir_lower_program(&ast, &semantic, &ir);

        if (!success) {
            fprintf(stderr, "error[INTERNAL_ERROR]: IR lowering failed\n");
        }
    }

    if (success && mode == MODE_IR) {
        dump_ir(&ir);
        goto cleanup;
    }

    if (success && mode == MODE_BACKEND_IR) {
        if (output_path == NULL || strcmp(output_path, "-") == 0) {
            success = backend_emit_llvm(&ir, stdout);
        } else {
            success = write_llvm_output(&ir, output_path);
        }
        goto cleanup;
    }

    if (success && mode == MODE_COMPILE) {
        char *default_output = NULL;

        if (output_path == NULL) {
            size_t length = strlen(input_path);
            default_output = malloc(length + 3);

            if (default_output == NULL) {
                success = false;
            } else {
                strcpy(default_output, input_path);
                char *dot = strrchr(default_output, '.');
                if (dot != NULL) {
                    *dot = '\0';
                }
                strcat(default_output, ".s");
                output_path = default_output;
            }
        }

        if (success) {
            success = compile_assembly(&ir, output_path);
        }

        free(default_output);
    }

cleanup:
    ir_program_free(&ir);
    semantic_result_free(&semantic);
    ast_program_free(&ast);
    if (parser_initialized) {
        parser_free(&parser);
    }
    token_list_free(&tokens);
    lexer_free(&lexer);
    free(source);

    if (fflush(stdout) != 0 || ferror(stdout)) {
        fprintf(stderr,
                "error[IO_ERROR]: cannot write to standard output\n");
        success = false;
    }

    return success ? 0 : 1;
}
