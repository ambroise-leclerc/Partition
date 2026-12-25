// The falling notes and the keyboard under them, so that a note always falls on its key. They are elements of the page that
// slide as a whole: a canvas drawn again at every frame stalls in the web view, and fast pieces become unreadable.
import type {Judgements, Score, Timeline} from './bridge';
import {isBlack, noteName, octaveOf, spellings, Verdict} from './music';

const seconds = 3.2;            // of music above the keyboard, at full tempo, when the notes have their shortest length
const lowestKey = 21, highestKey = 108;
const smallWidth = 700;         // under this the keyboard follows the music instead of showing all the keys of the passage
const fewest = 14;              // white keys on a small screen: two octaves

/// The place of a key among the white ones, from the lowest of a piano; for a black key, of the white one before it.
const whiteIndex = (pitch: number) => Math.floor(pitch / 12) * 7 + [0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6][pitch % 12] - 12;
const pitchOfWhite = (index: number) => Math.floor((index + 12) / 7) * 12 + [0, 2, 4, 5, 7, 9, 11][(index + 12) % 7];

const element = (kind: string, className: string, parent?: Element) => {
    const node = document.createElement(kind);
    node.className = className;
    parent?.append(node);
    return node;
};

interface Key { pitch: number; x: number; width: number; black: boolean; node: HTMLElement; label: HTMLElement; mark: HTMLElement }
/// What falls during one screen of time: it slides as one layer, and only those in sight are in the page.
interface Chunk { from: number; until: number; events: number[]; beats: number[]; visits: number[]; node: HTMLElement | null }

export interface CascadeOptions { falling: boolean; names: boolean; hints: boolean; french: boolean; full: boolean; stretch: number }

export class Cascade {
    onKey: (pitch: number, velocity: number) => void = () => {};
    options: CascadeOptions = {falling: true, names: true, hints: true, french: true, full: false, stretch: 1.4};
    awaited: number[] = [];      // events to play now

    private readonly fall: HTMLElement;
    private readonly lanes: HTMLElement;
    private readonly roll: HTMLElement;
    private readonly board: HTMLElement;
    private readonly felt: HTMLElement;
    private score: Score | null = null;
    private line: Timeline | null = null;
    private names: string[] = [];
    private keyNames: (pitch: number) => string = () => '';
    private keys: Key[] = [];
    private chunks: Chunk[] = [];
    private readonly notes = new Map<number, HTMLElement>();   // by event, those in the page
    private tempoU: number[] = [];                             // where each tempo starts, in seconds of music at full tempo
    private verdicts = new Uint8Array();
    private held = new Map<number, {who: number; verdict: number}>();
    private position = 0;
    private readonly pointers = new Map<number, number>();   // the key under each finger, -1 outside of the keyboard
    private width = 0;
    private height = 0;
    private hit = 0;                                        // the height of the fall: the line where the notes are played
    private keysChanged = true;
    private moved = true;
    private view = {from: 0, to: 52};       // the white keys on the screen, counted from the lowest of a piano
    private aim = {from: 0, to: 52};        // where a small screen is going
    private last = 0;                       // the time of the last picture

    constructor(private readonly root: HTMLElement) {
        this.fall = element('div', 'fall', root);
        this.lanes = element('div', 'lanes', this.fall);
        this.roll = element('div', 'roll', this.fall);
        this.board = element('div', 'keys', root);
        this.felt = element('div', 'felt', root);
        new ResizeObserver(() => this.resize()).observe(root);
        const press = (id: number, pitch: number) => {
            const before = this.pointers.get(id) ?? -1;
            if (pitch === before) return;
            this.pointers.set(id, pitch);
            if (before >= 0 && ![...this.pointers.values()].includes(before)) this.onKey(before, 0);
            if (pitch >= 0) this.onKey(pitch, 80);
        };
        const under = (e: PointerEvent) => { const box = root.getBoundingClientRect(); return this.keyAt(e.clientX - box.left, e.clientY - box.top); };
        root.addEventListener('pointerdown', (e) => { root.setPointerCapture(e.pointerId); press(e.pointerId, under(e)); });
        root.addEventListener('pointermove', (e) => { if (e.buttons && this.pointers.has(e.pointerId)) press(e.pointerId, under(e)); });
        for (const end of ['pointerup', 'pointercancel'] as const) root.addEventListener(end, (e) => { press(e.pointerId, -1); this.pointers.delete(e.pointerId); });
    }

