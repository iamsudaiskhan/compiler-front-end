/* Works out FIRST and FOLLOW sets and the LL(1) table for any grammar, then parses tokens with it.
 *
 *     ./ll1 grammar.txt             print the sets, the table and any conflicts
 *     ./ll1 grammar.txt tokens.txt  check tokens, one per line (- reads standard input)
 *
 * A grammar has one rule per line, such as "Expr -> Term More | ( Expr )". A symbol with a rule of its
 * own is a nonterminal, and every other symbol is a token. "ε" means nothing.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_SYMBOLS = 128, MAX_RULES = 256, MAX_SIDE = 16, MAX_NAME = 32, MAX_STACK = 65536 };

typedef struct { int left, length, right[MAX_SIDE]; } Rule;
typedef unsigned char Set[MAX_SYMBOLS];

static char names[MAX_SYMBOLS][MAX_NAME] = {"$"}; /* symbol 0 is the end of the input */
static int is_nonterminal[MAX_SYMBOLS], symbols = 1, rules;
static Rule rule[MAX_RULES];
static Set first[MAX_SYMBOLS], follow[MAX_SYMBOLS];
static int empty[MAX_SYMBOLS]; /* can this symbol become nothing? */
static int table[MAX_SYMBOLS][MAX_SYMBOLS]; /* rule number + 1, or 0 */

static void fail(const char *message, const char *detail) {
    fprintf(stderr, "%s%s\n", message, detail);
    exit(2);
}

static int find(const char *name) {
    for (int i = 0; i < symbols; i++)
        if (strcmp(names[i], name) == 0) return i;
    return -1;
}

static int symbol(const char *name) {
    int found = find(name);
    if (found >= 0) return found;
    if (symbols == MAX_SYMBOLS) fail("too many symbols", "");
    if (strlen(name) >= MAX_NAME) fail("name too long: ", name);
    strcpy(names[symbols], name);
    return symbols++;
}

static Rule *add_rule(int left) {
    if (rules == MAX_RULES) fail("too many rules", "");
    rule[rules].left = left;
    return &rule[rules++];
}

static void read_grammar(const char *path) {
    FILE *file = fopen(path, "r");
    if (!file) perror(path), exit(2);
    char line[1024];
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') && !feof(file)) fail("line too long in ", path);
        char *word = strtok(line, " \t\r\n");
        if (!word || word[0] == '#') continue;
        int left = symbol(word);
        if (left == 0) fail("$ is kept for the end of the input", "");
        is_nonterminal[left] = 1;
        word = strtok(NULL, " \t\r\n");
        if (!word || strcmp(word, "->") != 0) fail("expected -> after ", names[left]);
        Rule *current = add_rule(left);
        while ((word = strtok(NULL, " \t\r\n"))) {
            if (strcmp(word, "|") == 0) current = add_rule(left);
            else if (strcmp(word, "ε") != 0) {
                if (strcmp(word, "$") == 0) fail("$ is kept for the end of the input", "");
                if (current->length == MAX_SIDE) fail("rule too long for ", names[left]);
                current->right[current->length++] = symbol(word);
            }
        }
    }
    fclose(file);
    if (!rules) fail("no rules in ", path);
}

/* Add every member of one set to another. Returns 1 if that changed it. */
static int merge(Set into, const Set from) {
    int changed = 0;
    for (int i = 0; i < symbols; i++)
        if (from[i] && !into[i]) into[i] = changed = 1;
    return changed;
}

/* Collect what can start right[from..], and return 1 if all of it can become nothing. */
static int first_of(const Rule *r, int from, Set into, int *changed) {
    for (int i = from; i < r->length; i++) {
        *changed |= merge(into, first[r->right[i]]);
        if (!empty[r->right[i]]) return 0;
    }
    return 1;
}

/* Repeat until nothing changes. Unlike plain recursion, this also ends for left-recursive grammars. */
static void compute_sets(void) {
    int changed = 1;
    for (int i = 0; i < symbols; i++)
        if (!is_nonterminal[i]) first[i][i] = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < rules; i++)
            if (first_of(&rule[i], 0, first[rule[i].left], &changed) && !empty[rule[i].left])
                empty[rule[i].left] = changed = 1;
    }
    follow[rule[0].left][0] = changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < rules; i++)
            for (int j = 0; j < rule[i].length; j++)
                if (is_nonterminal[rule[i].right[j]] && first_of(&rule[i], j + 1, follow[rule[i].right[j]], &changed))
                    changed |= merge(follow[rule[i].right[j]], follow[rule[i].left]);
    }
}

