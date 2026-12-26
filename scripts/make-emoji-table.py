#!/usr/bin/env python3
"""Writes core/emoji_table.blood: every emoji and symbol that the picker offers, with the words that find it.

Follows Scripts/gen-emoji.js in Tinycast, which is where the symbols below are from. The emoji are Unicode's and their
keywords the English ones of its Common Locale Data Repository (CLDR), both from CLDR's release 48:

    test=https://raw.githubusercontent.com/unicode-org/cldr/release-48/tools/cldr-code/src/main/resources/org/unicode/cldr/util/data/emoji/emoji-test.txt
    json=https://raw.githubusercontent.com/unicode-org/cldr-json/48.0.0/cldr-json
    curl -fsSo emoji-test.txt $test
    curl -fsSo full.json $json/cldr-annotations-full/annotations/en/annotations.json
    curl -fsSo derived.json $json/cldr-annotations-derived-full/annotationsDerived/en/annotations.json
    scripts/make-emoji-table.py emoji-test.txt full.json derived.json > core/emoji_table.blood
"""
import json
import re
import sys

# Newer emoji have no picture yet in the fonts that systems bring.
NEWEST = 17.0

GROUPS = {
    "Smileys & Emotion": "sp",
    "People & Body": "sp",
    "Animals & Nature": "an",
    "Food & Drink": "fd",
    "Activities": "ac",
    "Travel & Places": "tp",
    "Objects": "ob",
    "Symbols": "sy",
    "Flags": "fl",
}

