#!/usr/bin/env python3
"""Write .yarn files to compare.

usage: generate.py corpus OUT
       generate.py mutate OUT COUNT SEED PATH...
       generate.py soup OUT COUNT SEED

corpus  the input of each test in test/corpus, and a copy with CRLF line
        endings in OUT/crlf
mutate  randomly changed copies of the .yarn files in PATH
soup    files whose lines are random sequences of markup-like pieces
"""
import glob
import os
import random
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

TEST = re.compile(r"^={18}\n(.*?)\n={18}\n\n(.*?\n)?\n-{18}\n", re.M | re.S)

SNIPPETS = [
    "", "    ", "\t", "// note", "    // note", "-> Opt", "    -> Opt", "=> Item", "<<if $a>>", "<<endif>>",
    "<<else>>", "<<once>>", "<<endonce>>", "Line", "    Line", "        Line", "<<wait 1>>", "===", "---",
    "    <<set $a = 1>>", "<<jump A>>", "Text {$a} more <<if $b>> #tag", "#tag",
]
CHARS = list("<>{}#\\/-=$\"(),.: \t\n!+*%^&|x1[]") + ["<<", ">>", "//", "->", "=>", "if ", "once", " to ", "\\{"]
PIECES = [
    "[", "]", "/", "=", " ", " ", '"', '"x y"', '"a]b"', '"a[b"', "{$v}", "{1 + 2}", '{"s}"}', "{", "}",
    "a", "b", "wave", "nomarkup", "true", "false", "True", "and", "to", "as", "is", "_x", "x_y", "1", "-1",
    "1.5", "-", ".", ":", ": ", "#", "\\[", "\\]", "\\:", "\\", "<", "<<", "//", "/", "|", "é", "名", "9a",
    "[b]", "[/b]", "[/]", "[a=1]", "[a b=2 /]", "[nomarkup]", "[/nomarkup]", "Name: ", "->", "=>", "\t",
    "$v", ",", "(", ")", "!", "'", "0", "[ a ]", "[ / a ]", "[a = b]", '[a="q" /]', "[a={$v} b=c]",
]


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text)


def corpus(out):
    count = 0
    for path in sorted(glob.glob(os.path.join(REPO, "test", "corpus", "*.txt"))):
        group = os.path.splitext(os.path.basename(path))[0]
        with open(path, encoding="utf-8") as f:
            tests = TEST.findall(f.read())
        for header, text in tests:
            title = header.split("\n")[0]
            name = group + "__" + re.sub(r"\W+", "_", title).strip("_").lower() + ".yarn"
            write(os.path.join(out, name), text)
            write(os.path.join(out, "crlf", name), text.replace("\n", "\r\n"))
            count += 1
    print(count, "tests")


def mutate_chars(rng, text):
    for _ in range(rng.randint(1, 3)):
        if not text:
            break
        i = rng.randrange(len(text))
        kind = rng.randrange(3)
        if kind == 0:
            text = text[:i] + rng.choice(CHARS) + text[i:]
        elif kind == 1:
            text = text[:i] + text[i + 1:]
        else:
            text = text[:i] + rng.choice(CHARS) + text[i + 1:]
    return text


def mutate_lines(rng, text):
    lines = text.split("\n")
    for _ in range(rng.randint(1, 4)):
        if not lines:
            break
        i = rng.randrange(len(lines))
        kind = rng.randrange(8)
        if kind == 0:
            lines[i] = " " * rng.choice([1, 2, 4, 8]) + lines[i]
        elif kind == 1:
            lines[i] = lines[i].lstrip(" \t")
        elif kind == 2:
            lines[i] = "\t" + lines[i]
        elif kind == 3:
            lines.insert(i, rng.choice(SNIPPETS))
        elif kind == 4:
            del lines[i]
        elif kind == 5:
            lines.insert(i, lines[i])
        elif kind == 6:
            j = rng.randrange(len(lines))
            lines[i], lines[j] = lines[j], lines[i]
        else:
            lines[i] = lines[i] + rng.choice(["   ", " // c", " #t", ""])
    return "\n".join(lines)


def mutate(out, count, seed, paths):
    files = []
    for path in paths:
        if os.path.isdir(path):
            files += glob.glob(os.path.join(path, "**", "*.yarn"), recursive=True)
        else:
            files.append(path)
    seeds = []
    for path in sorted(files):
        with open(path, encoding="utf-8-sig", newline="") as f:
            text = f.read()
        if len(text) < 6000:
            seeds.append(text)
    rng = random.Random(seed)
    for n in range(count):
        text = rng.choice(seeds)
        text = mutate_chars(rng, text) if rng.random() < 0.5 else mutate_lines(rng, text)
        write(os.path.join(out, f"m{n:05}.yarn"), text)


def soup(out, count, seed):
    rng = random.Random(seed)
    for n in range(count):
        lines = []
        for _ in range(rng.randint(1, 4)):
            prefix = rng.choice(["", "", "", "-> ", "=> ", "    "])
            lines.append(prefix + "".join(rng.choice(PIECES) for _ in range(rng.randint(1, 9))))
        write(os.path.join(out, f"s{n:05}.yarn"), "title: T\n---\n" + "\n".join(lines) + "\n===\n")


def main():
    args = sys.argv[1:]
    if len(args) == 2 and args[0] == "corpus":
        corpus(args[1])
    elif len(args) > 4 and args[0] == "mutate":
        mutate(args[1], int(args[2]), int(args[3]), args[4:])
    elif len(args) == 4 and args[0] == "soup":
        soup(args[1], int(args[2]), int(args[3]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
