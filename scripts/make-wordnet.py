#!/usr/bin/env python3
"""Makes Orlok's dictionary for Windows and Linux from Princeton's WordNet 3.0.

usage: make-wordnet.py WORDNET_DICT_FOLDER OUT_FOLDER

WORDNET_DICT_FOLDER holds WordNet 3.0's data.*, index.* and *.exc files, as in the `dict` folder of
WNdb-3.0.tar.gz from wordnet.princeton.edu, or /usr/share/wordnet after `apt install wordnet-base`.

It writes three files, sorted, so that a word can be found without reading all of them:
  words.txt  a lemma, a tab, then one `n`, `v`, `a` or `r` and the byte offsets of its senses in senses.txt
             for each part of speech, most used first: `bank\tn 1204,1388 v 2290`
  senses.txt one sense a line: its part of speech, a tab, its words, a tab, its gloss
  forms.txt  WordNet's irregular forms: the form, a tab, its part of speech, a tab, its bases: `went\tv\tgo`
"""
import os
import sys

POS = [("noun", "n"), ("verb", "v"), ("adj", "a"), ("adv", "r")]


def words_of(fields):
    # A synset line: offset lex_filenum ss_type w_cnt(hex) word lex_id ... p_cnt ...
    count = int(fields[3], 16)
    out = []
    for i in range(count):
        w = fields[4 + 2 * i].replace("_", " ")
        # Adjectives carry a marker such as (a) or (p).
        if w.endswith(")") and "(" in w:
            w = w[: w.index("(")]
        if w not in out:
            out.append(w)
    return out


def main(src, out):
    os.makedirs(out, exist_ok=True)
    senses = bytearray()
    where = {}  # (pos letter, wordnet offset) -> our byte offset
    for name, letter in POS:
        with open(os.path.join(src, f"data.{name}"), encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith("  "):
                    continue
                head, _, gloss = line.rstrip("\n").partition(" | ")
                fields = head.split(" ")
                kind = "a" if fields[2] in ("a", "s") else fields[2]
                text = f"{kind}\t{', '.join(words_of(fields))}\t{gloss.strip()}\n"
                where[(letter, fields[0])] = len(senses)
                senses += text.encode("utf-8")
    lemmas = {}
    for name, letter in POS:
        with open(os.path.join(src, f"index.{name}"), encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith("  "):
                    continue
                fields = line.split()
                lemma = fields[0].replace("_", " ")
                synsets = int(fields[2])
                offsets = fields[-synsets:]
                ids = ",".join(str(where[(letter, o)]) for o in offsets)
                lemmas.setdefault(lemma, []).append(f"{letter} {ids}")
    with open(os.path.join(out, "senses.txt"), "wb") as f:
        f.write(senses)
    with open(os.path.join(out, "words.txt"), "w", encoding="utf-8", newline="\n") as f:
        for lemma in sorted(lemmas, key=lambda s: s.encode("utf-8")):
            f.write(f"{lemma}\t{' '.join(lemmas[lemma])}\n")
    forms = []
    for name, letter in POS:
        path = os.path.join(src, f"{name}.exc")
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                parts = line.split()
                if len(parts) >= 2:
                    forms.append((parts[0].replace("_", " "), letter, " ".join(p.replace("_", "+") for p in parts[1:])))
    with open(os.path.join(out, "forms.txt"), "w", encoding="utf-8", newline="\n") as f:
        for form, letter, bases in sorted(forms, key=lambda t: (t[0].encode("utf-8"), t[1])):
            f.write(f"{form}\t{letter}\t{bases}\n")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
