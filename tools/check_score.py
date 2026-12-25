#!/usr/bin/env python3
"""Compares a MusicXML piano score with a MIDI file or another MusicXML score: every pitch at every onset, bars in printed order.

    python3 -I tools/check_score.py assets/scores/fur-elise.musicxml assets/sources/fur_Elise_WoO59.mid
"""
import struct
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from fractions import Fraction

SEMI = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def musicxml(path):
    """(onset in quarters, pitch, duration) of the sounded notes, the graces apart, and the bars as (start, number)."""
    notes, graces, bars = [], [], []
    start, div = Fraction(0), 1
    for measure in ET.parse(path).getroot().find("part").findall("measure"):
        bars.append((start, measure.get("number")))
        at = longest = previous = Fraction(0)
        for e in measure:
            if e.tag == "attributes" and e.find("divisions") is not None:
                div = int(e.find("divisions").text)
            d = Fraction(int(e.findtext("duration", "0")), div) if e.tag in ("note", "backup", "forward") else 0
            if e.tag == "backup":
                at -= d
            elif e.tag == "forward":
                at += d
            elif e.tag == "note":
                chord = e.find("chord") is not None
                onset = previous if chord else at
                p = e.find("pitch")
                if p is not None:
                    midi = 12 * (int(p.findtext("octave")) + 1) + SEMI[p.findtext("step")] + int(float(p.findtext("alter", "0")))
                    if e.find("grace") is not None:
                        graces.append((start + onset, midi))
                    elif not any(t.get("type") == "stop" for t in e.findall("tie")):
                        notes.append((start + onset, midi, d))
                if not chord:
                    previous = at
                    at += d
            longest = max(longest, at)
        start += longest
    return notes, graces, bars


def midi(path):
    data = open(path, "rb").read()
    division = struct.unpack(">H", data[12:14])[0]
    at, notes = 14, []
    while at < len(data):
        size = struct.unpack(">I", data[at + 4:at + 8])[0]
        i, end, tick, status, held = at + 8, at + 8 + size, 0, 0, {}

        def number(i):
            v = 0
            while True:
                v = v << 7 | data[i] & 127
                i += 1
                if data[i - 1] < 128:
                    return v, i
        while i < end:
            delta, i = number(i)
            tick += delta
            if data[i] >= 128:
                status = data[i]
                i += 1
            if status == 0xFF:
                n, i = number(i + 1)
                i += n
            elif status in (0xF0, 0xF7):
                n, i = number(i)
                i += n
            else:
                kind = status >> 4
                if kind == 9 and data[i + 1]:
                    held.setdefault(data[i], []).append(tick)
                elif kind in (8, 9) and held.get(data[i]):
                    on = held[data[i]].pop(0)
                    notes.append((Fraction(on, division), data[i], Fraction(tick - on, division)))
                i += 1 if kind in (12, 13) else 2
        at = end
    return notes


def main(ours, other):
    notes, graces, bars = musicxml(ours)
    theirs = midi(other) if other.endswith((".mid", ".midi")) else musicxml(other)[0]
    a, b = Counter((t, p) for t, p, _ in notes), Counter((t, p) for t, p, _ in theirs)

    def where(t):
        s, n = max(x for x in bars if x[0] <= t)
        return f"bar {n}, eighth {float((t - s) * 2) + 1:g}"
    missing, extra = sorted((b - a).elements()), sorted((a - b).elements())
    print(f"{len(notes)} notes and {len(graces)} graces against {len(theirs)}: {len(missing)} only in {other}, {len(extra)} only in {ours}")
    for name, items in (("only there", missing), ("only here", extra)):
        for t, p in items[:40]:
            print(f"  {name}: {where(t)}, MIDI pitch {p}")
    return 1 if missing or extra else 0


sys.exit(main(*sys.argv[1:]))
