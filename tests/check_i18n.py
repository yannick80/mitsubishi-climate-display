#!/usr/bin/env python3
"""Every German text passed to tr() needs an English entry in components/mhi_aircon/i18n.cpp.

Reads the sources as text: the string literals inside each tr(...) (adjacent literals are
joined, as the compiler does), plus the tables whose entries go through tr() by name
(N, WORDS in ui/*.h and the mode names and labels of MODES). Exits 1 on a missing entry.
"""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')

table_src = (ROOT / "components/mhi_aircon/i18n.cpp").read_text()
TABLE = set(re.findall(r'^\s*\{"((?:[^"\\]|\\.)*)",', table_src, re.M))


def literals(code):
    """String literals of a piece of code, adjacent ones joined."""
    out, last_end, current = [], None, None
    for m in LITERAL.finditer(code):
        if current is not None and code[last_end : m.start()].strip() == "":
            current += m.group(1)
        else:
            if current is not None:
                out.append(current)
            current = m.group(1)
        last_end = m.end()
    if current is not None:
        out.append(current)
    return out


def tr_arguments(src):
    """The text inside each tr( … ) with balanced parentheses, string literals respected."""
    for m in re.finditer(r"(?<![A-Za-z0-9_])tr\(", src):
        i, depth, in_str = m.end(), 1, False
        while i < len(src) and depth:
            c = src[i]
            if in_str:
                if c == "\\":
                    i += 1
                elif c == '"':
                    in_str = False
            elif c == '"':
                in_str = True
            elif c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
            i += 1
        yield src[m.end() : i - 1]


wanted = {}
files = [p for p in (ROOT / "components").rglob("*.cpp") if p.name != "i18n.cpp"]
files += list((ROOT / "ui").glob("*.h")) + list((ROOT / "ui").glob("*.yaml"))
files += [ROOT / "klima-display.yaml"]
for path in files:
    src = path.read_text()
    for arg in tr_arguments(src):
        for text in literals(arg):
            wanted.setdefault(text, path.relative_to(ROOT))
    # tables translated by name
    for m in re.finditer(r"\b(?:N|WORDS|COUNTRIES)\[\] = \{(.*?)\};", src, re.S):
        for text in literals(m.group(1)):
            wanted.setdefault(text, path.relative_to(ROOT))
    for m in re.finditer(r"\{mhi::Mode::\w+, (\"[^\"]*\"), (\"[^\"]*\")", src):
        for text in literals(m.group(1)) + literals(m.group(2)):
            wanted.setdefault(text, path.relative_to(ROOT))

missing = sorted((t, str(f)) for t, f in wanted.items() if t not in TABLE)
for text, where in missing:
    print(f"no English for {text!r} ({where})")
unused = sorted(TABLE - set(wanted))
for text in unused:
    print(f"note: unused entry {text!r}")
print(f"{len(wanted)} texts, {len(missing)} without English")
sys.exit(1 if missing else 0)
