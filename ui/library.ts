// The library, over the whole window: the user's scores, the catalogue to choose others from, and the exercises.
import {studio, type Piece} from './bridge';
import {download, lengths, localId, nothing, Search, type Catalogue, type Entry, type Filter, type Order} from './catalogue';
import {h, icon} from './dom';

export interface LibraryActions {
    open(id: string): Promise<void>;
    reading(clefs: number, level: number): Promise<void>;
    scale(key: string): Promise<void>;
    chords(): Promise<void>;
    import(file: File): Promise<void>;
    tell(message: string, kind?: string): void;
}
type Shelf = 'mine' | 'catalogue' | 'exercises';

const page = 60;            // scores drawn at a time
const firstYear = 1580, lastYear = 1950;
const minutes = (seconds: number) => seconds < 60 ? `${Math.max(5, Math.round(seconds / 5) * 5)} s` : `${Math.round(seconds / 60)} min`;
const scales: [string, string][] = [['C', 'Do majeur'], ['G', 'Sol majeur'], ['D', 'Ré majeur'], ['A', 'La majeur'], ['E', 'Mi majeur'], ['a', 'La mineur'], ['e', 'Mi mineur'], ['d', 'Ré mineur']];

export class Library {
    readonly node: HTMLElement;
    private readonly search = h('input', {type: 'search', id: 'search', placeholder: 'Titre, compositeur, opus…', 'aria-label': 'Chercher une partition', autocomplete: 'off', spellcheck: 'false', enterkeyhint: 'search',
        oninput: () => { this.filter.text = this.search.value; if (this.shelf !== 'mine') this.shelf = 'catalogue'; this.shown = page; this.render(); }});
    private readonly body = h('div', {class: 'library-body'});
    private readonly shelves = new Map<Shelf, HTMLButtonElement>();
    private readonly file = h('input', {type: 'file', accept: '.musicxml,.xml,.mxl', class: 'hidden', tabindex: '-1', onchange: () => { const file = this.file.files?.[0]; this.file.value = ''; if (file) void this.leave(this.actions.import(file)); }});
    private shelf: Shelf = 'mine';
    private pieces: Piece[] = [];
    private current = '';
    private index: Search | null = null;
    private filter: Filter = {...nothing};
    private shown = page;
    private filtering = false;                       // the filters are unfolded, on a small screen
    private readonly busy = new Set<string>();
    private before: Element | null = null;

    constructor(private readonly actions: LibraryActions) {
        const names: [Shelf, string][] = [['mine', 'Mes partitions'], ['catalogue', 'Catalogue'], ['exercises', 'Exercices']];
        const tabs = h('div', {class: 'shelves', role: 'tablist', 'aria-label': 'Rayons'}, ...names.map(([shelf, text]) => {
            const button = h('button', {type: 'button', id: `shelf-${shelf}`, role: 'tab', onclick: () => this.go(shelf)}, text);
            this.shelves.set(shelf, button);
            return button;
        }));
        this.node = h('section', {class: 'library', role: 'dialog', 'aria-modal': 'true', 'aria-label': 'Bibliothèque', hidden: true, onkeydown: (e: Event) => this.key(e as KeyboardEvent)},
            h('header', {class: 'library-head'}, tabs, h('label', {class: 'search'}, icon('search'), this.search),
                h('button', {type: 'button', id: 'close-library', class: 'icon-button', 'aria-label': 'Fermer la bibliothèque', title: 'Fermer (Échap)', onclick: () => this.close()}, icon('close'))),
            this.body, this.file);
    }

    get isOpen() { return !this.node.hidden; }
    async open(shelf?: Shelf) {
        this.before = document.activeElement;
        this.node.hidden = false;
        await this.go(shelf ?? this.shelf);
        if (matchMedia('(pointer: fine)').matches) this.search.focus();      // on a touch screen it would raise the keyboard
        else this.node.querySelector<HTMLElement>('#close-library')?.focus();
    }
    close() {
        if (!this.isOpen) return;
        this.node.hidden = true;
        (this.before as HTMLElement | null)?.focus?.();
    }
    show(changes: {pieces?: Piece[]; current?: string}) {
        if (changes.pieces) this.pieces = changes.pieces;
        if (changes.current !== undefined) this.current = changes.current;
        if (this.isOpen) this.render();
    }