    setScore(score: Score) { this.score = score; this.rename(); }
    setTimeline(line: Timeline) {
        this.line = line;
        this.tempoU = [0];
        for (let i = 1; i < line.tempoAt.length; ++i) this.tempoU.push(this.tempoU[i - 1] + (line.tempoAt[i] - line.tempoAt[i - 1]) / (line.tempoValue[i - 1] * 8));
        this.verdicts = new Uint8Array(line.at.length);
        this.rename();
        this.layout();
    }
    setOptions(options: Partial<CascadeOptions>) { Object.assign(this.options, options); this.rename(); this.layout(); }
    clear() {
        this.verdicts = new Uint8Array(this.line?.at.length ?? 0);
        for (const node of this.notes.values()) node.classList.remove('ok', 'missed');
        this.keysChanged = true;
    }
    setHints() { this.keysChanged = true; }
    judged(event: number) { return this.verdicts[event] !== 0; }

    judge(judgements: Judgements) {
        for (let i = 0; i < judgements.verdict.length; ++i) {
            const verdict = judgements.verdict[i], event = judgements.event[i], pitch = judgements.pitch[i];
            if (event >= 0) {
                this.verdicts[event] = verdict + 1;
                const node = this.notes.get(event);
                if (node) this.showVerdict(node, event);
            }
            if (verdict !== Verdict.missed) {
                this.flash(pitch, verdict !== Verdict.wrong);
                const held = this.held.get(pitch);
                if (held?.who === 0) held.verdict = verdict;
            }
        }
        this.keysChanged = true;
    }
    hold(pitch: number, velocity: number, who: number) {
        if (velocity > 0) this.held.set(pitch, {who, verdict: -1});
        else if (this.held.get(pitch)?.who === who || who === 1) this.held.delete(pitch);
        this.keysChanged = true;
    }

    /// The quarters a minute that the score asks for at this tick.
    tempoAt(tick: number) { return this.line?.tempoValue[this.tempoIndex(tick)] ?? 0; }

    draw(position: number) {
        const now = performance.now() / 1000;
        if (this.follows()) {
            if (position !== this.position) this.lookAhead();
            const left = this.aim.from - this.view.from, right = this.aim.to - this.view.to, part = 1 - Math.exp(-Math.min(.1, now - this.last) * 5);
            if (Math.abs(left) + Math.abs(right) > .02) { this.view.from += left * part; this.view.to += right * part; this.place(); }
        }
        this.last = now;
        if (this.keysChanged) this.paintKeys();
        if (position !== this.position || this.moved) {
            this.position = position;
            this.moved = false;
            if (this.options.falling) this.slide();
        }
    }

    // ----- time -----------------------------------------------------------------------------------------------------------

    private tempoIndex(tick: number) {
        const at = this.line?.tempoAt ?? [];
        let i = 0;
        while (i + 1 < at.length && at[i + 1] <= tick) ++i;
        return i;
    }
    /// The seconds of music up to this tick, at full tempo: what is high on the screen is that long away, whatever the tempo.
    private time(tick: number) {
        const line = this.line!, i = this.tempoIndex(tick);
        return this.tempoU[i] + (tick - line.tempoAt[i]) / (line.tempoValue[i] * 8);        // 480 ticks a quarter / 60 s
    }
    private get window() { return seconds / this.options.stretch; }

    // ----- geometry -------------------------------------------------------------------------------------------------------

