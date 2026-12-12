#!/usr/bin/env python3
"""Check that text this grammar parses as markup is valid for LineParser.cs.

usage: markup_check.py COUNT SEED

Writes COUNT random lines with brackets, parses them here and with the
Yarn Spinner markup parser, and prints the lines that are markup here and
invalid there. Exits with 1 when there is one.
"""
import collections
import os
import random
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
TS = os.path.join(REPO, "node_modules", ".bin", "tree-sitter")
if not os.path.exists(TS):
    TS = "tree-sitter"
MARKUP = os.path.join(HERE, "work", "markup", "Markup")
OUT = os.path.join(HERE, "work", "markup_check.yarn")
ANSI = re.compile(r"\x1b\[[0-9;]*m")
NODE = re.compile(r'^(\d+):\d+ *- \d+:\d+ +(?:[a-z_]+: )?([a-z_]+|ERROR|MISSING)(?: `(.*)`)?$')

PIECES = [
    "[", "[", "]", "]", "/", "=", "=", " ", " ", '"x"', '"a]b"', '"[c]"', '""', "{$v}", "a", "b1", "wave",
    "_x", "x_y", "9a", "a|b", "1", "-1", "1.5", "1.", "-", ".", "true", "True", "false", "é", "名", "a-b",
    "[b]", "[/b]", "[/]", "[a=1", "[a b=", " /]", "text", ",", "!", "'", "0",
]
BAD = ("Error parsing markup", "Expected to find a property", "unexpected closing slash", "failed to convert")


def main():
    count, seed = int(sys.argv[1]), int(sys.argv[2])
    rng = random.Random(seed)
    lines = []
    while len(lines) < count:
        s = "x " + "".join(rng.choice(PIECES) for _ in range(rng.randint(1, 8)))
        # LineParser.cs gets the text of a line: no comment and no character name.
        if "[" in s and not s.endswith(" ") and ":" not in s and "//" not in s:
            lines.append(s)
    with open(OUT, "w") as f:
        f.write("title: T\n---\n" + "\n".join(lines) + "\n===\n")

    cst = subprocess.run([TS, "parse", "--cst", OUT], capture_output=True, text=True, cwd=REPO).stdout
    markup = collections.Counter()
    bare = collections.Counter()
    for line in ANSI.sub("", cst).splitlines():
        m = NODE.match(line.strip())
        if not m:
            continue
        row = int(m[1]) - 2
        if m[2] in ("ERROR", "MISSING"):
            raise SystemExit(f"parse error at row {m[1]}")
        if m[2] == "markup":
            markup[row] += 1
        if m[2] == "text" and m[3] == "[":
            bare[row] += 1

    up = subprocess.run([MARKUP], input="\n".join(s.replace("{$v}", "{0}") for s in lines) + "\n",
                        capture_output=True, text=True).stdout.splitlines()
    assert len(up) == len(lines), (len(up), len(lines))
    stats = collections.Counter()
    bad = 0
    for i, (s, u) in enumerate(zip(lines, up)):
        types, _, diags = u.partition("\t")
        valid = "Error" not in types.split() and not any(b in diags for b in BAD)
        ours = markup[i] > 0 and bare[i] == 0
        key = ("markup" if ours else "text") + "/" + ("valid" if valid else "invalid")
        stats[key] += 1
        if ours and not valid:
            bad += 1
            print("markup here, invalid there:", repr(s), "|", types, "|", diags)
    print(dict(stats))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