    private async go(shelf: Shelf) {
        this.shelf = shelf;
        this.shown = page;
        this.render();
        if (shelf === 'catalogue' && !this.index) {
            const text = await studio.catalogue();
            if (text) this.index = new Search(JSON.parse(text) as Catalogue);
            this.render();
        }
    }
    /// Closes once the score is open.
    private async leave(opening: Promise<void>) { await opening; this.close(); }
    private key(e: KeyboardEvent) {
        if (e.key === 'Escape') { e.stopPropagation(); e.preventDefault(); if (this.search.value && document.activeElement === this.search) this.set({text: ''}); else this.close(); }
        if (e.key !== 'Tab') return;
        const stops = [...this.node.querySelectorAll<HTMLElement>('button:not(:disabled), input:not(.hidden), select, a[href]')].filter((n) => n.offsetParent), last = stops[stops.length - 1];
        if (e.shiftKey ? document.activeElement === stops[0] : document.activeElement === last) { e.preventDefault(); (e.shiftKey ? last : stops[0])?.focus(); }
    }
    private set(changes: Partial<Filter>) {
        this.filter = {...this.filter, ...changes};
        this.search.value = this.filter.text;
        this.shown = page;
        this.render();
    }

    private render() {
        for (const [shelf, button] of this.shelves) button.setAttribute('aria-selected', String(shelf === this.shelf));
        const focused = document.activeElement?.id, scroller = this.body.querySelector('.results'), top = scroller?.scrollTop ?? 0, kept = this.body.dataset.view;
        const view = this.shelf + JSON.stringify(this.filter);
        this.body.className = `library-body ${this.shelf}${this.filtering ? ' filtering' : ''}`;
        this.body.dataset.view = view;
        this.body.replaceChildren(...{mine: () => this.mine(), catalogue: () => this.catalogue(), exercises: () => this.exercises()}[this.shelf]());
        if (focused && focused !== 'search') document.getElementById(focused)?.focus({preventScroll: true});
        if (kept === view) this.body.querySelector('.results')?.scrollTo(0, top);
    }

    // ----- my scores ------------------------------------------------------------------------------------------------------

    private mine(): Node[] {
        const wanted = this.filter.text.toLowerCase(), pieces = this.pieces.filter((p) => `${p.title} ${p.composer}`.toLowerCase().includes(wanted));
        const cards = pieces.map((p) => h('article', {class: p.id === this.current ? 'score-card current' : 'score-card'},
            h('button', {type: 'button', id: `open-${p.id}`, class: 'whole', onclick: () => void this.leave(this.actions.open(p.id))}, h('strong', {}, p.title), h('span', {}, p.composer || 'Compositeur inconnu')),
            h('div', {class: 'facts'}, h('span', {}, p.id === this.current ? 'Ouverte' : p.id.startsWith('c-') ? 'Du catalogue' : p.imported ? 'Importée' : 'Fournie avec l’application')),
            p.imported && p.id !== this.current && h('button', {type: 'button', id: `remove-${p.id}`, class: 'round quiet', title: 'Retirer de mes partitions', 'aria-label': `Retirer ${p.title}`, onclick: () => void this.remove(p)}, icon('remove'))));
        return [h('div', {class: 'results'},
            h('div', {class: 'grid-cards'}, ...cards,
                !wanted && h('button', {type: 'button', id: 'to-catalogue', class: 'score-card add', onclick: () => void this.go('catalogue')}, icon('search'), h('strong', {}, 'Choisir dans le catalogue'), h('span', {}, 'Plus de mille partitions libres, à télécharger une par une')),
                !wanted && h('button', {type: 'button', id: 'import', class: 'score-card add', onclick: () => this.file.click()}, icon('import'), h('strong', {}, 'Importer un fichier'), h('span', {}, 'MusicXML : .musicxml, .xml ou .mxl. Vous pouvez aussi le déposer ici.'))),
            wanted && !cards.length && h('div', {class: 'nothing'}, h('p', {}, `« ${this.filter.text} » n’est pas dans vos partitions.`), h('button', {type: 'button', id: 'search-catalogue', class: 'primary', onclick: () => void this.go('catalogue')}, 'Chercher dans le catalogue')))];
    }
    private async remove(piece: Piece) {
        await studio.remove(piece.id);
        this.actions.tell(`« ${piece.title} » n’est plus dans vos partitions. Vos progrès sont conservés.`);
        this.show({pieces: await studio.pieces()});
    }

