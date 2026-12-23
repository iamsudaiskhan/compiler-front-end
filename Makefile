CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic

all: lexer ll1

test: all
	python3 -m pytest -q

clean:
	rm -f lexer ll1

.PHONY: all test clean
