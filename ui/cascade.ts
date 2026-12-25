// The falling notes and the keyboard, on one canvas so that a note always falls on its key.
import type {Judgements, Score, Timeline} from './bridge';
import {isBlack, noteName, octaveOf, spellings, Verdict} from './music';

const colours = {
    ground: '#12161c', lane: '#171c24', line: '#242b36', bar: '#39434f', text: '#8d99a8', right: '#4c9bff', left: '#d9771f', ok: '#1f9d72', wrong: '#ff5c9e',
    white: '#f4f1ea', whiteEdge: '#b9b4a8', black: '#1c1f25', onNote: '#0c1016', key: '#5b6472',
};
const seconds = 3.2;            // of music above the keyboard, at full tempo
const lowestKey = 21, highestKey = 108;
const flash = .35;              // seconds a verdict stays on the line

interface Key { pitch: number; x: number; width: number; black: boolean }

export interface CascadeOptions { falling: boolean; names: boolean; hints: boolean; french: boolean; full: boolean }

export class Cascade {
    onKey: (pitch: number, velocity: number) => void = () => {};
    options: CascadeOptions = {falling: true, names: true, hints: true, french: true, full: false};
    awaited: number[] = [];      // events to play now

    private readonly context: CanvasRenderingContext2D;
    private score: Score | null = null;
    private line: Timeline | null = null;
    private names: string[] = [];
    private keyNames: (pitch: number) => string = () => '';
    private keys: Key[] = [];
    private verdicts = new Uint8Array();
    private held = new Map<number, {who: number; verdict: number}>();
    private flashes: {pitch: number; ok: boolean; at: number}[] = [];
    private position = 0;
    private pointer = -1;
    private width = 0;
    private height = 0;
    private dirty = true;

    constructor(private readonly canvas: HTMLCanvasElement) {
        this.context = canvas.getContext('2d')!;
        new ResizeObserver(() => this.resize()).observe(canvas);
        const press = (e: PointerEvent) => {
            const pitch = e.buttons ? this.keyAt(e.offsetX, e.offsetY) : -1;
            if (pitch === this.pointer) return;
            if (this.pointer >= 0) this.onKey(this.pointer, 0);
            this.pointer = pitch;
            if (pitch >= 0) this.onKey(pitch, 80);
        };
        canvas.addEventListener('pointerdown', (e) => { canvas.setPointerCapture(e.pointerId); press(e); });
        canvas.addEventListener('pointermove', press);
        for (const end of ['pointerup', 'pointercancel'] as const) canvas.addEventListener(end, () => { if (this.pointer >= 0) this.onKey(this.pointer, 0); this.pointer = -1; });
    }

    setScore(score: Score) { this.score = score; this.rename(); }
    setTimeline(line: Timeline) { this.line = line; this.clear(); this.rename(); this.layout(); }
    setOptions(options: Partial<CascadeOptions>) { Object.assign(this.options, options); this.rename(); this.layout(); }
    clear() { this.verdicts = new Uint8Array(this.line?.at.length ?? 0); this.dirty = true; }
    setHints() { this.dirty = true; }
    judged(event: number) { return this.verdicts[event] !== 0; }

    judge(judgements: Judgements) {
        for (let i = 0; i < judgements.verdict.length; ++i) {
            const verdict = judgements.verdict[i], event = judgements.event[i], pitch = judgements.pitch[i];
            if (event >= 0) this.verdicts[event] = verdict + 1;
            if (verdict !== Verdict.missed) {
                this.flashes.push({pitch, ok: verdict !== Verdict.wrong, at: performance.now() / 1000});
                const held = this.held.get(pitch);
                if (held?.who === 0) held.verdict = verdict;
            }
        }
        this.dirty = true;
    }
    hold(pitch: number, velocity: number, who: number) {
        if (velocity > 0) this.held.set(pitch, {who, verdict: -1});
        else if (this.held.get(pitch)?.who === who || who === 1) this.held.delete(pitch);
        this.dirty = true;
    }