    // ----- the catalogue --------------------------------------------------------------------------------------------------

    private catalogue(): Node[] {
        const index = this.index;
        if (!index) return [h('p', {class: 'nothing'}, 'Ouverture du catalogue…')];
        const {catalogue} = index, f = this.filter, found = index.sort(index.find(f), f.order), listed = found.slice(0, this.shown);
        const count = `${found.length.toLocaleString('fr')} partition${found.length > 1 ? 's' : ''}`;
        const active: [string, Partial<Filter>][] = [];
        if (f.composer >= 0) active.push([catalogue.composers[f.composer].n, {composer: -1}]);
        if (f.period) active.push([catalogue.periods[f.period], {period: ''}]);
        if (f.type >= 0) active.push([catalogue.types[f.type], {type: -1}]);
        if (f.theme >= 0) active.push([catalogue.themes[f.theme], {theme: -1}]);
        if (f.level) active.push([catalogue.levels[f.level - 1], {level: 0}]);
        if (f.length >= 0) active.push([lengths[f.length][0], {length: -1}]);
        const order = h('select', {id: 'order', 'aria-label': 'Trier par', onchange: () => this.set({order: order.value as Order})},
            ...([['known', 'Les plus jouées'], ['level', 'Les plus faciles'], ['composer', 'Par compositeur'], ['title', 'Par titre'], ['length', 'Les plus courtes']] as [Order, string][])
                .map(([value, text]) => h('option', {value, selected: f.order === value}, text)));
        const results = h('div', {class: 'results'}, this.timeline(index),
            h('div', {class: 'summary'}, h('strong', {'aria-live': 'polite'}, count),
                ...active.map(([text, undo], i) => h('button', {type: 'button', id: `undo-${i}`, class: 'chip', title: 'Enlever ce filtre', onclick: () => this.set(undo)}, text, icon('close'))),
                active.length > 1 && h('button', {type: 'button', id: 'undo-all', class: 'quiet', onclick: () => this.set({...nothing, order: f.order, text: f.text})}, 'Tout enlever'),
                h('span', {class: 'spring'}), h('button', {type: 'button', id: 'filters', class: 'filters-button', 'aria-expanded': String(this.filtering), onclick: () => { this.filtering = !this.filtering; this.render(); }}, icon('sliders'), 'Filtres'), order),
            h('div', {class: 'grid-cards'}, ...listed.map((entry) => this.card(catalogue, entry))),
            !found.length && h('div', {class: 'nothing'}, h('p', {}, 'Aucune partition ne correspond.'), h('button', {type: 'button', id: 'start-over', class: 'primary', onclick: () => this.set({...nothing})}, 'Effacer la recherche')),
            found.length > listed.length && h('button', {type: 'button', id: 'more', class: 'more', onclick: () => { this.shown += page; this.render(); }}, `Afficher ${Math.min(page, found.length - listed.length)} partitions de plus`),
            h('p', {class: 'origin'}, 'Partitions du domaine public ou CC0, partagées par des musiciens sur MuseScore et réunies par PDMX. Le niveau est une estimation calculée d’après les notes.'));
        return [this.filters(index), results];
    }

