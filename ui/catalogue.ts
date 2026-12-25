// The scores that can be downloaded: the list that comes with the application, the search in it, and the download itself.
import {studio} from './bridge';

export interface Composer { n: string; b: number; d: number; p: string }
/// One score. The names are short because there are more than a thousand of them (tools/catalogue.py).
export interface Entry {
    i: string;       // the id of its file
    t: string;       // title
    u?: string;      // the title that its file gives, when it says something else
    o?: string;      // the title in its first language
    c: number; k: number; h?: number[];      // composer, type, themes
    l: number;       // level, from 1 to 5
    b: number; s: number; z: number;         // bars, seconds, bytes
    v: number;       // how much it is read
}
export interface Catalogue {
    source: string; commit: string; periods: Record<string, string>; types: string[]; themes: string[]; levels: string[]; composers: Composer[]; pieces: Entry[];
}
export interface Filter { text: string; period: string; type: number; theme: number; level: number; length: number; composer: number; order: Order }
export type Order = 'known' | 'level' | 'title' | 'composer' | 'length';

export const nothing: Filter = {text: '', period: '', type: -1, theme: -1, level: 0, length: -1, composer: -1, order: 'known'};
export const lengths: [string, number, number][] = [['Moins d’une minute', 0, 60], ['1 à 3 minutes', 60, 180], ['3 à 6 minutes', 180, 360], ['Plus de 6 minutes', 360, Infinity]];

/// The words of a text, without accents: "Études, op. 10" is found by "etudes op10".
const wordsOf = (text: string) => text.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase().replace(/(\d)(?=[a-z])|([a-z])(?=\d)/g, '$1$2 ').split(/[^\p{L}\p{N}]+/u).filter(Boolean);

export class Search {
    private readonly words: string[][];
    constructor(readonly catalogue: Catalogue) {
        this.words = catalogue.pieces.map((p) => {
            const composer = catalogue.composers[p.c];
            return wordsOf([p.t, p.u, p.o, composer.n, catalogue.types[p.k], catalogue.periods[composer.p], ...(p.h ?? []).map((t) => catalogue.themes[t])].join(' '));
        });
    }

    /// The scores that pass the filter; `except` is a part of it to leave out, for the numbers beside its own choices.
    find(filter: Filter, except?: keyof Filter): Entry[] {
        const wanted = wordsOf(filter.text), {catalogue} = this, on = (key: keyof Filter) => key !== except && filter[key] !== nothing[key];
        const span = lengths[filter.length];
        return catalogue.pieces.filter((p, i) =>
            (!on('period') || catalogue.composers[p.c].p === filter.period) && (!on('type') || p.k === filter.type) && (!on('theme') || p.h?.includes(filter.theme)) &&
            (!on('level') || p.l === filter.level) && (!on('composer') || p.c === filter.composer) && (!on('length') || (p.s >= span[1] && p.s < span[2])) &&
            // A number is a whole one: "op. 9" is not "op. 90".
            wanted.every((w) => this.words[i].some((have) => /^\d/.test(w) ? have === w : have.startsWith(w))));
    }
    sort(found: Entry[], order: Order): Entry[] {
        const {composers} = this.catalogue, name = (a: Entry, b: Entry) => a.t.localeCompare(b.t, 'fr', {numeric: true});
        const orders: Record<Order, (a: Entry, b: Entry) => number> = {
            known: (a, b) => b.v - a.v, title: name, level: (a, b) => a.l - b.l || b.v - a.v, length: (a, b) => a.s - b.s,
            composer: (a, b) => composers[a.c].b - composers[b.c].b || a.c - b.c || name(a, b),
        };
        return [...found].sort(orders[order]);
    }
}

/// The id of a downloaded score in the library.
export const localId = (entry: Entry) => `c-${entry.i.toLowerCase()}`;

const patience = 20000;     // milliseconds without an answer

/// Downloads a score and puts it in the library. Gives its id there; throws a sentence for the user.
export async function download(catalogue: Catalogue, entry: Entry): Promise<string> {
    const path = `scores/${entry.i.slice(0, 2).toLowerCase()}/${entry.i}.mxl`, project = catalogue.source.replace('https://github.com/', '');
    // The same file at two places, for the day when one of them does not answer. Both are named by the policy of the page (Host.hpp).
    const places = [`https://raw.githubusercontent.com/${project}/${catalogue.commit}/${path}`, `https://cdn.jsdelivr.net/gh/${project}@${catalogue.commit}/${path}`];
    let bytes: Uint8Array | undefined;
    for (const place of places) {
        try {
            const answer = await fetch(place, {signal: AbortSignal.timeout(patience), credentials: 'omit', referrerPolicy: 'no-referrer'});
            if (!answer.ok) continue;
            const body = new Uint8Array(await answer.arrayBuffer());
            if (body.length === entry.z) { bytes = body; break; }
        } catch { /* the next place */ }
    }
    if (!bytes) throw new Error(navigator.onLine ? 'Cette partition n’a pas pu être téléchargée. Réessayez dans un moment.' : 'Vous êtes hors ligne : cette partition n’a pas pu être téléchargée.');
    const id = await studio.add(localId(entry), entry.u ? `${entry.t} (${entry.u})` : entry.t, catalogue.composers[entry.c].n, bytes);
    if (!id) throw new Error('');       // the studio already said why
    return id;
}