# Symbols that are no emoji: the symbol, its name, and more words that find it.
SYMBOLS = {
    "xa": """
← | leftwards arrow | left back previous
↑ | upwards arrow | up top
→ | rightwards arrow | right next forward
↓ | downwards arrow | down bottom
↖ | north west arrow | diagonal up left
↗ | north east arrow | diagonal up right
↘ | south east arrow | diagonal down right
↙ | south west arrow | diagonal down left
↔ | left right arrow | horizontal both
↕ | up down arrow | vertical both
↩ | leftwards arrow with hook | return undo back
↪ | rightwards arrow with hook | redo forward
↰ | upwards arrow with tip leftwards | turn
↱ | upwards arrow with tip rightwards | turn
↲ | downwards arrow with tip leftwards | turn
↳ | downwards arrow with tip rightwards | turn branch
⇄ | rightwards arrow over leftwards arrow | swap exchange sync
⇅ | upwards arrow leftwards of downwards arrow | swap sort
⇐ | leftwards double arrow | implies
⇑ | upwards double arrow | shift
⇒ | rightwards double arrow | implies therefore
⇓ | downwards double arrow |
⇔ | left right double arrow | iff equivalent
⇧ | upwards white arrow | shift key
⇪ | upwards white arrow from bar | caps lock key
➔ | heavy wide-headed rightwards arrow | pointer
➜ | heavy round-tipped rightwards arrow | pointer
➤ | black rightwards arrowhead | pointer bullet
""",
    "xc": """
$ | dollar sign | usd money currency
¢ | cent sign | money currency
£ | pound sign | gbp sterling money currency
€ | euro sign | eur money currency
¥ | yen sign | jpy yuan money currency
₹ | indian rupee sign | inr money currency
₩ | won sign | krw money currency
₽ | ruble sign | rub money currency
₺ | turkish lira sign | try money currency
₫ | dong sign | vnd money currency
₴ | hryvnia sign | uah money currency
₦ | naira sign | ngn money currency
₪ | new shekel sign | ils money currency
฿ | baht sign | thb money currency
₿ | bitcoin sign | btc crypto money currency
₡ | colon sign | crc money currency
₱ | peso sign | php money currency
₨ | rupee sign | pkr money currency
₸ | tenge sign | kzt money currency
¤ | generic currency sign | money
""",
    "xm": """
+ | plus sign | add addition
− | minus sign | subtract subtraction
× | multiplication sign | times multiply
÷ | division sign | divide
= | equals sign | equal
≠ | not equal to | unequal
≈ | almost equal to | approximately
< | less-than sign |
> | greater-than sign |
≤ | less-than or equal to |
≥ | greater-than or equal to |
± | plus-minus sign | plus or minus
¬ | not sign | negation
√ | square root | radical
∛ | cube root | radical
∞ | infinity | forever
∑ | n-ary summation | sum sigma
∏ | n-ary product | pi product
∫ | integral | calculus
∂ | partial differential | calculus derivative
∆ | increment | delta difference
∇ | nabla | gradient del
∈ | element of | set member
∉ | not an element of | set
∩ | intersection | set
∪ | union | set
⊂ | subset of | set
⊃ | superset of | set
∅ | empty set | null
∧ | logical and | conjunction
∨ | logical or | disjunction
⊕ | circled plus | xor direct sum
∝ | proportional to |
∴ | therefore |
∵ | because | since
° | degree sign | temperature angle
‰ | per mille sign | permille thousand
µ | micro sign | mu micro
π | greek small letter pi | math constant
Ω | greek capital letter omega | ohm resistance
¼ | vulgar fraction one quarter | fourth
½ | vulgar fraction one half |
¾ | vulgar fraction three quarters |
ƒ | latin small letter f with hook | function florin
""",
    "xs": """
■ | black square | shape filled
□ | white square | shape outline
▪ | black small square | shape
▫ | white small square | shape
▲ | black up-pointing triangle | shape
△ | white up-pointing triangle | shape
▶ | black right-pointing triangle | play shape
▷ | white right-pointing triangle | play shape
▼ | black down-pointing triangle | shape
▽ | white down-pointing triangle | shape
◀ | black left-pointing triangle | shape
◁ | white left-pointing triangle | shape
● | black circle | dot shape filled
○ | white circle | shape outline
◆ | black diamond | shape
◇ | white diamond | shape
★ | black star | favorite shape filled
☆ | white star | favorite shape outline
✓ | check mark | tick done yes
✗ | ballot x | cross no wrong
♠ | black spade suit | cards
♣ | black club suit | cards
♥ | black heart suit | cards love
♦ | black diamond suit | cards
• | bullet | list point dot
◦ | white bullet | list point
‣ | triangular bullet | list point
· | middle dot | interpunct
— | em dash | long dash punctuation
– | en dash | dash range punctuation
… | horizontal ellipsis | dots punctuation
« | left-pointing double angle quotation mark | guillemet quote
» | right-pointing double angle quotation mark | guillemet quote
‘ | left single quotation mark | quote
’ | right single quotation mark | quote apostrophe
“ | left double quotation mark | quote
” | right double quotation mark | quote
„ | double low-9 quotation mark | quote
† | dagger | footnote
‡ | double dagger | footnote
§ | section sign | paragraph law
¶ | pilcrow sign | paragraph
© | copyright sign | legal
® | registered sign | trademark legal
™ | trade mark sign | trademark legal
№ | numero sign | number
¡ | inverted exclamation mark | spanish punctuation
¿ | inverted question mark | spanish punctuation
◉ | fisheye | bullseye target circle dot
◎ | bullseye | target circle ring
# | number sign | hash pound sharp
* | asterisk | star multiply wildcard
@ | at sign | at arobase email
& | ampersand | and
% | percent sign | percent modulo
⁉ | exclamation question mark | interrobang surprise
‼ | double exclamation mark | bang emphasis
℗ | sound recording copyright | phonogram copyright publishing
℠ | service mark | servicemark trademark
ª | feminine ordinal indicator | feminine ordinal spanish
º | masculine ordinal indicator | masculine ordinal spanish portuguese
""",
    "xj": """
※ | reference mark | kome komejirushi note footnote annotation
〃 | ditto mark | same repeat above
〄 | japanese industrial standard symbol | jis
〆 | ideographic closing mark | shime close seal
〇 | ideographic number zero | maru circle zero
〒 | postal mark | post yubin mail address
〓 | geta mark | tofu missing glyph
〶 | circled postal mark | post yubin mail
〷 | ideographic telegraph line feed separator symbol | telegraph
〻 | vertical ideographic iteration mark | repeat
〼 | masu mark | square
〜 | wave dash | tilde range approximately
～ | fullwidth tilde | wave dash range
・ | katakana middle dot | nakaguro separator interpunct
― | horizontal bar | quotation dash long
‥ | two dot leader | ellipsis dots
々 | ideographic iteration mark | noma kurikaeshi repeat
ゝ | hiragana iteration mark | repeat
ゞ | hiragana voiced iteration mark | repeat dakuten
ヽ | katakana iteration mark | repeat
ヾ | katakana voiced iteration mark | repeat dakuten
゠ | katakana-hiragana double hyphen | double hyphen
ヵ | katakana letter small ka | counter months
ヶ | katakana letter small ke | counter months ka
〳 | vertical kana repeat mark upper half | repeat vertical
〴 | voiced vertical kana repeat mark upper half | repeat dakuten
〵 | vertical kana repeat mark lower half | repeat vertical
〈 | left angle bracket | quote open
〉 | right angle bracket | quote close
《 | left double angle bracket | quote title open
》 | right double angle bracket | quote title close
「 | left corner bracket | kagi quote open
」 | right corner bracket | kagi quote close
『 | left white corner bracket | quote title open
』 | right white corner bracket | quote title close
【 | left black lenticular bracket | heading open
】 | right black lenticular bracket | heading close
︱ | vertical em dash | tategaki presentation form
︵ | vertical left parenthesis | tategaki presentation form open
︶ | vertical right parenthesis | tategaki presentation form close
︻ | vertical left black lenticular bracket | tategaki heading open
︼ | vertical right black lenticular bracket | tategaki heading close
﹁ | vertical left corner bracket | tategaki kagi quote open
﹂ | vertical right corner bracket | tategaki kagi quote close
﹃ | vertical left white corner bracket | tategaki quote open
﹄ | vertical right white corner bracket | tategaki quote close
""",
    "xk": """
⌘ | command key | cmd looped square place of interest
⌥ | option key | opt alt
⌃ | control key | ctrl caret up arrowhead
⎋ | escape key | esc
⏎ | return key | enter newline carriage
⌤ | enter key | enter numpad
⌫ | delete key | backspace erase backward
⌦ | forward delete key | delete forward fn
⇥ | tab key | tab right
⇤ | backtab key | shift tab left
⇱ | home key | home corner
⇲ | end key | end corner
⇞ | page up key | pgup page up
⇟ | page down key | pgdn page down
⏏ | eject key | eject media disk
⌧ | clear key | clear numpad
⎙ | print screen key | print screen sysrq
␣ | space symbol | space blank open box
⌀ | diameter sign | diameter engineering average
⌂ | house | home house
⌨ | keyboard | keyboard
⚙ | gear | settings cog preferences
\uf8ff | apple logo | apple logo private
""",
}

