#!/usr/bin/env python3
"""Converts the Mutopia edition of Für Elise (LilyPond) to MusicXML.

It reads the subset of LilyPond that this file uses (absolute pitches, one voice per staff, volta repeats with
alternatives, tuplets, graces, ottavas, manual beams, slurs, a pedal context), not LilyPond in general, and stops on
anything it does not know. tools/check_score.py compares the result with the MIDI file LilyPond made of the same source.

    python3 -I tools/ly2musicxml.py assets/sources/fur_Elise_WoO59.ly assets/scores/fur-elise.musicxml
"""
import re
import sys
from fractions import Fraction
from xml.sax.saxutils import escape

DIV = 48                          # ticks per quarter note
BAR = 72                          # 3/8
STEPS = "CDEFGAB"
SEMI = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
TYPES = {1: "whole", 2: "half", 4: "quarter", 8: "eighth", 16: "16th", 32: "32nd"}
# Where the parts of the rondo start, as bars counted in printed order (the upbeat is 0, the second endings count).
PARTS = {0: "A", 25: "B", 40: "A′", 61: "C", 84: "A″"}

TOKEN = re.compile(r"""\s+|%[^\n]*|(?P<str>\#?"[^"]*")|(?P<cmd>\\[A-Za-z]+)|(?P<scm>\#'?\([^()]*(?:\([^()]*\))?[^()]*\)|\#'?[-\w.\#]+)
    |(?P<note>[a-g](?:isis|eses|is|es|s)?[',]*!?\d*\.*(?![a-z])|[rsR]\d*\.*(?![a-z]))|(?P<chordend>>[\d]*\.*)|(?P<sym><<|[{}<\[\]()=]|[\^_-])
    |(?P<num>\d+(?:/\d+)?)|(?P<word>[A-Za-z.]+)""", re.X)


def tokens(text):
    at, out = 0, []
    while at < len(text):
        m = TOKEN.match(text, at)
        if not m:
            raise SystemExit(f"unknown text: {text[at:at + 40]!r}")
        if m.lastgroup:
            out.append((m.lastgroup, m.group()))
        at = m.end()
    return out


def block(text, start):
    """The text between the brace at or after `start` and its match."""
    begin = text.index("{", start)
    depth = 0
    for i in range(begin, len(text)):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0:
            return text[begin + 1:i]
    raise SystemExit("unbalanced braces")


class Item:
    """A note, a chord or a rest."""

    def __init__(self, kind, pitches, base, dots, scale):
        self.kind, self.pitches, self.base, self.dots = kind, pitches, base, dots
        whole = Fraction(DIV * 4, base) * (2 - Fraction(1, 2 ** dots)) * scale
        assert whole.denominator == 1, "a duration that is not a whole number of ticks"
        self.ticks, self.tuplet = int(whole), scale != 1
        self.grace = False
        self.before, self.marks = [], set()   # directions placed before it; slur, beam, tuplet marks
        self.beams = []


def pitch(text):
    m = re.fullmatch(r"([a-g])(is|es|s)?([',]*)(!?)", text)
    step, alter = m[1].upper(), {"is": 1, "es": -1, "s": -1, None: 0}[m[2]]
    return step, alter, 3 + m[3].count("'") - m[3].count(","), bool(m[4])


