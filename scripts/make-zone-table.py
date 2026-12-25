#!/usr/bin/env python3
"""Writes calc/zone_table.blood: every time zone's changes since 1970, and the rule it follows after them.

Usage: make-zone-table.py tzdata.zi > calc/zone_table.blood. Needs the `zic` that comes with that data, which is
the public domain time zone database from IANA. Systems keep it in /usr/share/zoneinfo.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile

source = sys.argv[1]
version = open(source).readline().split()[-1]
out = tempfile.mkdtemp()
subprocess.run(["zic", "-b", "slim", "-d", out, source], check=True)


def minutes(text):
    """"-3:30" as POSIX writes an offset or a time."""
    sign = -1 if text.startswith("-") else 1
    parts = [int(p) for p in text.lstrip("+-").split(":")] + [0]
    return sign * (parts[0] * 60 + parts[1])


def rule(footer):
    """"CET-1CEST,M3.5.0,M10.5.0/3" as numbers. POSIX counts offsets to the west."""
    name = r"(?:<[^>]+>|[A-Za-z]+)"
    m = re.fullmatch(rf"{name}([-+\d:]+)(?:{name}([-+\d:]*),(.+),(.+))?", footer)
    own = -minutes(m[1])
    if not m[3]:
        return (own, own) + (0,) * 8
    turns = ()
    for turn in (m[3], m[4]):
        day, _, at = turn.partition("/")
        turns += tuple(int(x) for x in day[1:].split(".")) + (minutes(at or "2"),)
    return (own, -minutes(m[2]) if m[2] else own + 60) + turns


def read(path):
    """The changes since 1970 as (minute, offset), and the footer."""
    data = open(path, "rb").read()
    counts = struct.unpack(">6l", data[20:44])
    skip = 44 + counts[3] * 5 + counts[3] + counts[4] * 6 + counts[5] + counts[2] * 8 + counts[1] + counts[0]
    head = data[skip : skip + 44]
    assert head[:4] == b"TZif"
    _, _, _, times, types, letters = struct.unpack(">6l", head[20:44])
    at = skip + 44
    when = struct.unpack(f">{times}q", data[at : at + 8 * times])
    at += 8 * times
    kind = data[at : at + times]
    at += times
    offsets = [struct.unpack(">lbb", data[at + 6 * i : at + 6 * i + 6])[0] for i in range(types)]
    footer = data.rstrip(b"\n").rsplit(b"\n", 1)[1].decode()
    first = offsets[0]
    changes = []
    for t, k in zip(when, kind):
        if t <= 0:
            first = offsets[k]
        elif round(offsets[k] / 60) != (changes[-1][1] if changes else round(first / 60)):
            changes.append((t // 60, round(offsets[k] / 60)))
    return [(0, round(first / 60))] + changes, footer


zones, links, rules, table, seen = [], [], [], [], {}
names = []
for folder, _, files in os.walk(out):
    names += [os.path.relpath(os.path.join(folder, f), out) for f in files]
own = {}
for line in open(source):
    if line.startswith("L "):
        _, target, name = line.split()
        own[name] = target
for name in sorted(names):
    if name in ("Factory", "posixrules"):
        continue
    if name in own:
        target = own[name]
        while target in own:
            target = own[target]
        links.append((name, target))
        continue
    changes, footer = read(os.path.join(out, name))
    r = rule(footer)
    if r not in rules:
        rules.append(r)
    zones.append((name, rules.index(r), len(table), len(changes)))
    table += changes

print("// Made by scripts/make-zone-table.py from the IANA time zone database, %s. Do not edit." % version)
print("namespace calc\n")
print("/// Each zone's name, the rule it follows after its last change, and where its changes stand in CHANGES.")
print("pub const ZONES: [(str, u64, u64, u64); %d] = [" % len(zones))
for z in zones:
    print('    ("%s", %d, %d, %d),' % z)
print("]\n")
print("/// Other names, and the zone each one stands for.")
print("pub const ZONE_LINKS: [(str, str); %d] = [" % len(links))
for l in links:
    print('    ("%s", "%s"),' % l)
print("]\n")
print("/// Minutes east of Greenwich in winter and in summer. Then when summer begins and ends: the month, which")
print("/// week of it (5 is the last), the day (0 is Sunday), and the minute of that day. No month: no summer time.")
print("pub const ZONE_RULES: [(i64, i64, i64, i64, i64, i64, i64, i64, i64, i64); %d] = [" % len(rules))
for r in rules:
    print("    (%s)," % ", ".join(str(x) for x in r))
print("]\n")
print("/// The minute since 1970 from which an offset holds, times 4096, plus the offset in minutes, plus 2048.")
print("pub const CHANGES: [i64; %d] = [" % len(table))
packed = [t * 4096 + o + 2048 for t, o in table]
for i in range(0, len(packed), 9):
    print("    " + ", ".join(str(p) for p in packed[i : i + 9]) + ",")
print("]")
