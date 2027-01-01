// The score: Verovio's drawing, and over it the playhead, the verdicts and the notes that are being played.
import {studio, type Judgements, type Score, type Timeline} from './bridge';
import {bottomLine, height, Mode, spellings, Verdict, type Spelling} from './music';
import {Tips} from './tips';

const svgNamespace = 'http://www.w3.org/2000/svg';
const space = 180;          // between two lines of a staff, in units of the drawing
const headWidth = 212;
const holdTime = 350;       // milliseconds that a finger stays before it chooses bars

interface Bar { left: number; right: number; system: number; ticks: number[]; xs: number[] }
interface System { top: number; bottom: number; left: number; right: number; staves: number[] }   // staves: y of each bottom line

const numbersOf = (path: Element) => (path.getAttribute('d') ?? '').match(/-?\d+(\.\d+)?/g)?.map(Number) ?? [];
const translation = (element: Element | null) => (element?.getAttribute('transform') ?? '').match(/translate\((-?[\d.]+),\s*(-?[\d.]+)\)/)?.slice(1).map(Number) ?? [0, 0];
const element = <K extends keyof SVGElementTagNameMap>(name: K, attributes: Record<string, string | number>) => {
    const node = document.createElementNS(svgNamespace, name);
    for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, String(value));
    return node;
};

export class ScoreSheet {
    onSeek: (tick: number) => void = () => {};
    onSelect: (first: number, last: number) => void = () => {};
    french = true;                        // the names of the notes in the explanations

    private readonly tips: Tips;
    private readonly sheet = document.createElement('div');
    private readonly head = document.createElement('div');
    private overlay: SVGSVGElement | null = null;
    private readonly layers = {shade: element('g', {class: 'shade'}), marks: element('g', {class: 'marks'}), live: element('g', {class: 'live'}), veil: element('g', {class: 'veil'})};
    private score: Score | null = null;
    private line: Timeline | null = null;
    private spell: (pitch: number) => Spelling = () => ({step: 0, alter: 0, octave: 4});
    private bars: Bar[] = [];
    private systems: System[] = [];
    private notes: (Element | null)[] = [];
    private scale = 1;
    private margin = [0, 0];
    private continuous = false;
    private visit = -1;
    private system = -1;
    private follow = true;
    private byHeart = false;
    private lit = new Set<Element>();
    private readonly held = new Map<number, {verdict: number}>();
    private weak: {bar: number; rate: number}[] = [];
    private dragFrom = -1;
    private cursorAt = {x: 0, system: 0};
    private eventMarks = new Map<number, SVGElement[]>();   // by bar
    private judgedIn = new Map<number, number>();           // for each bar, the visit its verdicts come from

    constructor(private readonly view: HTMLElement) {
        this.sheet.className = 'sheet';
        this.head.className = 'playhead';
        view.append(this.sheet);
        this.tips = new Tips(this.sheet, view, () => this.score && {score: this.score, french: this.french});
        view.addEventListener('wheel', () => { this.follow = false; }, {passive: true});
        // A mouse chooses bars by dragging. A finger scrolls: when it stays in place first, it gets the explanation of the sign
        // under it, or chooses the bar where there is none; dragging from there chooses bars in both cases.
        let waiting = 0, start: PointerEvent | null = null, explaining = false;
        const moved = (e: PointerEvent) => start ? Math.hypot(e.clientX - start.clientX, e.clientY - start.clientY) : 0;
        const forget = () => { clearTimeout(waiting); this.dragFrom = -1; start = null; explaining = false; };
        this.sheet.addEventListener('pointerdown', (e) => {
            forget();
            start = e;
            if (e.pointerType === 'mouse') this.dragFrom = this.barAt(e);
            else waiting = window.setTimeout(() => {
                this.dragFrom = this.barAt(e);
                explaining = this.tips.show(e.clientX, e.clientY, true);
                if (!explaining && this.dragFrom >= 0) this.shade(this.dragFrom, this.dragFrom);
            }, holdTime);
        });
        this.sheet.addEventListener('pointermove', (e) => {
            if (this.dragFrom < 0) { if (moved(e) > 8) clearTimeout(waiting); return; }
            if (explaining) {
                if (moved(e) <= 12) return;
                explaining = false;
                this.tips.hide();
            }
            if (e.buttons) this.shade(this.dragFrom, this.barAt(e));
        });
        this.sheet.addEventListener('touchmove', (e) => { if (this.dragFrom >= 0) e.preventDefault(); else this.follow = false; }, {passive: false});
        this.sheet.addEventListener('contextmenu', (e) => { if (this.dragFrom >= 0 || explaining) e.preventDefault(); });
        this.sheet.addEventListener('pointercancel', () => { forget(); this.shadeSelection(); });
        this.sheet.addEventListener('pointerup', (e) => {
            if (explaining) return forget();      // the bubble stays until the next touch
            const held = this.dragFrom >= 0 && e.pointerType !== 'mouse', to = this.barAt(e), from = this.dragFrom >= 0 ? this.dragFrom : start ? to : -1;
            forget();
            if (from < 0 || to < 0) return;
            if (from !== to || held) this.onSelect(Math.min(from, to), Math.max(from, to));
            else this.seekTo(to, this.unitsOf(e)[0]);
        });
    }

