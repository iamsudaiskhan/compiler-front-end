/* Splits a program into tokens with a hand-built DFA (no Flex). Reads a file or standard input.
 *
 * Prints one token per line: its name, then its text. Errors go to standard error with a line number.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { START, WORD, NUMBER, POINT, DECIMAL, EQUALS, LESS, GREATER, BANG, AMP, PIPE, SLASH, COMMENT, STATES };
#define STOP 0 /* no move from this state: the token ends before this character */

static unsigned char next[STATES][256];

/* The token to report when the DFA stops in each state. NULL means the text so far is not a token. */
static const char *accepts[STATES] = {
    [WORD] = "ID",       [NUMBER] = "NUMBER", [DECIMAL] = "NUMBER", [EQUALS] = "=",
    [LESS] = "<",        [GREATER] = ">",     [SLASH] = "/",        [COMMENT] = "COMMENT",
};
static const char *keywords[] = {"if", "while", "break", "print"};

static void build_table(void) {
    for (int c = 0; c < 128; c++) {
        int letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        int digit = c >= '0' && c <= '9';
        if (letter) next[START][c] = WORD;
        if (letter || digit) next[WORD][c] = WORD;
        if (digit) {
            next[START][c] = next[NUMBER][c] = NUMBER;
            next[POINT][c] = next[DECIMAL][c] = DECIMAL;
        }
    }
    next[NUMBER]['.'] = POINT;
    next[START]['='] = EQUALS;
    next[START]['<'] = LESS;
    next[START]['>'] = GREATER;
    next[START]['!'] = BANG;
    next[START]['&'] = AMP;
    next[START]['|'] = PIPE;
    next[START]['/'] = SLASH;
    next[SLASH]['/'] = COMMENT;
    for (int c = 0; c < 256; c++)
        if (c != '\n') next[COMMENT][c] = COMMENT;
}

/* Tokens that need no table: one character, or two that must stand together. Returns their length. */
static size_t fixed_token(const char *text, size_t left) {
    static const char *pairs[] = {"==", "<=", ">=", "!=", "&&", "||"};
    for (size_t i = 0; left >= 2 && i < sizeof pairs / sizeof *pairs; i++)
        if (memcmp(text, pairs[i], 2) == 0) return 2;
    return *text && strchr("+-*(){}", *text) ? 1 : 0;
}

static char *read_all(FILE *file, size_t *size) {
    size_t room = 4096;
    char *text = malloc(room);
    *size = 0;
    while (text) {
        *size += fread(text + *size, 1, room - *size, file);
        if (*size < room) return text;
        char *bigger = realloc(text, room *= 2);
        if (!bigger) free(text);
        text = bigger;
    }
    return NULL;
}

int main(int argc, char **argv) {
    FILE *file = argc > 1 ? fopen(argv[1], "rb") : stdin;
    if (!file) return perror(argv[1]), 2;
    size_t size, at = 0;
    char *text = read_all(file, &size);
    if (file != stdin) fclose(file);
    if (!text) return fputs("out of memory\n", stderr), 2;

    build_table();
    int line = 1, errors = 0;
    while (at < size) {
        char c = text[at];
        if (c == '\n') line++;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ';') {
            at++;
            continue;
        }
        size_t length = fixed_token(text + at, size - at);
        if (length) {
            printf("%.*s %.*s\n", (int)length, text + at, (int)length, text + at);
            at += length;
            continue;
        }
        int state = START, move;
        while (at + length < size && (move = next[state][(unsigned char)text[at + length]]) != STOP) {
            state = move;
            length++;
        }
        const char *name = accepts[state];
        if (!name) {
            if (!length) length = 1;
            fprintf(stderr, "line %d: ", line);
            for (size_t i = at; i < at + length; i++)
                fprintf(stderr, text[i] >= ' ' && text[i] < 127 ? "%c" : "\\x%02x", (unsigned char)text[i]);
            fputs(" is not a token\n", stderr);
            errors++;
        } else if (strcmp(name, "COMMENT") != 0) {
            if (state == WORD)
                for (size_t i = 0; i < sizeof keywords / sizeof *keywords; i++)
                    if (strlen(keywords[i]) == length && memcmp(keywords[i], text + at, length) == 0) name = keywords[i];
            printf("%s ", name);
            fwrite(text + at, 1, length, stdout);
            putchar('\n');
        }
        at += length;
    }
    free(text);
    return errors ? 1 : 0;
}
