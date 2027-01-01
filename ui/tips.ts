// The bubble that explains a sign of the score: after the mouse rests on it, or when a finger stays on it.
import {h} from './dom';
import {draw, enlarged, fit} from './figures';
import {signs, type Context, type Explanation} from './notation';

const restTime = 700;       // milliseconds that the mouse stays still before the bubble comes
const slack = 24;           // pixels that it may then move before the bubble goes

interface Found { node: Element; explanation: Explanation }

export class Tips {
    private readonly bubble = h('div', {class: 'tip', role: 'tooltip', hidden: true});
    private readonly halo = h('div', {class: 'tip-halo', hidden: true});
    private waiting = 0;
    private anchor = {x: 0, y: 0};

    constructor(private readonly sheet: HTMLElement, view: HTMLElement, private readonly context: () => Context | null) {
        document.body.append(this.bubble);
        sheet.addEventListener('pointermove', (e) => {
            if (e.pointerType !== 'mouse') return;
            const moved = Math.hypot(e.clientX - this.anchor.x, e.clientY - this.anchor.y);
            if (e.buttons) return this.hide();
            if (!this.bubble.hidden && moved <= slack) return;
            if (this.bubble.hidden && moved <= 3 && this.waiting) return;       // the trembling of a hand
            this.hide();
            this.anchor = {x: e.clientX, y: e.clientY};
            this.waiting = window.setTimeout(() => this.show(this.anchor.x, this.anchor.y, false), restTime);
        });
        sheet.addEventListener('pointerleave', (e) => { if (e.pointerType === 'mouse') this.hide(); });
        // A touch or a click anywhere, a scroll or a key closes it.
        addEventListener('pointerdown', () => this.hide(), {capture: true});
        addEventListener('keydown', () => this.hide(), {capture: true});
        addEventListener('resize', () => this.hide());
        view.addEventListener('scroll', () => this.hide(), {passive: true});
    }

    hide() {
        clearTimeout(this.waiting);
        this.waiting = 0;
        this.bubble.hidden = true;
        this.halo.hidden = true;
    }

    /// Explains what is under this point, if it is a sign. A finger is less precise than a mouse, and hides what it touches.
    show(x: number, y: number, finger: boolean): boolean {
        this.hide();
        const found = this.find(x, y, finger ? 16 : 6);
        if (!found) return false;
        const {node, explanation: {title, text, figures}} = found, // A note also has a stem, and the wavy line of an arpeggio is turned: neither is shown by its glyphs alone.
            printed = node.matches('.note, .arpeg') ? null : enlarged(node), box = node.getBoundingClientRect(), origin = this.sheet.getBoundingClientRect();
        Object.assign(this.halo.style, {left: `${box.left - origin.left - 4}px`, top: `${box.top - origin.top - 4}px`, width: `${box.width + 8}px`, height: `${box.height + 8}px`});
        this.halo.hidden = false;
        this.sheet.append(this.halo);
        this.bubble.replaceChildren(h('header', {}, ...printed ? [printed] : [], h('strong', {}, title)), h('p', {}, text), ...figures.map(draw));
        this.bubble.hidden = false;
        if (printed) fit(printed);
        // A tall bubble is shrunk to fit a short screen.
        this.bubble.style.scale = String(Math.min(1, (innerHeight - 16) / this.bubble.offsetHeight));
        const {width, height} = this.bubble.getBoundingClientRect(), gap = finger ? 48 : 16;
        // Above the point, else below it, else beside it, so that the sign stays visible.
        const above = y - height - gap >= 8, below = y + gap + height <= innerHeight - 8;
        const top = above ? y - height - gap : below ? y + gap : (innerHeight - height) / 2;
        const left = above || below ? x - width / 2 : x + gap + width <= innerWidth - 8 ? x + gap : x - gap - width;
        this.bubble.style.left = `${Math.max(8, Math.min(left, innerWidth - width - 8))}px`;
        this.bubble.style.top = `${Math.max(8, top)}px`;
        return true;
    }

    /// The nearest sign around the point, the small ones being preferred to the long lines that cross them.
    private find(x: number, y: number, radius: number): Found | null {
        const context = this.context();
        if (!context) return null;
        const near = new Map<Element, number>();
        for (const distance of [0, radius / 2, radius])
            for (let turn = 0; turn < (distance ? 8 : 1); ++turn) {
                let node = document.elementFromPoint(x + distance * Math.cos(turn * Math.PI / 4), y + distance * Math.sin(turn * Math.PI / 4));
                if (!node || !this.sheet.contains(node)) continue;
                while (node && node !== this.sheet && !(node.classList[0] in signs)) node = node.parentElement;
                if (!node || node === this.sheet) continue;
                const score = distance + signs[node.classList[0]].weight;
                if (score < (near.get(node) ?? Infinity)) near.set(node, score);
            }
        for (const [node] of [...near].sort((a, b) => a[1] - b[1])) {
            const explanation = signs[node.classList[0]].explain(node, context);
            if (explanation) return {node, explanation};
        }
        return null;
    }
}