def parse(text):
    """A staff as a flat list: Items and structure marks ("volta", n), ("repeat",), ("endrepeat",), ("ending", n)..."""
    toks, out, i = tokens(text), [], 0
    base, dots, scale, grace = 4, 0, Fraction(1), False
    stack, pending, chord = [], [], None
    expect = None                      # what the next opening brace opens

    def add(kind, pitches, dur):
        nonlocal base, dots, pending
        if dur:
            m = re.fullmatch(r"(\d+)(\.*)", dur)
            base, dots = int(m[1]), len(m[2])
        item = Item(kind, pitches, base, dots, Fraction(1) if grace else scale)
        item.grace = grace
        item.before, pending = pending, []
        out.append(item)

    while i < len(toks):
        kind, t = toks[i]
        i += 1
        if chord is not None and kind == "note":
            chord.append(pitch(re.sub(r"[\d.]+$", "", t)))
        elif kind == "note" and t[0] in "rsR":
            add("rest" if t[0] != "s" else "space", [], t[1:])
            out[-1].full = t[0] == "R"
        elif kind == "note":
            m = re.fullmatch(r"([a-g][a-z]*[',]*!?)(\d*\.*)", t)
            add("note", [pitch(m[1])], m[2])
        elif t == "<":
            chord = []
        elif kind == "chordend":
            pitches, chord = chord, None
            add("note", pitches, t[1:])
        elif t in "[]()":
            last = next(x for x in reversed(out) if isinstance(x, Item))
            last.marks.add(t)
        elif t == "{":
            stack.append(expect or "group")
            if expect == "tuplet":
                out.append(("tuplets",))
            elif expect == "alternative":
                out.append(("alternatives",))
            elif stack[:-1] and stack[-2] == "alternative":
                stack[-1] = "ending"
                out.append(("ending",))
            expect = None
        elif t == "}":
            what = stack.pop()
            if what == "tuplet":
                scale = Fraction(1)
                out.append(("endtuplets",))
            elif what == "grace":
                grace = False
                base, dots = saved
            elif what in ("repeat", "ending", "alternative"):
                out.append(("end" + what,))
        elif t == "\\repeat":
            kind2, count = toks[i][1], int(toks[i + 1][1])
            i += 2
            if kind2 == "unfold":      # only `{ s4. }` is unfolded in this file
                assert [x[1] for x in toks[i:i + 3]] == ["{", "s4.", "}"], "unfold"
                i += 3
                for _ in range(count):
                    add("space", [], "4.")
            else:
                expect = "repeat"
                out.append(("repeat",))
        elif t == "\\alternative":
            expect = "alternative"
        elif t == "\\tuplet":
            up, down = map(int, toks[i][1].split("/"))
            i += 1
            scale, expect = Fraction(down, up), "tuplet"
        elif t in ("\\grace", "\\appoggiatura"):
            saved, grace = (base, dots), True
            if toks[i][1] == "{":
                expect = "grace"
            else:
                m = re.fullmatch(r"([a-g][a-z]*[',]*!?)(\d*\.*)", toks[i][1])
                i += 1
                add("note", [pitch(m[1])], m[2])
                grace, (base, dots) = False, saved
        elif t == "\\clef":
            pending.append(("clef", toks[i][1]))
            i += 1
        elif t == "\\ottava":
            pending.append(("ottava", int(toks[i][1][1:])))
            i += 1
        elif t == "\\pp":
            last = next(x for x in reversed(out) if isinstance(x, Item))
            last.before.append(("dynamic", "pp"))
        elif t in ("\\sustainOn", "\\sustainOff"):
            last = next(x for x in reversed(out) if isinstance(x, Item))
            last.marks.add(t[1:])
        elif t in ("\\key", "\\time", "\\partial", "\\tempo", "\\bar", "\\set", "\\override", "\\tupletSpan", "\\markup"):
            # Layout, or what the caller already knows (3/8, A minor, an upbeat of an eighth).
            skip = {"\\key": 2, "\\time": 1, "\\partial": 1, "\\bar": 1, "\\tupletSpan": 1}.get(t)
            if skip is None:
                skip = 0
                if t == "\\tempo":
                    skip = 3               # 4 = 72
                elif t == "\\markup":      # \markup { \bold "Poco moto." } or \markup {8}
                    while toks[i + skip][1] != "}":
                        skip += 1
                    skip += 1
                else:                      # \set A.b = value, \override A.b = value
                    while toks[i + skip][1] != "=":
                        skip += 1
                    skip += 1
                    if toks[i + skip][1] != "\\markup":
                        skip += 1
            i += skip
        elif t in ("\\hideTupletNumber", "\\posDynTxt", "\\posPedal", "_", "^", "-"):
            pass
        else:
            raise SystemExit(f"unknown token {t!r}")
    return out


class Bar:
    def __init__(self):
        self.items, self.ticks, self.start, self.stop, self.ending = [], 0, False, False, None
        self.last_ending = False


def bars(events):
    """Cuts a staff in bars: the upbeat, 3/8, and a cut wherever a repeat or an ending starts or stops."""
    out, bar, full = [], Bar(), DIV // 2
    ending = 0

    def close():
        nonlocal bar, full
        if bar.ticks:
            out.append(bar)
            bar = Bar()
            full = BAR

    tuplet = 0
    first_repeat = True
    for e in events:
        if isinstance(e, Item):
            if tuplet and e.kind == "note":
                e.marks.add("tuplet-start" if tuplet % 3 == 1 else "tuplet-stop" if tuplet % 3 == 0 else "")
                e.number = tuplet <= 9
                tuplet += 1
            bar.items.append(e)
            bar.ticks += 0 if e.grace else e.ticks
            assert bar.ticks <= full, f"bar {len(out)} overflows"
            if bar.ticks == full:
                close()
            continue
        what = e[0]
        if what == "tuplets":
            tuplet = 1
        elif what == "endtuplets":
            tuplet = 0
        elif what == "repeat":
            close()
            bar.start = not first_repeat   # the first one starts the piece: no bar line is printed
            first_repeat = False
            ending = 0
        elif what == "ending":
            close()
            ending += 1
            bar.ending = ending
        elif what == "endending":
            close()
            out[-1].last_ending = True
            out[-1].stop = ending == 1
        elif what in ("alternatives", "endalternative", "endrepeat"):
            close()
    close()
    return out


