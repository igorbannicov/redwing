#!/usr/bin/env python3
"""Checks that need no build: the English and Russian manuals have the same headings, and every TRANS ("...") string of
the code has a line in the language files. Missing translations are warnings (the list is not empty today); a manual out of
step is an error. Run from anywhere: python3 tools/ci/check-docs.py"""
import os
import re
import sys

root = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
errors = 0


def headings(name):
    with open(os.path.join(root, "docs", "manual", name), encoding="utf-8") as f:
        return [len(m.group(1)) for line in f if (m := re.match(r"(#{1,3}) ", line))]


en, ru = headings("redwing.md"), headings("redwing.ru.md")
if en != ru:
    errors += 1
    print(f"::error::redwing.md has {len(en)} headings and redwing.ru.md {len(ru)}, or their levels differ: the manuals are out of step")
else:
    print(f"manuals: {len(en)} headings in both")

trans = re.compile(r'TRANS\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\)')
strings = set()
for top in ("Source", "plugins"):
    for dirpath, _, files in os.walk(os.path.join(root, top)):
        for name in files:
            if name.endswith((".cpp", ".h", ".mm")):
                with open(os.path.join(dirpath, name), encoding="utf-8", errors="replace") as f:
                    strings.update(m.group(1) for m in trans.finditer(f.read()))

lang_dir = os.path.join(root, "plugins", "Resources", "lang")
for name in sorted(os.listdir(lang_dir)):
    if not name.endswith(".txt"):
        continue
    with open(os.path.join(lang_dir, name), encoding="utf-8") as f:
        keys = {m.group(1) for line in f if (m := re.match(r'\s*"((?:[^"\\]|\\.)*)"\s*=\s*"', line))}
    missing = sorted(strings - keys)
    print(f"{name}: {len(keys)} lines, {len(missing)} strings of the code without a translation")
    if missing:
        print(f"::warning file=plugins/Resources/lang/{name}::{len(missing)} strings without a translation, e.g. {missing[0]!r}")

sys.exit(1 if errors else 0)