    draw(position: number) {
        const now = performance.now() / 1000;
        this.flashes = this.flashes.filter((f) => now - f.at < flash);
        if (position === this.position && !this.dirty && !this.flashes.length) return;
        this.position = position;
        this.dirty = this.flashes.length > 0;
        const c = this.context, hit = this.height - this.keyboardHeight();
        c.setTransform(devicePixelRatio, 0, 0, devicePixelRatio, 0, 0);
        c.fillStyle = colours.ground;
        c.fillRect(0, 0, this.width, this.height);
        if (this.options.falling) this.drawFall(hit, now);
        this.drawKeyboard(hit);
    }

    // ----- geometry -------------------------------------------------------------------------------------------------------

    private keyboardHeight() { return this.options.falling ? Math.min(150, Math.max(84, this.height * .32)) : this.height; }
    private resize() {
        this.width = this.canvas.clientWidth;
        this.height = this.canvas.clientHeight;
        this.canvas.width = Math.round(this.width * devicePixelRatio);
        this.canvas.height = Math.round(this.height * devicePixelRatio);
        this.layout();
        this.draw(this.position);   // at once: resizing emptied the canvas
    }
    /// The keys that the passage needs, from a C to a B and four octaves at least, or all of them.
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
        const pitches = Array.from({length: high - low + 1}, (_, i) => low + i), white = this.width / pitches.filter((p) => !isBlack(p)).length;
        let x = 0;
        this.keys = pitches.map((pitch) => {
            const black = isBlack(pitch), key = black ? {pitch, x: x - white * .3, width: white * .6, black} : {pitch, x, width: white, black};
            if (!black) x += white;
            return key;
        });
        this.dirty = true;
    }
    private key(pitch: number) { return this.keys[pitch - (this.keys[0]?.pitch ?? 0)]; }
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
        this.dirty = true;
    }

    // ----- drawing --------------------------------------------------------------------------------------------------------

    private drawFall(hit: number, now: number) {
        const c = this.context, line = this.line;
        for (const key of this.keys) if (key.black) { c.fillStyle = colours.lane; c.fillRect(key.x, 0, key.width, hit); }
        for (const key of this.keys) if (key.pitch % 12 === 0) { c.fillStyle = colours.line; c.fillRect(key.x, 0, 1, hit); }
        if (!line) return;
        const ahead = seconds * line.tempo * 8, perTick = hit / ahead, y = (at: number) => hit - (at - this.position) * perTick;   // 480 ticks a quarter / 60 s
        for (let i = 0; i < line.beatAt.length; ++i) {
            const top = y(line.beatAt[i]);
            if (top < 0 || top > hit) continue;
            c.fillStyle = line.beatStrong[i] ? colours.bar : colours.line;
            c.fillRect(0, top, this.width, 1);
        }
        c.fillStyle = colours.text;
        c.font = '11px system-ui';
        c.textAlign = 'left';
        for (let v = 0; v < line.visitAt.length; ++v) {
            const top = y(line.visitAt[v]);
            if (top > 12 && top < hit) c.fillText(this.score?.barNumber[line.visitBar[v]] ?? '', 6, top - 5);
        }
        c.save();
        c.beginPath();
        c.rect(0, 0, this.width, hit);
        c.clip();
        c.textAlign = 'center';
        for (const black of [false, true])       // the notes of the black keys over the others
            for (let e = 0; e < line.at.length; ++e) {
                const key = this.key(line.pitch[e]);
                if (!key || key.black !== black) continue;
                const bottom = y(line.at[e]), top = y(line.at[e] + line.duration[e]);
                if (bottom < 0 || top > hit) continue;
                this.drawNote(e, key, Math.min(top, bottom - 12) + 1, bottom - 1);
            }
        for (const f of this.flashes) {
            const key = this.key(f.pitch);
            if (!key) continue;
            const age = (now - f.at) / flash;
            c.globalAlpha = 1 - age;
            c.fillStyle = f.ok ? colours.ok : colours.wrong;
            c.fillRect(key.x - 6 * age, hit - 5, key.width + 12 * age, 5);
            const glow = c.createLinearGradient(0, hit - 70, 0, hit);
            glow.addColorStop(0, 'transparent');
            glow.addColorStop(1, c.fillStyle);
            c.fillStyle = glow;
            c.fillRect(key.x, hit - 70, key.width, 70);
            c.globalAlpha = 1;
        }
        c.restore();
    }

    private drawNote(event: number, key: Key, top: number, bottom: number) {
        const c = this.context, line = this.line!, verdict = this.verdicts[event] - 1, colour = line.hand[event] === 0 ? colours.right : colours.left;
        const x = key.x + 1.5, width = key.width - 3, mine = line.mine[event] === 1, missed = verdict === Verdict.missed;
        c.beginPath();
        c.roundRect(x, top, width, bottom - top, Math.min(5, width / 3, (bottom - top) / 2));
        c.fillStyle = verdict >= 0 && !missed ? colours.ok : colour;
        c.globalAlpha = missed ? .18 : mine || !Array.prototype.includes.call(line.mine, 1) ? 1 : .42;   // the notes of the application are pale
        c.fill();
        c.globalAlpha = 1;
        if (missed) { c.strokeStyle = colours.wrong; c.lineWidth = 1.5; c.stroke(); }
        if (!this.options.names || width < 13) return;
        const finger = this.score?.noteFinger[line.note[event]] ?? 0, size = Math.min(13, width * .56, bottom - top - 3);
        c.fillStyle = missed || !mine ? '#e9edf2' : colours.onNote;
        const name = this.names[line.note[event]];
        c.font = `600 ${size}px system-ui`;
        const wide = c.measureText(name).width;
        if (wide > width - 2) c.font = `600 ${Math.max(7, size * (width - 2) / wide)}px system-ui`;
        const middle = x + width / 2, both = finger > 0 && bottom - top >= 2 * size + 8;      // the finger over the name
        if (size >= 8) c.fillText(name, middle, both ? bottom - 5 : Math.min(bottom - 5, bottom - (bottom - top - size * .72) / 2));
        if (both) { c.font = `600 ${size}px system-ui`; c.fillText(String(finger), middle, bottom - 8 - size); }
    }

    private drawKeyboard(hit: number) {
        const c = this.context, board = this.height - hit, line = this.line;
        const awaited = new Map<number, number>();
        if (line && this.options.hints) for (const e of this.awaited) awaited.set(line.pitch[e], line.hand[e]);
        c.textAlign = 'center';
        for (const black of [false, true])
            for (const key of this.keys) {
                if (key.black !== black) continue;
                const height = black ? board * .62 : board, held = this.held.get(key.pitch), hint = awaited.get(key.pitch);
                c.beginPath();
                c.roundRect(key.x + (black ? 0 : .5), hit, key.width - (black ? 0 : 1), height - (black ? 0 : 2), [0, 0, black ? 3 : 5, black ? 3 : 5]);
                const colour = !held ? null : held.who === 1 ? colours.right : held.who === 2 ? colours.left : held.verdict < 0 ? colours.key : held.verdict === Verdict.wrong ? colours.wrong : colours.ok;
                c.fillStyle = colour ?? (black ? colours.black : colours.white);
                c.fill();
                if (!black) { c.strokeStyle = colours.whiteEdge; c.lineWidth = .5; c.stroke(); }
                const middle = key.x + key.width / 2, low = hit + height;
                if (held?.who === 0 && held.verdict === Verdict.wrong) {       // a cross too: not by colour alone
                    const r = Math.min(7, key.width * .22);
                    c.strokeStyle = '#fff';
                    c.lineWidth = 2.5;
                    c.beginPath();
                    c.moveTo(middle - r, low - 34 - r); c.lineTo(middle + r, low - 34 + r); c.moveTo(middle + r, low - 34 - r); c.lineTo(middle - r, low - 34 + r);
                    c.stroke();
                } else if (hint !== undefined && !held) {                       // where to play
                    const r = Math.min(11, key.width * .34);
                    c.fillStyle = hint === 0 ? colours.right : colours.left;
                    c.beginPath();
                    c.arc(middle, low - 14 - r, r, 0, 2 * Math.PI);
                    c.fill();
                }
                if (this.options.names && !black && key.width > 17) {
                    c.fillStyle = colour ? '#fff' : '#6f6a5f';
                    c.font = `${key.pitch % 12 === 0 ? 600 : 400} ${Math.min(11, key.width * .36)}px system-ui`;
                    c.fillText(this.keyNames(key.pitch) + (key.pitch % 12 === 0 ? octaveOf(key.pitch, this.options.french) : ''), middle, low - 6);
                }
            }
        c.fillStyle = '#7a2230';   // the felt of the keyboard
        c.fillRect(0, hit - 2, this.width, 2);
    }
}