    private keyboardHeight() { return this.options.falling ? Math.min(170, Math.max(76, this.height * .34)) : this.height; }
    private resize() {
        this.width = this.root.clientWidth;
        this.height = this.root.clientHeight;
        this.layout();
        this.draw(this.position);
    }
    /// The keys that the passage needs, from a C to a B and four octaves at least, or all of them; then everything on them.
    private layout() {
        let low = lowestKey, high = highestKey;
        if (!this.options.full && this.line?.pitch.length) {
            const pitches = Array.from(this.line.pitch);
            low = Math.floor(Math.min(...pitches) / 12) * 12;
            high = Math.floor(Math.max(...pitches) / 12) * 12 + 11;
            for (let turn = 0; high - low < 47; ++turn) if ((turn % 2 === 0 && low > 24) || high > 95) low -= 12; else high += 12;
            low = Math.max(low, lowestKey);
            high = Math.min(high, highestKey);
        }
        this.view = {from: whiteIndex(low), to: whiteIndex(high) + 1};
        if (this.follows()) { this.lookAhead(); this.view = {...this.aim}; }
        const board = this.keyboardHeight();
        this.hit = this.height - board;
        this.fall.style.height = `${this.hit}px`;
        this.fall.hidden = !this.options.falling;
        this.board.style.height = `${board}px`;
        this.felt.style.top = `${this.hit - 2}px`;
        this.keys = [];
        this.board.replaceChildren();
        this.place();
        this.cut();
    }
    private follows() { return this.width < smallWidth && !this.options.full && Boolean(this.line?.pitch.length); }
    /// On a small screen: the keys of the coming notes. It only moves when a note would be out of sight, or when they fill too little of it.
    private lookAhead() {
        const line = this.line!, now = this.time(this.position), until = now + this.window * 1.6;
        let from = Infinity, to = -Infinity;
        for (let e = 0; e < line.at.length; ++e) {
            if (line.at[e] + line.duration[e] < this.position) continue;
            if (this.time(line.at[e]) > until) break;
            from = Math.min(from, whiteIndex(line.pitch[e]));
            to = Math.max(to, whiteIndex(line.pitch[e]) + 1);
        }
        const {from: left, to: right} = this.aim;
        if (from > to || (from >= left && to <= right && right - left <= Math.max(fewest, (to - from) * 1.7))) return;
        from -= 1;
        to += 1;
        const more = Math.max(0, fewest - (to - from)) / 2;
        from = Math.min(Math.max(0, Math.floor(from - more)), 52 - fewest);
        this.aim = {from, to: Math.min(52, Math.max(Math.ceil(to + more), from + fewest))};
    }
    /// Puts the keys, the lanes and the notes in sight where the view says.
    private place() {
        const white = this.width / (this.view.to - this.view.from), low = Math.max(lowestKey, pitchOfWhite(Math.floor(this.view.from)) - 1), high = Math.min(highestKey, pitchOfWhite(Math.ceil(this.view.to) - 1) + 1);
        const known = new Map(this.keys.map((k) => [k.pitch, k]));
        this.keys = Array.from({length: high - low + 1}, (_, i) => {
            const pitch = low + i, black = isBlack(pitch), x = (whiteIndex(pitch) - this.view.from) * white;
            let key = known.get(pitch);
            if (!key) {
                const node = element('div', `piano-key${black ? ' black' : ''}${pitch % 12 === 0 ? ' c' : ''}`, this.board);
                key = {pitch, x: 0, width: 0, black, node, label: element('span', '', node), mark: element('i', '', node)};
                this.keysChanged = true;
            }
            known.delete(pitch);
            key.x = black ? x + white * .7 : x;
            key.width = black ? white * .6 : white;
            Object.assign(key.node.style, {left: `${key.x + (black ? 0 : .5)}px`, width: `${key.width - (black ? 0 : 1)}px`, height: black ? '62%' : 'calc(100% - 2px)'});
            return key;
        });
        for (const gone of known.values()) gone.node.remove();
        this.lanes.replaceChildren(...this.keys.filter((k) => k.black || k.pitch % 12 === 0).map((k) => {
            const node = element('div', k.black ? 'lane' : 'c-line');
            node.style.left = `${k.x}px`;
            if (k.black) node.style.width = `${k.width}px`;
            return node;
        }));
        for (const [event, node] of this.notes) this.across(node, event);
    }
    private key(pitch: number): Key | undefined { return this.keys[pitch - (this.keys[0]?.pitch ?? 0)]; }
    private keyAt(x: number, y: number) {
        const board = this.keyboardHeight(), top = this.height - board;
        if (y < top) return -1;
        const inside = (k: Key) => x >= k.x && x < k.x + k.width;
        return (this.keys.find((k) => k.black && inside(k) && y < top + board * .62) ?? this.keys.find((k) => !k.black && inside(k)))?.pitch ?? -1;
    }
    private rename() {
        if (!this.score) return;
        const score = this.score, spell = spellings(score);
        this.keyNames = (pitch) => noteName(spell(pitch), this.options.french);
        this.names = score.noteId.map((_, i) => noteName({step: score.noteStep[i], alter: score.noteAlter[i]}, this.options.french));
        this.keysChanged = true;
    }