AS_PICTURE = "\ufe0f"
TONES = {chr(c) for c in range(0x1F3FB, 0x1F400)}


def clean(text):
    return " ".join(text.lower().replace("|", " ").replace(",", " ").split())


def keywords(glyph, name):
    """CLDR's keywords without those that are a word of the name. It lists most emoji without their U+FE0F."""
    words = known.get(glyph) or known.get(glyph.replace(AS_PICTURE, "")) or []
    out = []
    for word in map(clean, words):
        if word and word not in name.split() and word not in out:
            out.append(word)
    return ",".join(out)


test, full, derived = sys.argv[1:]
known = {}
# What is written by hand wins over what is put together from its parts.
for path, key in ((derived, "annotationsDerived"), (full, "annotations")):
    for glyph, said in json.load(open(path, encoding="utf-8"))[key]["annotations"].items():
        if said.get("default"):
            known[glyph] = said["default"]

group, found, toned = None, [], set()
for line in open(test, encoding="utf-8"):
    if line.startswith("# group:"):
        group = GROUPS.get(line.split(":", 1)[1].strip())
    m = re.match(r"([0-9A-F ]+?)\s*;\s*fully-qualified\s*#\s*\S+\s+E(\d+\.\d+)\s+(.*)", line)
    if not m or not group or float(m[2]) > NEWEST:
        continue
    glyph = "".join(chr(int(c, 16)) for c in m[1].split())
    if TONES & set(glyph):
        toned.add("".join(c for c in glyph if c not in TONES))
    else:
        found.append((glyph, clean(m[3]), group))

rows = []
for glyph, name, group in found:
    bare = glyph.replace(AS_PICTURE, "")
    # With more than one person in it there is no telling whose tone is meant.
    tone = len(bare) == 1 and bare in toned
    rows.append((glyph, name, group, "1" if tone else "0", keywords(glyph, name)))
for group, lines in SYMBOLS.items():
    for line in lines.strip().splitlines():
        glyph, name, words = (part.strip() for part in line.split("|"))
        rows.append((glyph, name, group, "0", ",".join(words.split())))

if len({row[0] for row in rows}) != len(rows):
    sys.exit("a glyph is in the table twice")
if len(rows) < 1900:
    sys.exit("only %d glyphs" % len(rows))

print("// Made by scripts/make-emoji-table.py from Unicode Emoji %s and CLDR 48. Do not edit." % NEWEST)
print("namespace core\n")
print("/// The glyph, its name, its category, whether it takes a skin tone, and its keywords.")
print("priv const EMOJI: [str; %d] = [" % len(rows))
for row in rows:
    text = "|".join(row)
    if '"' in text or "\\" in text or text.count("|") != 4:
        sys.exit("cannot be written: " + text)
    print('    "%s",' % text.replace("$", "$$"))
print("]")
