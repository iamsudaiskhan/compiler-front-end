# Compiler front end

[![tests](https://github.com/iamsudaiskhan/compiler-front-end/actions/workflows/tests.yml/badge.svg)](https://github.com/iamsudaiskhan/compiler-front-end/actions/workflows/tests.yml)

The first two stages of a compiler, written in C without Flex, Bison or any other library.

- `lexer` splits a program into tokens with a hand-built state machine.
- `ll1` takes **any** grammar, works out its FIRST and FOLLOW sets and its LL(1) table, and checks tokens against it.

Joined together, they check the syntax of a small language with variables, sums, `if`, `while` and `print`.

## Try it

You need a C compiler and `make`.

```bash
make
./lexer examples/fibonacci.txt | ./ll1 examples/language.txt -
```

This prints `accepted`. A mistake is reported with its position:

```console
$ echo "x = = 1" | ./lexer | ./ll1 examples/language.txt -
rejected at token 3: =
```

To see the sets and the table of a grammar:

```console
$ ./ll1 examples/expression.txt
FIRST(E) = { (, id }
FIRST(T) = { (, id }
FIRST(E') = { +, ε }
...
[E, (] E -> T E'
```

A grammar is a text file with one rule per line:

```
E -> T E'
E' -> + T E' | ε
```

## How it works

```mermaid
flowchart LR
    P[Program] --> L[lexer] -- tokens --> R[ll1 parser] --> A[accepted or rejected]
    G[Grammar] --> F[FIRST and FOLLOW] --> T[LL1 table] --> R
```

- **Lexer.** A table says which state each character leads to. The lexer moves until there is no next state, so `whiles` is a name and not the keyword `while`. Operators such as `<=` are matched first.
- **FIRST and FOLLOW.** Sets grow until a full pass changes nothing. Plain recursion never ends on a rule like `E -> E + T`; this does.
- **Table.** If two rules want the same cell, the grammar is not LL(1), and both rules are printed.
- **Parser.** It uses the table and a stack, not recursion.

## Tests

```bash
pip install pytest
make test
```

One test makes 20 random grammars, lists every short sentence each one allows without using FIRST or FOLLOW, and checks that the parser agrees on every possible string of up to 4 tokens. On GitHub, the tests also run with memory and undefined-behaviour checks on.

## Limits

- It checks syntax only. It does not build a tree or run the program.
- A grammar can have up to 128 symbols and 256 rules.

## Background

It grew out of my Compiler Construction coursework at Forman Christian College: a lexer for this small language, and a program that found FIRST and FOLLOW for five fixed grammars. Reading any grammar, the LL(1) table and the parser came later.