static void print_rule(FILE *out, int number) {
    fprintf(out, "%s ->", names[rule[number].left]);
    for (int i = 0; i < rule[number].length; i++) fprintf(out, " %s", names[rule[number].right[i]]);
    fputs(rule[number].length ? "" : " ε", out);
}

/* Fill the table and report every cell that two rules want. Returns the number of conflicts. */
static int build_table(void) {
    int conflicts = 0;
    for (int i = 0; i < rules; i++) {
        Set starts = {0};
        int unused = 0;
        if (first_of(&rule[i], 0, starts, &unused)) merge(starts, follow[rule[i].left]);
        for (int t = 0; t < symbols; t++) {
            if (!starts[t]) continue;
            int *cell = &table[rule[i].left][t];
            if (*cell) {
                conflicts++;
                fprintf(stderr, "conflict on %s: ", names[t]);
                print_rule(stderr, *cell - 1);
                fputs("  or  ", stderr);
                print_rule(stderr, i);
                fputc('\n', stderr);
            } else *cell = i + 1;
        }
    }
    return conflicts;
}

static void print_set(const char *title, int s, const Set set, int with_empty) {
    printf("%s(%s) = {", title, names[s]);
    const char *gap = " ";
    for (int i = 0; i < symbols; i++)
        if (set[i]) printf("%s%s", gap, names[i]), gap = ", ";
    if (with_empty) printf("%sε", gap);
    puts(" }");
}

static void print_all(void) {
    for (int s = 0; s < symbols; s++)
        if (is_nonterminal[s]) print_set("FIRST", s, first[s], empty[s]);
    puts("");
    for (int s = 0; s < symbols; s++)
        if (is_nonterminal[s]) print_set("FOLLOW", s, follow[s], 0);
    puts("");
    for (int s = 0; s < symbols; s++)
        for (int t = 0; t < symbols; t++)
            if (table[s][t]) {
                printf("[%s, %s] ", names[s], names[t]);
                print_rule(stdout, table[s][t] - 1);
                puts("");
            }
}

/* Read the next token. Only the first word of a line counts, so the lexer's output can be used as it is. */
static int next_token(FILE *file, char *text, int size) {
    char line[1024], *word;
    do {
        if (!fgets(line, sizeof line, file)) return strcpy(text, "end of input"), 0;
        for (int c = strchr(line, '\n') ? '\n' : 0; c != '\n' && c != EOF;) c = fgetc(file);
    } while (!(word = strtok(line, " \t\r\n")));
    snprintf(text, size, "%s", word);
    int found = find(word);
    return found > 0 && !is_nonterminal[found] ? found : -1;
}

static int parse(FILE *file) {
    static int stack[MAX_STACK];
    int top = 0, count = 1;
    char text[64];
    stack[top++] = 0;
    stack[top++] = rule[0].left;
    int token = next_token(file, text, sizeof text);
    while (top) {
        int s = stack[--top];
        if (is_nonterminal[s]) {
            int number = token < 0 ? 0 : table[s][token];
            if (!number) break;
            const Rule *r = &rule[number - 1];
            if (top + r->length > MAX_STACK) fail("input nested too deeply", "");
            for (int i = r->length; i--;) stack[top++] = r->right[i];
        } else {
            if (s != token) break;
            if (s == 0) return puts("accepted"), 0;
            token = next_token(file, text, sizeof text);
            count++;
        }
    }
    printf("rejected at token %d: %s\n", count, text);
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) fail("usage: ll1 grammar [tokens]", "");
    read_grammar(argv[1]);
    compute_sets();
    int conflicts = build_table();
    if (argc == 2) {
        print_all();
        return conflicts ? 1 : 0;
    }
    if (conflicts) fail("cannot parse: this grammar is not LL(1)", "");
    FILE *file = strcmp(argv[2], "-") == 0 ? stdin : fopen(argv[2], "r");
    if (!file) return perror(argv[2]), 2;
    return parse(file);
}
