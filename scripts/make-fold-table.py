#!/usr/bin/env python3
"""Writes core/fold_table.blood: letters whose searchable form Blood's own lower-casing does not give.

An accented letter becomes its base letter, a full-width form its plain one, a letter such as the
German sharp s its spelled-out form. The data is Unicode's, by way of Python's unicodedata.
"""
import sys
import unicodedata as u


def fold(ch):
    kind = u.decomposition(ch).split(" ", 1)[0]
    text = u.normalize("NFKC", ch) if kind in ("<wide>", "<narrow>") else ch
    text = "".join(c for c in u.normalize("NFD", text) if u.category(c) != "Mn")
    text = "".join(c for c in u.normalize("NFD", text.casefold()) if u.category(c) != "Mn")
    return u.normalize("NFC", text)


rows, spelled = [], []
for cp in range(0xA0, 0x10000):
    ch = chr(cp)
    if u.category(ch) in ("Cs", "Cn", "Co", "Mn", "Cf") or 0xAC00 <= cp <= 0xD7A3:
        continue
    want = fold(ch)
    if want == ch.lower() and len(want) == 1:
        continue
    if len(want) == 1:
        rows.append((cp, ord(want)))
    elif want:
        spelled.append((cp, want))

print("// Made by scripts/make-fold-table.py from Unicode %s. Do not edit." % u.unidata_version)
print("namespace core\n")
print("/// Pairs of a letter and its searchable form, in order of the letter.")
print("priv const FOLDS: [u32; %d] = [" % (2 * len(rows)))
for i in range(0, len(rows), 6):
    print("    " + ", ".join("0x%X, 0x%X" % r for r in rows[i : i + 6]) + ",")
print("]\n")
print("/// Letters that become more than one.")
print("priv const SPELLED: [(u32, str); %d] = [" % len(spelled))
for cp, text in spelled:
    print('    (0x%X, "%s"),' % (cp, text))
print("]")
gone = [cp for cp in range(0xA0, 0x10000) if u.category(chr(cp)) in ("Mn", "Cf")]
runs = []
for cp in gone:
    if runs and runs[-1][1] == cp - 1:
        runs[-1][1] = cp
    else:
        runs.append([cp, cp])
print("\n/// First and last of each run of accents and invisible marks, which searching ignores.")
print("priv const IGNORED: [u32; %d] = [" % (2 * len(runs)))
for i in range(0, len(runs), 6):
    print("    " + ", ".join("0x%X, 0x%X" % tuple(r) for r in runs[i : i + 6]) + ",")
print("]")
print(len(rows), len(spelled), file=sys.stderr)