    // ----- the falling notes ------------------------------------------------------------------------------------------------

    /// Shares the passage out between the chunks.
    private cut() {
        this.notes.clear();
        this.roll.replaceChildren();
        this.moved = true;
        const line = this.line, made = new Map<number, Chunk>();
        if (!line) { this.chunks = []; return; }
        const span = this.window, chunk = (at: number) => {
            const k = Math.floor(this.time(at) / span);
            let found = made.get(k);
            if (!found) made.set(k, found = {from: k * span, until: k * span, events: [], beats: [], visits: [], node: null});
            return found;
        };
        for (let e = 0; e < line.at.length; ++e) {
            const c = chunk(line.at[e]);
            c.events.push(e);
            c.until = Math.max(c.until, this.time(line.at[e] + line.duration[e]));
        }
        for (let i = 0; i < line.beatAt.length; ++i) chunk(line.beatAt[i]).beats.push(i);
        for (let v = 0; v < line.visitAt.length; ++v) chunk(line.visitAt[v]).visits.push(v);
        this.chunks = [...made.values()].sort((a, b) => a.from - b.from);
    }

    private slide() {
        if (!this.line || this.hit <= 0) return;
        const span = this.window, now = this.time(this.position), perSecond = this.hit / span;
        for (const c of this.chunks) {
            // In sight, or about to be: it is built one screen before it shows, so that building never delays a note.
            const wanted = c.from < now + 2 * span && Math.max(c.until, c.from + span) > now - .1;
            if (!wanted) {
                if (c.node) { c.node.remove(); c.node = null; for (const e of c.events) this.notes.delete(e); }
                continue;
            }
            c.node ??= this.build(c, perSecond);
            c.node.style.transform = `translate3d(0, ${(this.hit + (now - c.from) * perSecond).toFixed(2)}px, 0)`;
        }
    }

    /// The content of a chunk, placed from its start: a height above it is a negative offset.
    private build(chunk: Chunk, perSecond: number) {
        const line = this.line!, node = element('div', 'chunk'), y = (at: number) => -(this.time(at) - chunk.from) * perSecond;
        for (const i of chunk.beats) element('div', line.beatStrong[i] ? 'beat-line strong' : 'beat-line', node).style.top = `${y(line.beatAt[i])}px`;
        for (const v of chunk.visits) {
            const text = element('div', 'bar-number', node);
            text.textContent = this.score?.barNumber[line.visitBar[v]] ?? '';
            text.style.top = `${y(line.visitAt[v]) - 18}px`;
        }
        this.roll.prepend(node);       // under the chunks that come before: their long notes reach up into it
        const listenerPlays = Array.prototype.includes.call(line.mine, 1);
        for (const e of chunk.events) {
            const bottom = y(line.at[e]), top = Math.min(y(line.at[e] + line.duration[e]), bottom - 12), mine = line.mine[e] === 1;
            const note = element('div', `fall-note${line.hand[e] === 0 ? '' : ' left-hand'}${isBlack(line.pitch[e]) ? ' black' : ''}${mine ? '' : ' theirs'}${!mine && listenerPlays ? ' pale' : ''}`, node);
            note.style.top = `${top + 1}px`;
            note.style.height = `${bottom - top - 2}px`;
            this.notes.set(e, note);
            this.across(note, e);
            this.showVerdict(note, e);
        }
        return node;
    }

