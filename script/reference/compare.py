#!/usr/bin/env python3
"""Compare the trees of this grammar with the trees of the Yarn Spinner ANTLR parser.

usage: compare.py [-v] PATH...

A PATH is a .yarn file or a directory that is searched for .yarn files.
Exits with 1 when a tree differs or a file is an error only here.
"""
import difflib
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
TS = os.path.join(REPO, "node_modules", ".bin", "tree-sitter")
if not os.path.exists(TS):
    TS = "tree-sitter"
ANTLR = os.path.join(HERE, "work", "antlr", "Antlr")

ANSI = re.compile(r"\x1b\[[0-9;]*m")
CST = re.compile(r'^\d+:\d+ *- (\d+:\d+)( *)(?:[a-z_]+: )?(?:"(.*)"|([A-Za-z_]+)(?: `(.*)`)?)$')
TOKEN = re.compile(r'^(!ERR )?([A-Z_]+) "(.*)" \[\d+,\d+\]$')

TEXTUAL = {"text", "command_text"}


def squash(s):
    return re.sub(r"[\s\\]", "", s)


def unescape(s):
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "r": "\r", "t": "\t"}.get(m[1], m[1]), s)


def merge(children):
    """Merge adjacent text leaves and drop the ones that are only whitespace."""
    out = []
    for c in children:
        if isinstance(c, tuple) and c[0] in TEXTUAL and c[1] and isinstance(c[1][0], str):
            if out and isinstance(out[-1], tuple) and out[-1][0] == c[0]:
                out[-1] = (c[0], [out[-1][1][0] + c[1][0]])
                continue
        out.append(c)
    return [c for c in out if not (isinstance(c, tuple) and c[0] in TEXTUAL and c[1] == [""])]


# ---- tree-sitter ----

def ts_tree(path):
    out = subprocess.run([TS, "parse", "--cst", path], capture_output=True, text=True, cwd=REPO).stdout
    root = ("ROOT", [])
    stack = [(-1, root)]
    error = False
    for line in ANSI.sub("", out).splitlines():
        m = CST.match(line)
        if not m:
            if line.strip():
                error = True  # multi-line or unexpected output
            continue
        depth = len(m[1]) + len(m[2])
        while stack[-1][0] >= depth:
            stack.pop()
        parent = stack[-1][1]
        if m[3] is not None:
            parent[1].append(m[3])
            continue
        name, text = m[4], m[5]
        if name in ("ERROR", "MISSING"):
            error = True
        if name == "comment":
            continue
        if name == "escape_sequence":
            name = "text"
        node = (name, [squash(unescape(text))] if text is not None else [])
        parent[1].append(node)
        stack.append((depth, node))
    if "MISSING" in out or "ERROR" in out:
        error = True

    def as_text(n):
        """Markup and character names are text to the ANTLR parser."""
        if isinstance(n, str):
            return [("text", [squash(n)])]
        if n[0] not in ("markup", "markup_property", "true", "false"):
            return [("text", [n[1][0]])]
        out = []
        kids = list(n[1])
        i = 0
        while i < len(kids):
            if kids[i] == "{":
                j = kids.index("}", i)
                out.extend(fix(k) for k in kids[i:j + 1])
                i = j + 1
                continue
            out.extend(as_text(kids[i]))
            i += 1
        return out

    def fix(n):
        if isinstance(n, str):
            return n
        kids = []
        for c in n[1]:
            if n[0] == "line_formatted_text" and (c == ":" or (isinstance(c, tuple) and c[0] in ("markup", "character_name"))):
                kids.extend(as_text(c))
            else:
                kids.append(fix(c))
        return (n[0], merge(kids))

    return fix(root[1][0]) if root[1] else None, error


# ---- ANTLR ----

LEAF = {
    "ID": "identifier", "FUNC_ID": "identifier", "NUMBER": "number", "VAR_ID": "variable",
    "STRING": "string", "KEYWORD_TRUE": "true", "KEYWORD_FALSE": "false",
    "HASHTAG_TEXT": "hashtag_text", "HEADER_TEXT": "header_value", "TEXT": "text",
    "COMMAND_TEXT": "command_text",
}
DROP = {"NEWLINE", "EOF", "BLANK_LINE_FOLLOWING_OPTION"}
RENAME = {"dialogue": "source_file", "typeMemberReference": "type_member_reference"}