    async engrave(score: Score, zoom: number, continuous: boolean) {
        const svg = await studio.engrave(Math.max(300, this.view.clientWidth - (this.view.clientWidth < 700 ? 8 : 48)), zoom, continuous);
        if (svg === undefined) return;
        if (this.score?.id !== score.id || this.score !== score) this.spell = spellings(score);
        this.score = score;
        this.continuous = continuous;
        this.tips.hide();
        this.sheet.innerHTML = svg;   // made by our own C++ from the file; the policy of the page runs no script from it
        this.read();
        this.view.classList.toggle('continuous', continuous);
        this.visit = this.system = -1;
        this.eventMarks.clear();
        this.judgedIn.clear();
        this.lit.clear();
        for (const layer of Object.values(this.layers)) layer.replaceChildren();
        this.shadeSelection();
        this.view.scrollTo(0, 0);
    }

    setTimeline(line: Timeline) {
        this.line = line;
        this.clear();
        this.shadeSelection();
        this.visit = -1;
        this.system = -1;
        this.follow = true;
    }
    setWeakBars(weak: {bar: number; rate: number}[]) { this.weak = weak; this.shadeSelection(); }
    setByHeart(on: boolean) { this.byHeart = on; this.drawVeil(); }
    resume() { this.follow = true; this.system = -1; }

    /// Forgets the verdicts of the last run.
    clear() {
        for (const note of this.notes) note?.classList.remove('ok', 'early', 'late', 'missed', 'sounding');
        this.eventMarks.clear();
        this.judgedIn.clear();
        this.layers.marks.replaceChildren();
        this.lit.clear();
    }

    /// Moves the playhead; `position` is in ticks of the timeline.
    move(position: number) {
        const line = this.line;
        if (!line || !this.bars.length || !line.visitAt.length) return;
        let v = Math.max(0, this.visit);
        while (v > 0 && line.visitAt[v] > position) --v;
        while (v + 1 < line.visitAt.length && line.visitAt[v + 1] <= position) ++v;
        const bar = line.visitBar[v], box = this.bars[bar];
        if (!box) return;
        const tick = Math.max(0, Math.min(position - line.visitAt[v], line.visitLength[v]));
        const x = this.xAt(box, tick), system = this.systems[box.system];
        if (v !== this.visit) {
            this.enter(bar, v);
            this.visit = v;
        }
        this.cursorAt = {x, system: box.system};
        const px = (x + this.margin[0]) * this.scale, top = (system.top - 260 + this.margin[1]) * this.scale;
        this.head.style.transform = `translate(${px}px, ${top}px)`;
        this.head.style.height = `${(system.bottom - system.top + 520) * this.scale}px`;
        if (this.follow) this.scroll(px, box.system);
        if (this.byHeart) this.drawVeil();
        if (this.held.size) this.drawLive();
    }

    /// Colours the printed notes that sound now, and those that are awaited.
    light(events: Iterable<number>, awaited: Iterable<number>) {
        const line = this.line;
        if (!line) return;
        const wanted = new Map<Element, string>();
        for (const e of events) { const n = this.notes[line.note[e]]; if (n) wanted.set(n, 'sounding'); }
        for (const e of awaited) { const n = this.notes[line.note[e]]; if (n) wanted.set(n, 'awaited'); }
        for (const n of this.lit) if (!wanted.has(n)) n.classList.remove('sounding', 'awaited');
        for (const [n, name] of wanted) if (!n.classList.contains(name)) { n.classList.remove('sounding', 'awaited'); n.classList.add(name); }
        this.lit = new Set(wanted.keys());
    }