def beam(bar):
    """LilyPond beams a whole 3/8 bar, stopped by the rests; a manual beam wins."""
    groups, group, manual = [], [], False

    def end():
        nonlocal group, manual
        if len(group) > 1:
            groups.append(group)
        group, manual = [], False

    notes = bar.items
    for i, n in enumerate(notes):
        if n.kind != "note" or n.base < 8:
            end()
            continue
        if n.grace != (group[-1].grace if group else n.grace) or "[" in n.marks:
            end()
        elif n.tuplet and "tuplet-start" in n.marks and not manual:
            end()
        group.append(n)
        manual = manual or "[" in n.marks
        if "]" in n.marks:
            end()
    end()
    flags = {8: 1, 16: 2, 32: 3}
    for g in groups:
        for i, n in enumerate(g):
            for level in range(1, flags[n.base] + 1):
                left = i > 0 and flags[g[i - 1].base] >= level
                right = i + 1 < len(g) and flags[g[i + 1].base] >= level
                n.beams.append("continue" if left and right else "end" if left else "begin" if right
                               else "backward hook" if i else "forward hook")


def write(staves, pedal, out):
    x = out.append
    x('<?xml version="1.0" encoding="UTF-8"?>')
    x('<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">')
    x('<!-- Written by tools/ly2musicxml.py from assets/sources/fur_Elise_WoO59.ly: do not edit. -->')
    x('<score-partwise version="4.0">')
    x(' <work><work-number>WoO 59</work-number><work-title>Für Elise</work-title></work>')
    x(' <identification>')
    x('  <creator type="composer">Ludwig van Beethoven</creator>')
    x('  <rights>Public Domain</rights>')
    x('  <encoding><software>tools/ly2musicxml.py</software></encoding>')
    x('  <source>Mutopia-2015/08/18-931, typeset by Stelios Samelis from Breitkopf &amp; Härtel, 1888</source>')
    x(' </identification>')
    x(' <part-list><score-part id="P1"><part-name>Piano</part-name></score-part></part-list>')
    x(' <part id="P1">')
    number, serial = 0, 0
    for b in range(len(staves[0])):
        ref = staves[0][b]
        assert all(s[b].ticks == ref.ticks for s in staves), f"the staves disagree on bar {b}"
        second = ref.ending is not None and ref.ending > 1
        name = f"{number - 1}bis" if second else str(number)
        attrs = ' implicit="yes"' if b == 0 or second else ""
        x(f'  <measure number="{name}"{attrs}>')
        if ref.start:
            x('   <barline location="left"><bar-style>heavy-light</bar-style><repeat direction="forward"/></barline>')
        if ref.ending:
            x(f'   <barline location="left"><ending number="{ref.ending}" type="start"/></barline>')
        if b == 0:
            x(f'   <attributes><divisions>{DIV}</divisions><key><fifths>0</fifths><mode>minor</mode></key>'
              '<time><beats>3</beats><beat-type>8</beat-type></time><staves>2</staves>'
              '<clef number="1"><sign>G</sign><line>2</line></clef><clef number="2"><sign>F</sign><line>4</line></clef></attributes>')
            x('   <direction placement="above"><direction-type><words font-weight="bold">Poco moto</words></direction-type>'
              '<staff>1</staff><sound tempo="72"/></direction>')
        if b in PARTS:
            x(f'   <direction placement="above"><direction-type><rehearsal>{PARTS[b]}</rehearsal></direction-type><staff>1</staff></direction>')
        for s, staff in enumerate(staves, 1):
            if s == 2:
                x(f'   <backup><duration>{ref.ticks}</duration></backup>')
            shown = {}                               # accidental in force: (step, octave) -> alter
            for n in staff[b].items:
                for what, value in n.before:
                    if what == "clef" and b > 0:
                        sign, line = {"treble": ("G", 2), "bass": ("F", 4)}[value]
                        x(f'   <attributes><clef number="{s}"><sign>{sign}</sign><line>{line}</line></clef></attributes>')
                    elif what == "dynamic":
                        x(f'   <direction placement="below"><direction-type><dynamics><{value}/></dynamics></direction-type><staff>{s}</staff></direction>')
                    elif what == "ottava":
                        x('   <direction placement="above"><direction-type><octave-shift type="'
                          + ("down" if value else "stop") + f'" size="8"/></direction-type><staff>{s}</staff></direction>')
                voice = f"<voice>{1 if s == 1 else 5}</voice>"
                if n.kind == "rest":
                    rest = '<rest measure="yes"/>' if getattr(n, "full", False) else "<rest/>"
                    kind = "" if getattr(n, "full", False) else f"<type>{TYPES[n.base]}</type>" + "<dot/>" * n.dots
                    x(f'   <note>{rest}<duration>{n.ticks}</duration>{voice}{kind}<staff>{s}</staff></note>')
                    continue
                for k, (step, alter, octave, forced) in enumerate(sorted(n.pitches, key=lambda p: (p[2], STEPS.index(p[0])))):
                    serial += 1
                    p = [f'   <note id="n{serial}">']
                    p.append("<grace/>" if n.grace else "")
                    p.append("<chord/>" if k else "")
                    p.append(f"<pitch><step>{step}</step>" + (f"<alter>{alter}</alter>" if alter else "") + f"<octave>{octave}</octave></pitch>")
                    p.append("" if n.grace else f"<duration>{n.ticks}</duration>")
                    p.append(voice + f"<type>{TYPES[n.base]}</type>" + "<dot/>" * n.dots)
                    if shown.get((step, octave), 0) != alter or forced:
                        p.append("<accidental>" + {0: "natural", 1: "sharp", -1: "flat"}[alter] + "</accidental>")
                    shown[(step, octave)] = alter
                    if n.tuplet:
                        p.append("<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>")
                    p.append(f"<staff>{s}</staff>")
                    if k == 0:
                        p += [f'<beam number="{lv}">{v}</beam>' for lv, v in enumerate(n.beams, 1)]
                        marks = ""
                        if "tuplet-start" in n.marks:
                            marks += '<tuplet type="start" bracket="no"' + ("" if n.number else ' show-number="none"') + "/>"
                        if "tuplet-stop" in n.marks:
                            marks += '<tuplet type="stop"/>'
                        if ")" in n.marks:
                            marks += '<slur type="stop" number="' + str(s) + '"/>'
                        if "(" in n.marks:
                            marks += '<slur type="start" number="' + str(s) + '"/>'
                        if marks:
                            p.append(f"<notations>{marks}</notations>")
                    p.append("</note>")
                    x("".join(p))
        at = 0
        x(f'   <backup><duration>{ref.ticks}</duration></backup>')
        for n in pedal[b].items:
            for mark, kind in (("sustainOff", "stop"), ("sustainOn", "start")):
                if mark in n.marks:
                    x(f'   <direction placement="below"><direction-type><pedal type="{kind}" line="no" sign="yes"/></direction-type><staff>2</staff></direction>')
            x(f'   <forward><duration>{n.ticks}</duration></forward>')
            at += n.ticks
        assert at == ref.ticks
        if ref.last_ending:
            kind = "stop" if ref.stop else "discontinue"
            repeat = "<bar-style>light-heavy</bar-style>" if ref.stop else ""
            back = '<repeat direction="backward"/>' if ref.stop else ""
            x(f'   <barline location="right">{repeat}<ending number="{ref.ending}" type="{kind}"/>{back}</barline>')
        elif b == len(staves[0]) - 1:
            x('   <barline location="right"><bar-style>light-heavy</bar-style></barline>')
        x('  </measure>')
        number += 0 if second else 1
    x(' </part>')
    x('</score-partwise>')


def main(source, target):
    text = open(source, encoding="utf-8").read()
    text = re.sub(r"%[^\n]*", "", text)
    text = re.sub(r"(\\set|\\override)\s+([\w.]+)", lambda m: m[1] + " " + m[2].replace(".", ""), text)
    staves = []
    for name in ('Staff = "up"', 'Staff = "down"', 'Dynamics = "pedalOne"'):
        staves.append(bars(parse(block(text, text.index(name)))))
    up, down, pedal = staves
    assert len(up) == len(down) == len(pedal), (len(up), len(down), len(pedal))
    for staff in (up, down):
        for b in staff:
            beam(b)
    lines = []
    write((up, down), pedal, lines)
    open(target, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print(f"{target}: {len(up)} bars, {sum(len(n.pitches) for s in (up, down) for b in s for n in b.items)} notes")


main(*sys.argv[1:])