def antlr_tree(path):
    out = subprocess.run([ANTLR, "--tree", path], capture_output=True, text=True).stdout.splitlines()
    ok = "\tOK\t" in out[0]
    if not ok:
        return None, False
    root = ("ROOT", [])
    stack = [root]
    for line in out[1:]:
        s = line.strip()
        if s.startswith("lex ") or s.startswith("parse "):
            continue
        if s.startswith("("):
            node = (s[1:], [])
            stack[-1][1].append(node)
            stack.append(node)
        elif s == ")":
            stack.pop()
        else:
            m = TOKEN.match(s)
            if not m:
                raise ValueError(s)
            stack[-1][1].append(("TOKEN", m[2], unescape(m[3])))
    return (conv(root[1][0]) if ok else None), ok


def conv_children(children):
    out = []
    i = 0
    while i < len(children):
        c = children[i]
        if c[0] == "TOKEN":
            _, kind, text = c
            if kind == "INDENT":
                depth, j = 1, i + 1
                while depth:
                    if children[j][0] == "TOKEN" and children[j][1] == "INDENT":
                        depth += 1
                    if children[j][0] == "TOKEN" and children[j][1] == "DEDENT":
                        depth -= 1
                    j += 1
                out.append(("block", conv_children(children[i + 1:j - 1])))
                i = j
                continue
            if kind in LEAF:
                name = LEAF[kind]
                out.append((name, [squash(text)]))
            elif kind not in DROP and kind != "DEDENT":
                out.append(text.strip())
        else:
            out.extend(conv_node(c))
        i += 1
    return merge(out)


def conv_node(n):
    name, children = n
    if name == "enum_case_statement":
        children = [c for c in children if not (c[0] == "TOKEN" and c[1] in ("INDENT", "DEDENT"))]
    kids = conv_children(children)
    if name in ("statement", "value"):
        return kids
    if name == "variable":
        return kids
    if name == "body" and not kids:
        return []
    if name == "expression":
        if len(kids) == 1:
            return kids
        if kids[0] == "(":
            return [("parenthesized_expression", kids)]
        if len(kids) == 2:
            return [("unary_expression", kids)]
        return [("binary_expression", kids)]
    return [(RENAME.get(name, name), kids)]


def conv(n):
    return conv_node(n)[0]


def show(n, depth=0, out=None):
    out = [] if out is None else out
    pad = "  " * depth
    if isinstance(n, str):
        out.append(f'{pad}"{n}"')
    elif n[1] and all(isinstance(c, str) for c in n[1]) and n[0] in (set(LEAF.values())):
        out.append(f"{pad}{n[0]} `{n[1][0]}`")
    else:
        out.append(f"{pad}{n[0]}")
        for c in n[1]:
            show(c, depth + 1, out)
    return out


def yarn_files(paths):
    for path in paths:
        if os.path.isdir(path):
            for root, _, names in sorted(os.walk(path)):
                yield from (os.path.join(root, n) for n in sorted(names) if n.endswith(".yarn"))
        else:
            yield path


def main():
    verbose = "-v" in sys.argv
    files = [os.path.abspath(p) for p in yarn_files(a for a in sys.argv[1:] if a != "-v")]
    counts = {"same": 0, "differ": 0, "both-error": 0, "ts-only-error": 0, "antlr-only-error": 0}

    def both(path):
        return antlr_tree(path), ts_tree(path)

    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(both, files))
    for path, ((a, a_ok), (t, t_err)) in zip(files, results):
        if not a_ok:
            key = "both-error" if t_err else "antlr-only-error"
        elif t_err:
            key = "ts-only-error"
        else:
            key = "same" if show(a) == show(t) else "differ"
        counts[key] += 1
        if key not in ("same", "both-error") or verbose:
            print(f"{key:18} {os.path.relpath(path)}")
        if key == "differ":
            diff = difflib.unified_diff(show(a), show(t), "antlr", "tree-sitter", lineterm="", n=2)
            print("\n".join(list(diff)[:40]))
    print(counts)
    return 0 if counts["differ"] == counts["ts-only-error"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