    private filters(index: Search) {
        const {catalogue} = index, f = this.filter;
        const group = (title: string, key: 'period' | 'type' | 'theme' | 'level' | 'length', choices: [string | number, string][], has: (p: Entry, value: string | number) => boolean) => {
            const others = index.find(f, key);
            return h('fieldset', {}, h('legend', {}, title), ...choices.map(([value, text]) => {
                const n = others.filter((p) => has(p, value)).length, chosen = f[key] === value;
                return h('button', {type: 'button', id: `filter-${key}-${value}`, class: 'filter', 'aria-pressed': String(chosen), disabled: !n && !chosen, onclick: () => this.set({[key]: chosen ? nothing[key] : value})}, h('span', {}, text), h('small', {}, String(n)));
            }));
        };
        const composers = h('select', {id: 'composer', onchange: () => this.set({composer: Number(composers.value)})}, h('option', {value: -1}, 'Tous les compositeurs'),
            ...catalogue.composers.map((c, i) => ({c, i})).sort((a, b) => last(a.c.n).localeCompare(last(b.c.n), 'fr')).map(({c, i}) => h('option', {value: i, selected: f.composer === i}, `${last(c.n)}${c.n.includes(' ') ? `, ${c.n.slice(0, -last(c.n).length).trim()}` : ''}`)));
        return h('aside', {class: 'filters', 'aria-label': 'Filtres'},
            group('Niveau', 'level', catalogue.levels.map((text, i) => [i + 1, text]), (p, v) => p.l === v),
            group('Genre', 'type', catalogue.types.map((text, i) => [i, text] as [number, string]).sort((a, b) => Number(a[1].startsWith('Autres')) - Number(b[1].startsWith('Autres')) || a[1].localeCompare(b[1], 'fr')), (p, v) => p.k === v),
            group('Époque', 'period', Object.entries(catalogue.periods), (p, v) => catalogue.composers[p.c].p === v),
            group('Thème', 'theme', catalogue.themes.map((text, i) => [i, text]), (p, v) => Boolean(p.h?.includes(v as number))),
            group('Durée', 'length', lengths.map(([text], i) => [i, text]), (p, v) => p.s >= lengths[v as number][1] && p.s < lengths[v as number][2]),
            h('fieldset', {}, h('legend', {}, 'Compositeur'), composers),
            h('button', {type: 'button', id: 'apply', class: 'primary apply', onclick: () => { this.filtering = false; this.render(); }}, `Voir ${index.find(f).length} partitions`));
    }

    /// The lives of the composers side by side: a period is a stretch of time, a composer a line in it.
    private timeline(index: Search) {
        const {catalogue} = index, f = this.filter, counts = new Map<number, number>();
        for (const p of index.find({...f, period: ''}, 'composer')) counts.set(p.c, (counts.get(p.c) ?? 0) + 1);
        const place = (year: number) => (year - firstYear) / (lastYear - firstYear) * 100;
        const lines: number[] = [], chosen = [...counts].sort((a, b) => b[1] - a[1]).slice(0, 22).map(([c]) => c);
        if (f.composer >= 0 && !chosen.includes(f.composer)) chosen.push(f.composer);
        const bars = chosen.sort((a, b) => catalogue.composers[a].b - catalogue.composers[b].b).map((c) => {
            const who = catalogue.composers[c], from = place(who.b), name = last(who.n), until = Math.max(place(who.d), from + name.length * .95 + 1.5);     // room for the name
            let line = lines.findIndex((end) => end <= from);
            if (line < 0) line = lines.push(0) - 1;
            lines[line] = until + .4;
            const outside = f.period !== '' && who.p !== f.period;
            return h('button', {type: 'button', id: `life-${c}`, class: outside ? 'life outside' : 'life', 'aria-pressed': String(f.composer === c), style: `left:${from}%;width:${until - from}%;top:${line * 24 + 29}px`,
                title: `${who.n}, ${who.b}-${who.d} : ${counts.get(c) ?? 0} partition${(counts.get(c) ?? 0) > 1 ? 's' : ''}`, onclick: () => this.set({composer: f.composer === c ? -1 : c, period: f.composer === c ? f.period : ''})}, name);
        });
        const periods: [string, number, number][] = [['r', 1580, 1600], ['b', 1600, 1750], ['c', 1750, 1810], ['o', 1810, 1890], ['m', 1890, 1950]];
        return h('div', {class: 'timeline', style: `height:${lines.length * 24 + 36}px`},
            ...periods.map(([p, from, to]) => h('button', {type: 'button', id: `period-${p}`, class: 'period', 'aria-pressed': String(f.period === p), style: `left:${place(from)}%;width:${place(to) - place(from)}%`,
                title: `${catalogue.periods[p]}, ${from}-${to}`, onclick: () => this.set({period: f.period === p ? '' : p, composer: -1})}, to - from > 30 ? h('span', {}, catalogue.periods[p]) : '', h('small', {}, to - from > 30 ? String(from) : ''))), ...bars);
    }

