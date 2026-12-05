CC ?= gcc

CFLAGS = -std=c11 -Wall -Wextra -Werror -pedantic -O2
CPPFLAGS = \
	-Isrc/lexer \
	-Isrc/parser \
	-Isrc/semantic \
	-Isrc/ir \
	-Isrc/backend

SOURCES = \
	src/main/main.c \
	src/lexer/token.c \
	src/lexer/lexer.c \
	src/parser/ast.c \
	src/parser/parser.c \
	src/semantic/semantic.c \
	src/semantic/semantic_dump.c \
	src/ir/ir.c \
	src/backend/backend.c

OBJECTS = $(SOURCES:.c=.o)

.PHONY: all clean test evidence

all: cminorcc

cminorcc: $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@

# Rebuild objects when any header changes.
$(OBJECTS): $(wildcard src/*/*.h)

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

test: all
	@for test in $$(find tests -name run_tests.sh -type f | sort); do \
		echo "===== $$test ====="; \
		bash "$$test" || exit 1; \
	done

evidence: all
	bash tools/make_evidence.sh

clean:
	rm -f $(OBJECTS) cminorcc
