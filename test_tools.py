import itertools
import random
import subprocess

import pytest


def run(*command, text=""):
    result = subprocess.run(command, input=text.encode("utf-8", "surrogateescape"), capture_output=True, timeout=30)
    assert result.returncode in (0, 1, 2), result.stderr.decode()
    return result.returncode, result.stdout.decode("utf-8", "surrogateescape"), result.stderr.decode()


def tokens(text):
    code, out, errors = run("./lexer", text=text)
    assert (code, errors) == (0, "")
    return [tuple(line.split(" ", 1)) for line in out.splitlines()]


def sets(path):
    """Return {("FIRST", "E"): {"(", "id"}, ...} from what ll1 prints."""
    found = {}
    for line in run("./ll1", str(path))[1].splitlines():
        if line.startswith("F") and " = {" in line:
            name, members = line.split(" = { ")
            kind, symbol = name[:-1].split("(", 1)
            found[kind, symbol] = set(members[:-2].split(", "))
    return found


def test_words_numbers_and_keywords():
    assert tokens("while whiles _x1 if3 3 3.25 7up") == [
        ("while", "while"), ("ID", "whiles"), ("ID", "_x1"), ("ID", "if3"), ("NUMBER", "3"), ("NUMBER", "3.25"),
        ("NUMBER", "7"), ("ID", "up")]


def test_longest_operator_wins():
    text = "a<=b<c==d=e!=f&&g||h>=i>j/k"
    assert [name for name, _ in tokens(text) if name != "ID"] == ["<=", "<", "==", "=", "!=", "&&", "||", ">=", ">", "/"]


def test_comments_and_spaces_are_skipped():
    assert tokens("a // b = 1\n\t; c//") == [("ID", "a"), ("ID", "c")]
    assert tokens("") == tokens(" \n// caf\u00e9") == []


@pytest.mark.parametrize("text, message, rest", [
    ("a\n@ b", "line 2: @ is not a token", ["a", "b"]), ("3. x", "line 1: 3. is not a token", ["x"]),
    ("a & b", "line 1: & is not a token", ["a", "b"]), ("a !b", "line 1: ! is not a token", ["a", "b"]),
    ("\0a", "line 1: \\x00 is not a token", ["a"]), ("3.", "line 1: 3. is not a token", [])])
def test_mistakes_are_reported_and_skipped(text, message, rest):
    code, out, errors = run("./lexer", text=text)
    assert code == 1 and errors.strip() == message
    assert [line.split()[1] for line in out.splitlines()] == rest


def test_long_input_and_long_words():
    assert len(tokens("abc " * 20000)) == 20000
    assert tokens("x" * 5000) == [("ID", "x" * 5000)]


def test_textbook_sets():
    assert sets("examples/expression.txt") == {
        ("FIRST", "E"): {"(", "id"}, ("FIRST", "E'"): {"+", "ε"}, ("FIRST", "T"): {"(", "id"},
        ("FIRST", "T'"): {"*", "ε"}, ("FIRST", "F"): {"(", "id"},
        ("FOLLOW", "E"): {"$", ")"}, ("FOLLOW", "E'"): {"$", ")"}, ("FOLLOW", "T"): {"$", ")", "+"},
        ("FOLLOW", "T'"): {"$", ")", "+"}, ("FOLLOW", "F"): {"$", ")", "+", "*"}}


def test_left_recursion_ends_and_is_reported():
    code, _, errors = run("./ll1", "examples/left_recursive.txt")
    assert code == 1 and errors.strip() == "conflict on id: E -> E + T  or  E -> T"
    assert sets("examples/left_recursive.txt")["FOLLOW", "E"] == {"$", "+"}


@pytest.mark.parametrize("program, answer", [
    (open("examples/fibonacci.txt").read(), "accepted"), ("", "accepted"), ("a b = 1", "accepted"),
    ("if (a < 1 && b) { while (1) { break } }", "accepted"), ("x = (1 + 2) * 3 / y - 4", "accepted"),
    ("x = = 1", "rejected at token 3: ="), ("while (1) { x = 1", "rejected at token 9: end of input"),
    ("a < b", "rejected at token 2: <"), ("x = a < b < c", "rejected at token 6: <"), ("}", "rejected at token 1: }")])
def test_lexer_and_parser_together(program, answer):
    _, stream, _ = run("./lexer", text=program)
    assert run("./ll1", "examples/language.txt", "-", text=stream)[1].strip() == answer


@pytest.mark.parametrize("grammar", ["", "A = b", "A ->" + " b" * 17, "A -> $", "$ -> a", "A -> " + "x" * 40,
                                     "\n".join(f"A{i} -> b{i}" for i in range(100))])
def test_bad_grammars_stop_with_a_message(tmp_path, grammar):
    (tmp_path / "g").write_text(grammar)
    code, _, errors = run("./ll1", str(tmp_path / "g"))
    assert code == 2 and errors


def sentences(grammar, longest):
    """Every string of up to `longest` tokens that the grammar makes, worked out without FIRST or FOLLOW."""
    made = {name: set() for name in grammar}
    while True:
        new = {name: set(strings) for name, strings in made.items()}
        for name, sides in grammar.items():
            for side in sides:
                parts = [made[s] if s in grammar else {(s,)} for s in side]
                new[name] |= {s for p in itertools.product(*parts) if len(s := sum(p, ())) <= longest}
        if new == made:
            return made["S"]
        made = new


def test_parser_agrees_with_listing_every_sentence(tmp_path):
    random.seed(1)
    checked = 0
    while checked < 20:
        grammar = {name: [[random.choice("SABabc") for _ in range(random.randint(0, 3))]
                          for _ in range(random.randint(1, 3))] for name in "SAB"}
        path = tmp_path / "g"
        path.write_text("\n".join(f"{n} -> " + " | ".join(" ".join(s) or "ε" for s in sides)
                                  for n, sides in grammar.items()))
        if run("./ll1", str(path))[0]:
            continue  # not LL(1)
        right = sentences(grammar, 4)
        if len(right) < 3:
            continue
        checked += 1
        for length in range(5):
            for string in itertools.product("abc", repeat=length):
                code, _, _ = run("./ll1", str(path), "-", text="\n".join(string))
                assert (code == 0) == (string in right), (grammar, string)