    judge(judgements: Judgements, mode: number) {
        const line = this.line;
        if (!line) return;
        for (let i = 0; i < judgements.verdict.length; ++i) {
            const verdict = judgements.verdict[i], event = judgements.event[i];
            if (event >= 0) {
                const index = line.note[event], note = this.notes[index];
                if (!note) continue;
                this.enter(line.bar[event], this.visitAt(line.at[event]));
                const late = mode === Mode.rhythm ? verdict : verdict === Verdict.missed ? verdict : Verdict.onTime;
                note.classList.remove('sounding', 'awaited');
                note.classList.add(late === Verdict.missed ? 'missed' : 'ok');
                const [x, y] = this.headOf(index);
                if (late === Verdict.missed) this.mark(line.bar[event], element('ellipse', {class: 'ring', cx: x + headWidth / 2, cy: y, rx: 210, ry: 175}));
                else if (late === Verdict.early || late === Verdict.late) {
                    const d = late === Verdict.early ? -1 : 1, cx = x + headWidth / 2 + d * 250;   // an arrow on the side where the note fell
                    this.mark(line.bar[event], element('path', {class: 'timing', d: `M${cx + d * 110} ${y} l${-d * 130} -85 l0 170 z`}));
                }
            } else {
                // Where it was played: the page may not have drawn the playhead for a while.
                const at = judgements.at[i], v = this.visitAt(at), box = this.bars[line.visitBar[v]];
                this.enter(judgements.bar[i], v);
                this.mark(judgements.bar[i], this.drawPlayed(judgements.pitch[i], 'wrong', {x: this.xAt(box, at - line.visitAt[v]), system: box.system}));
            }
        }
    }

    /// A key of the learner goes down or up: it is written at the playhead while it is held.
    hold(pitch: number, down: boolean) {
        if (down) this.held.set(pitch, {verdict: -1});
        else this.held.delete(pitch);
        this.drawLive();
    }
    holdVerdict(pitch: number, verdict: number) {
        const held = this.held.get(pitch);
        if (held) { held.verdict = verdict; this.drawLive(); }
    }

    // ----- the drawing ----------------------------------------------------------------------------------------------------

    private read() {
        const score = this.score!, svg = this.sheet.querySelector('svg')!, inner = svg.querySelector('.definition-scale')!;
        const width = parseFloat(svg.getAttribute('width') ?? '0'), box = (inner.getAttribute('viewBox') ?? '0 0 1 1').split(/\s+/).map(Number);
        this.scale = width / box[2];
        this.margin = translation(svg.querySelector('.page-margin'));
        this.notes = score.noteId.map((id) => svg.getElementById(id));
        this.notes.forEach((note, i) => note?.classList.add(score.noteHand[i] === 0 ? 'right' : 'left'));
        this.systems = [];
        this.bars = [];
        svg.querySelectorAll('.system').forEach((system, s) => {
            const measures = [...system.querySelectorAll('.measure')], place: System = {top: 0, bottom: 0, left: Infinity, right: 0, staves: []};
            measures.forEach((measure) => {
                const staves = [...measure.querySelectorAll(':scope > .staff')].map((staff) => [...staff.children].filter((c) => c.tagName === 'path').map(numbersOf));
                const [left, top, barRight] = staves[0][0];
                place.left = Math.min(place.left, left);
                place.right = Math.max(place.right, barRight);
                place.top = top;
                place.staves = staves.map((lines) => lines[lines.length - 1][1]);
                place.bottom = place.staves[place.staves.length - 1];
                this.bars.push({left, right: barRight, system: s, ticks: [], xs: []});
            });
            this.systems.push(place);
        });
        // Where each moment of a bar is: the leftmost head of the notes that start there.
        const at = this.bars.map(() => new Map<number, number>());
        score.noteId.forEach((_, i) => {
            const bar = score.noteBar[i], tick = score.noteOnset[i] - score.barStart[bar], x = this.headOf(i)[0];
            if (x && at[bar]) at[bar].set(tick, Math.min(x, at[bar].get(tick) ?? Infinity));
        });
        this.bars.forEach((bar, b) => {
            const moments = [...at[b]].sort((p, q) => p[0] - q[0]);
            if (!moments.length || moments[0][0] > 0) moments.unshift([0, bar.left + 200]);
            moments.push([score.barLength[b], bar.right]);
            bar.ticks = moments.map((m) => m[0]);
            bar.xs = moments.map((m) => m[1]);
        });
        this.overlay = element('svg', {class: 'overlay', width: svg.getAttribute('width')!, height: svg.getAttribute('height')!, viewBox: inner.getAttribute('viewBox')!});
        const group = element('g', {transform: `translate(${this.margin.join(',')})`});
        group.append(this.layers.shade, this.layers.marks, this.layers.live, this.layers.veil);
        this.overlay.append(group);
        this.sheet.append(this.overlay, this.head);
    }

