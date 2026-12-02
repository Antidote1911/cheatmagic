#!/usr/bin/env python3
"""Vérifie que chaque chaîne tr() de l'interface a une traduction anglaise.

Usage : scripts/check_i18n.py   (depuis la racine du dépôt ; code de retour 1 s'il en manque)
"""
import glob, re, sys

LIT = r'"(?:[^"\\]|\\.)*"'
table = open("src/core/i18n_en.inc", encoding="utf-8").read()
keys = set(m.group(1) for m in re.finditer(r"^\{(" + LIT + r"), ", table, re.M))
missing = []
for path in sorted(glob.glob("src/gui/*.cpp") + glob.glob("src/gui/*.h")):
    src = open(path, encoding="utf-8").read()
    for m in re.finditer(r"\btr\(\s*((?:" + LIT + r"\s*)+)", src):
        text = '"' + "".join(p[1:-1] for p in re.findall(LIT, m.group(1))) + '"'
        # Les raccourcis (Ctrl+T…) et les textes sans lettre n'ont pas à être traduits.
        if text in keys or re.fullmatch(r'"(Ctrl\+[A-Za-z+]+|[^A-Za-zÀ-ÿ]*)"', text):
            continue
        missing.append((path, text))
for path, text in missing:
    print(f"{path}: pas de traduction pour {text}")
print(f"{len(keys)} entrées, {len(missing)} chaîne(s) sans traduction")
sys.exit(1 if missing else 0)
