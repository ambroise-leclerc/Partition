// The drawings of the explanations: what the fingers do, which keys, how loud, how long, in which order.
import {isBlack, noteName} from './music';

/// A sound: `step` is its height in the drawing, `from` and `length` are times, `force` its loudness from 0 to 1, `held`
/// the part of `length` during which the finger stays on the key.
export interface Sound { step: number; from: number; length: number; label?: string; force?: number; held?: number }

export type Figure =
    | {kind: 'sounds'; sounds: Sound[]; caption: string}
    | {kind: 'keys'; marks: {pitch: number; label: string}[]; french: boolean; caption: string}
    | {kind: 'force'; levels: number[]; names: string[]; caption: string}
    | {kind: 'values'; chosen: number; caption: string}              // chosen: a length in beats
    | {kind: 'order'; chips: string[]; caption: string};

const space = 'http://www.w3.org/2000/svg';
const width = 300;
function make(name: string, attributes: Record<string, string | number>, text = '') {
    const node = document.createElementNS(space, name);
    for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, String(value));
    if (text) node.textContent = text;
    return node;
}
const svg = (height: number, nodes: SVGElement[]) => {
    const root = make('svg', {class: 'figure', viewBox: `0 0 ${width} ${height}`, width, height}) as SVGSVGElement;
    root.append(...nodes);
    return root;
};
const label = (x: number, y: number, text: string, anchor = 'middle', name = '') => make('text', {x, y, 'text-anchor': anchor, class: name}, text);
const box = (x: number, y: number, w: number, h: number, name: string, opacity = 1) => make('rect', {x, y, width: Math.max(1, w), height: h, rx: 4, class: name, opacity});

function sounds(list: Sound[]) {
    const end = Math.max(...list.map((s) => s.from + s.length)), steps = list.map((s) => s.step);
    const low = Math.min(...steps), high = Math.max(...steps), row = 22, height = (high - low + 1) * row + 18;
    const x = (time: number) => 4 + time / end * (width - 8);
    const nodes: SVGElement[] = [make('path', {class: 'axis', d: `M4 ${height - 12}H${width - 8}m-6 -4l6 4l-6 4`}), label(width - 6, height - 1, 'temps', 'end', 'faint')];
    for (const s of list) {
        const y = 2 + (high - s.step) * row, w = x(s.from + s.length) - x(s.from) - 2, held = w * (s.held ?? 1);
        if ((s.held ?? 1) < 1) nodes.push(box(x(s.from), y, w, 19, 'left-over'));
        nodes.push(box(x(s.from), y, held, 19, 'sound', .35 + .65 * (s.force ?? .7)));
        if (s.label) nodes.push(label(x(s.from) + Math.max(held, 22) / 2, y + 14, s.label, 'middle', 'on-sound'));
    }
    return svg(height, nodes);
}

/// Two octaves from the C under the lowest mark.
function keys(marks: {pitch: number; label: string}[], french: boolean) {
    const first = Math.floor(Math.min(...marks.map((m) => m.pitch)) / 12) * 12, whites: SVGElement[] = [], blacks: SVGElement[] = [], names: SVGElement[] = [];
    const wide = (width - 2) / 14;
    let white = 0;
    for (let pitch = first; pitch < first + 24; ++pitch) {
        const mark = marks.find((m) => m.pitch === pitch), black = isBlack(pitch);
        const x = black ? 1 + white * wide - wide * .32 : 1 + white * wide, w = black ? wide * .64 : wide;
        (black ? blacks : whites).push(make('rect', {x, y: 16, width: w, height: black ? 38 : 62, rx: 2, class: `${black ? 'black' : 'white'} ${mark ? 'marked' : ''}`}));
        if (mark) names.push(label(x + w / 2, 11, mark.label));
        if (pitch % 12 === 0) names.push(label(x + w / 2, 90, noteName({step: 0, alter: 0}, french) + (Math.floor(pitch / 12) - (french ? 2 : 1)), 'middle', 'faint'));
        if (!black) ++white;
    }
    return svg(94, [...whites, ...blacks, ...names]);
}

function force(levels: number[], names: string[]) {
    const wide = (width - 4) / levels.length;
    return svg(70, levels.flatMap((level, i) => [box(2 + i * wide + 2, 52 - level * 48, wide - 4, level * 48, 'sound', .35 + .65 * level), label(2 + i * wide + wide / 2, 66, names[i])]));
}

const lengths: [string, number][] = [['ronde', 4], ['blanche', 2], ['noire', 1], ['croche', .5], ['double', .25]];
function values(chosen: number) {
    return svg(lengths.length * 18, lengths.flatMap(([name, beats], i) => {
        const y = i * 18, mine = beats === chosen;
        return [label(56, y + 13, name, 'end', mine ? 'strong' : 'faint'), ...Array.from({length: Math.round(4 / beats)}, (_, k) => box(62 + k * 58 * beats, y + 2, 58 * beats - 2, 13, mine ? 'sound' : 'other'))];
    }));
}

function order(chips: string[]) {
    const root = document.createElement('div');
    root.className = 'chips';
    chips.forEach((chip, i) => {
        if (i) root.append(' → ');
        const node = document.createElement('b');
        node.textContent = chip;
        root.append(node);
    });
    return root;
}

export function draw(figure: Figure): HTMLElement {
    const node = document.createElement('figure'), caption = document.createElement('figcaption');
    caption.textContent = figure.caption;
    node.append(caption, figure.kind === 'sounds' ? sounds(figure.sounds) : figure.kind === 'keys' ? keys(figure.marks, figure.french)
        : figure.kind === 'force' ? force(figure.levels, figure.names) : figure.kind === 'values' ? values(figure.chosen) : order(figure.chips));
    return node;
}

/// The sign as the score prints it, enlarged: its glyphs are still defined in the drawing of the score.
export function enlarged(sign: Element): SVGSVGElement | null {
    const uses = [...sign.querySelectorAll('use')];
    if (!uses.length || uses.length > 4) return null;
    const root = make('svg', {class: 'printed'}) as SVGSVGElement, group = make('g', {});
    for (const use of uses) group.append(use.cloneNode());
    root.append(group);
    return root;
}
/// To be called once the sign is on the screen: only then can it be measured.
export function fit(root: SVGSVGElement) {
    const box = (root.firstChild as SVGGElement).getBBox();
    if (!box.width || !box.height) return root.remove();
    // A dot stays a dot: nothing is enlarged beyond two spaces of the staff.
    const w = Math.max(box.width, 360), h = Math.max(box.height, 360), x = box.x - (w - box.width) / 2, y = box.y - (h - box.height) / 2;
    root.setAttribute('viewBox', `${x} ${y} ${w} ${h}`);
    root.setAttribute('height', '34');
    root.setAttribute('width', String(Math.min(120, 34 * w / h)));
}