    private card(catalogue: Catalogue, entry: Entry) {
        const id = localId(entry), here = this.pieces.some((p) => p.id === id), busy = this.busy.has(entry.i), who = catalogue.composers[entry.c];
        const level = h('span', {class: 'level', role: 'img', 'aria-label': `Niveau estimé : ${catalogue.levels[entry.l - 1]}`, title: `Niveau estimé : ${catalogue.levels[entry.l - 1]}`}, ...[1, 2, 3, 4, 5].map((n) => h('i', {class: n <= entry.l ? 'on' : ''})));
        return h('article', {class: `score-card${busy ? ' busy' : ''}${id === this.current ? ' current' : ''}`, 'aria-busy': String(busy)},
            h('button', {type: 'button', id: `play-${entry.i}`, class: 'whole', disabled: busy, title: here ? 'Ouvrir' : 'Télécharger et ouvrir', onclick: () => void this.take(catalogue, entry, true)},
                h('strong', {}, entry.t), entry.u ? h('em', {}, entry.u) : null, h('span', {}, `${who.n}, ${who.b}-${who.d}`)),
            h('div', {class: 'facts'}, level, h('span', {}, catalogue.levels[entry.l - 1]), h('span', {}, minutes(entry.s)), h('span', {class: 'kind'}, catalogue.types[entry.k])),
            here ? h('span', {class: 'round here', title: 'Dans mes partitions'}, icon('done'))
                : h('button', {type: 'button', id: `take-${entry.i}`, class: 'round', disabled: busy, title: 'Télécharger sans ouvrir', 'aria-label': `Télécharger ${entry.t}`, onclick: () => void this.take(catalogue, entry, false)}, icon(busy ? 'wait' : 'download')));
    }
    private async take(catalogue: Catalogue, entry: Entry, open: boolean) {
        let id = localId(entry);
        if (!this.pieces.some((p) => p.id === id)) {
            this.busy.add(entry.i);
            this.render();
            try {
                id = await download(catalogue, entry);
                this.pieces = await studio.pieces();
                if (!open) this.actions.tell(`« ${entry.t} » est dans vos partitions.`, 'good');
            } catch (error) {
                if ((error as Error).message) this.actions.tell((error as Error).message, 'error');
                open = false;
            }
            this.busy.delete(entry.i);
            this.render();
        }
        if (open) await this.leave(this.actions.open(id));
    }

    // ----- the exercises --------------------------------------------------------------------------------------------------

    private exercises(): Node[] {
        const levels = ['Notes voisines', 'Intervalles', 'Altérations'];
        return [h('div', {class: 'results exercises'},
            h('section', {}, h('h2', {}, 'Lire les notes'), h('p', {}, 'Huit mesures à déchiffrer, différentes à chaque fois.'),
                h('div', {class: 'table'}, ...[['Clé de sol', 0], ['Clé de fa', 1], ['Deux clés', 2]].flatMap(([name, clef]) => [h('span', {}, name as string),
                    ...levels.map((level, i) => h('button', {type: 'button', id: `reading-${clef}-${i + 1}`, 'aria-label': `${name}, ${level.toLowerCase()}`, onclick: () => void this.leave(this.actions.reading(clef as number, i + 1))}, level))]))),
            h('section', {}, h('h2', {}, 'Gammes'), h('p', {}, 'Sur deux octaves, avec les doigtés des deux mains.'),
                h('div', {class: 'keys-grid'}, ...scales.map(([key, name]) => h('button', {type: 'button', id: `scale-${key}`, onclick: () => void this.leave(this.actions.scale(key))}, name)))),
            h('section', {}, h('h2', {}, 'Accords brisés'), h('p', {}, 'La main gauche, en la mineur et en mi majeur : le geste d’accompagnement le plus courant de la musique romantique.'),
                h('div', {class: 'keys-grid'}, h('button', {type: 'button', id: 'chords', onclick: () => void this.leave(this.actions.chords())}, 'Travailler les accords'))))];
    }
}

/// The family name, by which composers are known and sorted.
function last(name: string) {
    if (name.includes('Strauss')) return 'Strauss fils';
    const particle = /(von Weber|van Beethoven)$/.exec(name);
    return particle ? particle[0].split(' ')[1] : name.slice(name.lastIndexOf(' ') + 1);
}