    private headOf(index: number) { return translation(this.notes[index]?.querySelector('.notehead use') ?? null); }

    private xAt(bar: Bar, tick: number) {
        let i = 0;
        while (i + 2 < bar.ticks.length && bar.ticks[i + 1] <= tick) ++i;
        const span = bar.ticks[i + 1] - bar.ticks[i] || 1;
        return bar.xs[i] + (bar.xs[i + 1] - bar.xs[i]) * Math.min(1, (tick - bar.ticks[i]) / span) + headWidth / 2;
    }

    private scroll(px: number, system: number) {
        if (this.continuous) { this.view.scrollLeft = px - this.view.clientWidth * .3; return; }
        if (system === this.system) return;
        const jump = this.system < 0;
        this.system = system;
        const s = this.systems[system], top = system === 0 ? 0 : (s.top + this.margin[1] - 1000) * this.scale;   // with the marks above it
        this.view.scrollTo({top, behavior: jump || matchMedia('(prefers-reduced-motion: reduce)').matches ? 'instant' : 'smooth'});
    }

    private mark(bar: number, node: SVGElement) {
        this.layers.marks.append(node);
        this.eventMarks.set(bar, [...this.eventMarks.get(bar) ?? [], node]);
    }
    private visitAt(tick: number) {
        const line = this.line!;
        let v = 0;
        while (v + 1 < line.visitAt.length && line.visitAt[v + 1] <= tick) ++v;
        return v;
    }
    /// The second time through a repeat, the verdicts of the first one go.
    private enter(bar: number, visit: number) {
        const before = this.judgedIn.get(bar);
        if (before !== undefined && before !== visit) this.wipe(bar);
        this.judgedIn.set(bar, visit);
    }
    private wipe(bar: number) {
        for (const node of this.eventMarks.get(bar) ?? []) node.remove();
        this.eventMarks.delete(bar);
        this.score!.noteId.forEach((_, i) => { if (this.score!.noteBar[i] === bar) this.notes[i]?.classList.remove('ok', 'missed'); });
    }

    /// A note that is not printed, at its height by the playhead: a cross when it is wrong, a head otherwise.
    private drawPlayed(pitch: number, kind: 'wrong' | 'free', place = this.cursorAt): SVGElement {
        const score = this.score!, spelling = this.spell(pitch), {x, system} = place, staves = this.systems[system]?.staves ?? [0];
        const tick = this.scoreTick(), steps = height(spelling);
        // The staff where it needs the fewest ledger lines, under the clefs of this moment.
        const places = staves.map((bottom, staff) => {
            let base = staff === 0 ? bottomLine(71, 2, 0) : bottomLine(70, 4, 0);
            for (let c = 0; c < score.clefAt.length; ++c)
                if (score.clefStaff[c] === staff && score.clefAt[c] <= tick) base = bottomLine(score.clefSign[c], score.clefLine[c], score.clefOctave[c]);
            const above = steps - base;
            return {y: bottom - above * space / 2, above, away: Math.max(0, -above, above - 8)};
        }).sort((a, b) => a.away - b.away);
        const {y, above} = places[0], group = element('g', {class: `played ${kind}`});
        const ledger = (level: number) => group.append(element('path', {class: 'ledger', d: `M${x - 190} ${y + (above - level) * space / 2} h380`}));
        for (let level = 10; level <= above; level += 2) ledger(level);
        for (let level = -2; level >= above; level -= 2) ledger(level);
        if (kind === 'wrong') group.append(element('path', {class: 'cross', d: `M${x - 85} ${y - 80} l170 160 m0 -160 l-170 160`}));
        else group.append(element('ellipse', {cx: x, cy: y, rx: 118, ry: 84, transform: `rotate(-20 ${x} ${y})`}));
        if (spelling.alter) {
            const sign = element('text', {x: x - 330, y: y + 110});
            sign.textContent = spelling.alter > 0 ? '♯' : '♭';
            group.append(sign);
        }
        return group;
    }