    /// The place of a note across the screen, and what is written in it: both follow the width of its key.
    private across(node: HTMLElement, event: number) {
        const line = this.line!, key = this.key(line.pitch[event]);
        node.hidden = !key;
        if (!key) return;
        const width = key.width - 3, height = parseFloat(node.style.height);
        node.style.left = `${key.x + 1.5}px`;
        node.style.width = `${width}px`;
        node.style.borderRadius = `${Math.min(5, width / 3, height / 2)}px`;
        node.textContent = '';
        node.classList.remove('fingered');
        if (!this.options.names || width < 13) return;
        const name = this.names[line.note[event]] ?? '', finger = this.score?.noteFinger[line.note[event]] ?? 0, size = Math.min(13, width * .56, height - 1);
        if (size < 8) return;
        if (finger > 0 && height >= 2 * size + 8) {      // the finger over the name
            node.classList.add('fingered');
            element('b', '', node).textContent = String(finger);
        }
        element('span', '', node).textContent = name;
        node.style.fontSize = `${Math.max(7, Math.min(size, (width - 2) / (name.length * .6)))}px`;
    }

    private showVerdict(node: HTMLElement, event: number) {
        const verdict = this.verdicts[event] - 1;
        node.classList.toggle('missed', verdict === Verdict.missed);
        node.classList.toggle('ok', verdict >= 0 && verdict !== Verdict.missed);
    }

    private flash(pitch: number, ok: boolean) {
        const key = this.key(pitch);
        if (!key || !this.options.falling) return;
        const node = element('div', ok ? 'flash' : 'flash wrong', this.fall);
        node.style.left = `${key.x}px`;
        node.style.width = `${key.width}px`;
        setTimeout(() => node.remove(), 400);
    }

    // ----- the keyboard ------------------------------------------------------------------------------------------------------

    private paintKeys() {
        this.keysChanged = false;
        const line = this.line;
        const awaited = new Map<number, number>();
        if (line && this.options.hints) for (const e of this.awaited) awaited.set(line.pitch[e], line.hand[e]);
        for (const key of this.keys) {
            const held = this.held.get(key.pitch), hint = awaited.get(key.pitch), classes = key.node.classList;
            const state = !held ? '' : held.who === 1 ? 'right-hand' : held.who === 2 ? 'left-hand' : held.verdict < 0 ? 'pressed' : held.verdict === Verdict.wrong ? 'wrong' : 'ok';
            for (const name of ['right-hand', 'left-hand', 'pressed', 'wrong', 'ok']) classes.toggle(name, name === state);
            // Where to play: a dot. A wrong key bears a cross, not a colour alone.
            const dot = hint !== undefined && !held, radius = Math.min(11, key.width * .34);
            key.mark.className = dot ? `hint${hint === 0 ? '' : ' left-hand'}` : '';
            Object.assign(key.mark.style, dot ? {width: `${2 * radius}px`, height: `${2 * radius}px`, bottom: '16px'} : {width: '', height: '', bottom: ''});
            const named = this.options.names && !key.black && key.width > 17;
            key.label.textContent = named ? this.keyNames(key.pitch) + (key.pitch % 12 === 0 ? octaveOf(key.pitch, this.options.french) : '') : '';
            key.label.style.fontSize = `${Math.min(11, key.width * .36)}px`;
        }
    }
}