    private drawLive() {
        if (!this.score || !this.bars.length) return;
        // A right note already shows on the printed head.
        this.layers.live.replaceChildren(...[...this.held].filter(([, h]) => h.verdict < 0 || h.verdict === Verdict.wrong).map(([pitch, h]) => this.drawPlayed(pitch, h.verdict < 0 ? 'free' : 'wrong')));
    }

    private scoreTick() {
        const line = this.line, score = this.score!;
        return line && this.visit >= 0 ? score.barStart[line.visitBar[this.visit]] : 0;
    }

    private rectangle(name: string, bar: Bar, attributes: Record<string, string | number> = {}) {
        const s = this.systems[bar.system];
        return element('rect', {class: name, x: bar.left, y: s.top - 640, width: bar.right - bar.left, height: s.bottom - s.top + 1020, ...attributes});
    }
    private shadeSelection() {
        const line = this.line;
        if (!line?.visitBar.length) return;
        const bars = Array.from(line.visitBar);
        this.shade(Math.min(...bars), Math.max(...bars));
    }
    private shade(first: number, last: number) {
        if (first > last) [first, last] = [last, first];
        const nodes: SVGElement[] = [];
        this.bars.forEach((bar, b) => { if (b < first || b > last) nodes.push(this.rectangle('outside', bar)); });
        for (const {bar, rate} of this.weak)
            if (this.bars[bar]) nodes.push(element('rect', {class: 'weak', x: this.bars[bar].left + 30, width: this.bars[bar].right - this.bars[bar].left - 60,
                y: this.systems[this.bars[bar].system].bottom + 420, height: 60, rx: 30, 'fill-opacity': Math.min(1, .25 + rate * 1.5)}));
        this.layers.shade.replaceChildren(...nodes);
    }
    private drawVeil() {
        const nodes: SVGElement[] = [];
        const s = this.systems[this.cursorAt.system];
        if (this.byHeart && s) {        // the awaited note and all that follows
            const from = this.cursorAt.x - 130, below = s.bottom + 900;
            nodes.push(element('rect', {x: from, y: s.top - 640, width: s.right - from + 200, height: below - s.top + 640}));
            nodes.push(element('rect', {x: -1000, y: below, width: s.right + 2000, height: 1e6}));
        }
        this.layers.veil.replaceChildren(...nodes);
    }

    // ----- pointing -------------------------------------------------------------------------------------------------------

    private unitsOf(e: PointerEvent) {
        const box = this.sheet.getBoundingClientRect();
        return [(e.clientX - box.left) / this.scale - this.margin[0], (e.clientY - box.top) / this.scale - this.margin[1]];
    }
    private barAt(e: PointerEvent) {
        const [x, y] = this.unitsOf(e);
        const system = this.systems.findIndex((s, i) => y < (i + 1 < this.systems.length ? (s.bottom + this.systems[i + 1].top) / 2 : Infinity));
        return this.bars.findIndex((b, i) => b.system === system && (x < b.right || this.bars[i + 1]?.system !== system));
    }
    private seekTo(bar: number, x: number) {
        const line = this.line, box = this.bars[bar];
        if (!line || !box) return;
        let moment = 0;
        for (let i = 0; i + 1 < box.ticks.length; ++i) if (Math.abs(box.xs[i] + headWidth / 2 - x) < Math.abs(box.xs[moment] + headWidth / 2 - x)) moment = i;
        // Of the times this bar is played, the next one after the playhead.
        const visits = Array.from(line.visitBar, (b, v) => b === bar ? v : -1).filter((v) => v >= 0);
        const visit = visits.find((v) => v >= this.visit) ?? visits[0];
        if (visit === undefined) return;
        this.resume();
        this.onSeek(line.visitAt[visit] + box.ticks[moment]);
    }
}
