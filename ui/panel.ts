// The side panel: the learning path, the pieces, the progress and the settings.
import type {Devices, Piece, Progress, Score} from './bridge';
import {h, percent, Segmented} from './dom';

export const stageNames = ['Écouter', 'Main droite', 'Main gauche', 'Mains ensemble', 'En rythme à 60 %', 'En rythme à 80 %', 'Au tempo', 'Au tempo, sans aide'];
const stageAims = ['Le passage est joué pour vous : repérez la mélodie et la pulsation.', 'La partition attend chaque note. L’application joue la main gauche.',
    'La partition attend chaque note. L’application joue la main droite.', 'Les deux mains, la partition vous attend.', 'La partition avance seule, lentement, avec le métronome.',
    'Plus vite, sans le nom des notes.', 'Au tempo de la partition.', 'La partition seule, comme sur un pupitre.'];
const ratings = ['', 'À revoir', 'Fragile', 'Correct', 'Solide'];

export interface Settings { zoom: number; continuous: boolean; french: boolean; full: boolean; onTimeWindow: number; countIn: boolean; accompany: boolean; repeats: boolean; progressive: boolean; autoStart: boolean }

export interface PanelActions {
    practise(passage: number, stage: number): void;
    practiseBars(first: number, last: number): void;
    open(id: string): void;
    reading(clefs: number, level: number): void;
    scale(key: string): void;
    chords(): void;
    import(file: File): void;
    change(settings: Partial<Settings>): void;
    output(id: number): void;
}

type Tab = 'path' | 'pieces' | 'progress' | 'settings';

export class Panel {
    readonly node: HTMLElement;
    private readonly body = h('div', {class: 'panel-body', role: 'tabpanel', tabindex: '0'});
    private readonly tabs = new Map<Tab, HTMLButtonElement>();
    private tab: Tab = 'path';
    private score: Score | null = null;
    private progress: Progress | null = null;
    private pieces: Piece[] = [];
    private devices: Devices | null = null;
    private opened = -1;     // the passage whose stages are listed
    private current = {passage: -1, stage: -1};

    constructor(private readonly actions: PanelActions, private readonly settings: () => Settings) {
        const names: [Tab, string][] = [['path', 'Parcours'], ['pieces', 'Morceaux'], ['progress', 'Progrès'], ['settings', 'Réglages']];
        const list = h('div', {class: 'tabs', role: 'tablist'}, ...names.map(([tab, text]) => {
            const button = h('button', {type: 'button', id: `tab-${tab}`, role: 'tab', onclick: () => { this.tab = tab; this.render(); }}, text);
            this.tabs.set(tab, button);
            return button;
        }));
        this.node = h('aside', {class: 'panel', 'aria-label': 'Travail'}, list, this.body);
    }

    show(changes: {score?: Score; progress?: Progress; pieces?: Piece[]; devices?: Devices; current?: {passage: number; stage: number}}) {
        if (changes.score) { this.score = changes.score; this.opened = -1; }
        if (changes.progress) this.progress = changes.progress;
        if (changes.pieces) this.pieces = changes.pieces;
        if (changes.devices) this.devices = changes.devices;
        if (changes.current) this.current = changes.current;
        this.render();
    }
    render() {
        for (const [tab, button] of this.tabs) button.setAttribute('aria-selected', String(tab === this.tab));
        const top = this.body.scrollTop, content = {path: () => this.path(), pieces: () => this.piecesList(), progress: () => this.history(), settings: () => this.settingsForm()}[this.tab]();
        this.body.replaceChildren(...content);
        this.body.scrollTop = top;
    }

    range(first: number, last: number) { return rangeName(this.score, first, last); }

    // ----- the learning path ----------------------------------------------------------------------------------------------

    private path(): Node[] {
        const p = this.progress;
        if (!p) return [];
        const solid = p.stages.filter((s, i) => p.validated[i] >= s.length).length;
        const nodes: Node[] = [this.advice(p)];
        nodes.push(h('p', {class: 'legend'}, `${solid} passage${solid > 1 ? 's' : ''} sur ${p.stages.length} acquis. Une étape est validée par deux passages réussis de suite.`));
        let part = '';
        const list = h('ol', {class: 'passages'});
        p.stages.forEach((stages, i) => {
            if (p.part[i] !== part) { part = p.part[i]; list.append(h('li', {class: 'part'}, `Partie ${part}`)); }
            const done = p.validated[i], complete = done >= stages.length, open = this.opened === i || this.current.passage === i;
            const dots = h('span', {class: 'dots', 'aria-hidden': 'true'}, ...Array.from(stages, (_, s) => h('i', {class: s < done ? 'done' : s === done ? 'next' : ''})));
            const status = complete ? dueText(p.dueDay[i]) : p.seen[i] ? stageNames[stages[done]] : 'À découvrir';
            list.append(h('li', {class: open ? 'passage open' : 'passage'},
                h('button', {type: 'button', id: `passage-${i}`, class: 'row', 'aria-expanded': String(open), onclick: () => { this.opened = open ? -1 : i; if (open) this.current.passage = -1; this.render(); }},
                    h('span', {class: 'name'}, this.range(p.first[i], p.last[i])), h('span', {class: 'status'}, status), dots),
                open && h('ol', {class: 'stages'}, ...Array.from(stages, (stage, s) => {
                    const current = this.current.passage === i && this.current.stage === stage;
                    return h('li', {}, h('button', {type: 'button', id: `stage-${i}-${stage}`, class: current ? 'stage current' : 'stage', title: stageAims[stage], onclick: () => this.actions.practise(i, stage)},
                        h('i', {class: s < done ? 'done' : ''}), stageNames[stage], s === p.streakAt[i] && p.streak[i] > 0 && h('small', {}, '1 sur 2')));
                }))));
        });
        nodes.push(list);
        return nodes;
    }

    private advice(p: Progress) {
        if (p.advicePassage < 0) return h('section', {class: 'advice'}, h('h2', {}, 'Tout est acquis pour aujourd’hui'),
            h('p', {}, 'Jouez le morceau entier, de mémoire si vous le souhaitez, ou revenez demain pour les révisions.'));
        const i = p.advicePassage, stage = p.adviceStage, where = this.range(p.first[i], p.last[i]);
        const why = ['Commencez par écouter ce passage.', stageAims[stage] ?? '', 'Ce passage est à réviser aujourd’hui.',
            'Vous l’avez travaillé un autre jour : reprenez l’étape précédente pour vérifier qu’elle a tenu.', ''][p.adviceReason];
        return h('section', {class: 'advice'}, h('small', {}, 'Maintenant'), h('h2', {}, `${where} : ${stageNames[stage].toLowerCase()}`), h('p', {}, why),
            h('button', {type: 'button', id: 'advised', class: 'primary', onclick: () => this.actions.practise(i, stage)}, 'Travailler ce passage'));
    }

    // ----- the pieces -----------------------------------------------------------------------------------------------------

    private piecesList(): Node[] {
        const file = h('input', {type: 'file', accept: '.musicxml,.xml,.mxl', class: 'hidden', tabindex: '-1', onchange: () => { if (file.files?.[0]) this.actions.import(file.files[0]); }});
        const choice = (text: string, detail: string, action: () => void, current = false) =>
            h('button', {type: 'button', id: `open-${text.toLowerCase().replaceAll(' ', '-')}`, class: current ? 'choice current' : 'choice', onclick: action}, h('span', {}, text), h('small', {}, detail));
        const levels = ['notes voisines', 'intervalles', 'altérations'];
        const scales: [string, string][] = [['C', 'Do majeur'], ['G', 'Sol majeur'], ['D', 'Ré majeur'], ['A', 'La majeur'], ['E', 'Mi majeur'], ['a', 'La mineur'], ['e', 'Mi mineur'], ['d', 'Ré mineur']];
        return [
            h('h3', {}, 'Partitions'), ...this.pieces.map((p) => choice(p.title, p.composer || (p.imported ? 'importée' : ''), () => this.actions.open(p.id), p.id === this.score?.id)),
            h('button', {type: 'button', class: 'secondary', onclick: () => file.click()}, 'Importer un fichier MusicXML'), file,
            h('p', {class: 'legend'}, 'Formats .musicxml, .xml et .mxl. Les doigtés du fichier sont affichés.'),
            h('h3', {}, 'Lecture de notes'), h('p', {class: 'legend'}, 'Une nouvelle ligne à chaque fois : huit mesures à déchiffrer.'),
            ...[['Clé de sol', 0], ['Clé de fa', 1], ['Deux clés', 2]].map(([name, clef]) => h('div', {class: 'line'}, h('span', {}, name as string),
                ...levels.map((level, i) => h('button', {type: 'button', id: `reading-${clef}-${i + 1}`, class: 'small', title: level, 'aria-label': `${name}, ${level}`, onclick: () => this.actions.reading(clef as number, i + 1)}, String(i + 1))))),
            h('h3', {}, 'Gammes doigtées'), h('div', {class: 'grid'}, ...scales.map(([key, name]) => h('button', {type: 'button', id: `scale-${name.replace(' ', '-')}`, class: 'small', onclick: () => this.actions.scale(key)}, name))),
            h('h3', {}, 'Pour Für Elise'), choice('Accords brisés de la main gauche', 'La mineur et mi majeur, le geste de tout le thème', () => this.actions.chords()),
        ];
    }

    // ----- the progress ---------------------------------------------------------------------------------------------------

    private history(): Node[] {
        const p = this.progress;
        if (!p) return [];
        const runs = Array.from(p.runTime, (time, i) => ({time, accuracy: p.runAccuracy[i], punctuality: p.runPunctuality[i], speed: p.runSpeed[i], offset: p.runMeanOffset[i],
            range: this.range(p.runFirst[i], p.runLast[i]), mode: p.runMode[i], rating: p.runRating[i]})).filter((r) => r.mode !== 0);
        if (!runs.length) return [h('p', {class: 'empty'}, 'Jouez un passage en entier : sa justesse et sa régularité apparaîtront ici.')];
        const rhythm = runs.filter((r) => r.mode === 1).slice(-10), offset = rhythm.reduce((sum, r) => sum + r.offset, 0) / (rhythm.length || 1);
        const recent = runs.slice(-10), mean = recent.reduce((sum, r) => sum + r.accuracy, 0) / recent.length;
        const rated = runs.filter((r) => r.rating > 0).slice(-10), gap = rated.reduce((sum, r) => sum + (r.rating - 1) / 3 - Math.max(0, (r.accuracy - .7) / .3), 0) / (rated.length || 1);
        const nodes: Node[] = [
            h('div', {class: 'tiles'}, tile(percent(mean), 'justesse, 10 derniers passages'),
                tile(rhythm.length ? `${Math.abs(Math.round(offset * 1000))} ms` : '–', rhythm.length ? (Math.abs(offset) < .015 ? 'en moyenne, sur le temps' : offset > 0 ? 'de retard en moyenne' : 'd’avance en moyenne') : 'décalage, en rythme')),
            h('h3', {}, 'Justesse des derniers passages'), accuracyChart(runs.slice(-40)),
        ];
        if (rated.length >= 3 && Math.abs(gap) > .25) nodes.push(h('p', {class: 'note'}, gap > 0 ? 'Vous vous jugez plutôt mieux que vos résultats : réécoutez-vous avant de passer à la suite.' : 'Vous êtes plus sévère que vos résultats : vous pouvez avancer avec confiance.'));
        if (p.weakBar.length) nodes.push(h('h3', {}, 'Mesures à travailler'), ...Array.from(p.weakBar, (bar, i) => h('button', {type: 'button', class: 'choice', onclick: () => this.actions.practiseBars(Math.max(0, bar - 1), bar)},
            h('span', {}, barName(`${this.score?.barNumber[bar] ?? ''}`)), h('small', {}, `${percent(p.weakRate[i])} d’erreurs`))));
        const when = new Intl.DateTimeFormat('fr', {day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit'});
        nodes.push(h('details', {}, h('summary', {}, 'Tous les passages joués'), h('table', {}, h('thead', {}, h('tr', {}, ...['Quand', 'Passage', 'Tempo', 'Justesse', 'Avis'].map((t) => h('th', {scope: 'col'}, t)))),
            h('tbody', {}, ...runs.slice().reverse().map((r) => h('tr', {}, h('td', {}, when.format(r.time * 1000)), h('td', {}, r.range), h('td', {}, r.mode === 1 ? percent(r.speed) : 'attente'),
                h('td', {}, percent(r.accuracy)), h('td', {}, ratings[r.rating])))))));
        return nodes;
    }

    // ----- the settings ---------------------------------------------------------------------------------------------------

    private settingsForm(): Node[] {
        const s = this.settings(), d = this.devices;
        const toggle = (key: keyof Settings, text: string, detail = '') => h('label', {class: 'toggle'},
            h('input', {type: 'checkbox', checked: Boolean(s[key]), onchange: (e: Event) => this.actions.change({[key]: (e.target as HTMLInputElement).checked})}), h('span', {}, text, detail && h('small', {}, detail)));
        const segmented = <T extends string | number>(name: string, label: string, value: T, choices: {value: T; text: string}[], change: (v: T) => void) => {
            const control = new Segmented(label, name, choices, change);
            control.show(value);
            return h('div', {class: 'field'}, h('span', {}, label), control.node);
        };
        const output = h('select', {id: 'output', onchange: () => this.actions.output(Number(output.value))},
            ...Array.from(d?.outputIds ?? [], (id, i) => h('option', {value: id, selected: d!.chosen === id}, d!.outputs[i])),
            h('option', {value: 0, selected: d?.chosen === 0}, 'Ce Mac (piano de synthèse)'), h('option', {value: -1, selected: d?.chosen === -1}, 'Aucun son'));
        return [
            h('h3', {}, 'Piano'), h('p', {class: 'legend'}, d?.inputs.length ? `L’application écoute : ${d.inputs.join(', ')}.` : 'Aucun piano n’est branché. Il sera reconnu dès que vous le brancherez.'),
            h('label', {class: 'field', for: 'output'}, h('span', {}, 'L’application joue sur'), output),
            h('h3', {}, 'Travail'), toggle('autoStart', 'Démarrer à la première note', 'En attente ou en rythme, jouez la première note attendue : elle lance le passage, sans décompte. Après une pause, la note suivante le reprend.'),
            toggle('repeats', 'Jouer les reprises'), toggle('countIn', 'Une mesure de décompte'), toggle('accompany', 'Jouer l’autre main'),
            toggle('progressive', 'Tempo progressif', 'En boucle et en rythme : 5 % plus vite quand c’est réussi, 10 % plus lent quand trop de notes manquent.'),
            segmented('precision', 'Précision du rythme', s.onTimeWindow, [{value: .11, text: 'Souple'}, {value: .07, text: 'Normale'}, {value: .045, text: 'Stricte'}], (onTimeWindow) => this.actions.change({onTimeWindow})),
            h('h3', {}, 'Affichage'), segmented('layout', 'Partition', s.continuous ? 1 : 0, [{value: 0, text: 'En pages'}, {value: 1, text: 'En ligne'}], (v) => this.actions.change({continuous: v === 1})),
            segmented('size', 'Taille', s.zoom, [{value: .8, text: 'Petite'}, {value: 1, text: 'Moyenne'}, {value: 1.3, text: 'Grande'}], (zoom) => this.actions.change({zoom})),
            segmented('names', 'Noms des notes', s.french ? 1 : 0, [{value: 1, text: 'Do ré mi'}, {value: 0, text: 'C D E'}], (v) => this.actions.change({french: v === 1})),
            toggle('full', 'Clavier entier de 88 touches'),
            h('h3', {}, 'Raccourcis'), h('dl', {class: 'keys'}, ...[['Espace', 'Lecture et pause'], ['← →', 'Mesure précédente, suivante'], ['Entrée', 'Revenir au début'], ['Q à M', 'Touches blanches depuis le do'], ['Z E  T Y U', 'Touches noires'], ['W X', 'Octave plus bas, plus haut']]
                .flatMap(([k, v]) => [h('dt', {}, k), h('dd', {}, v)])),
        ];
    }
}

/** Bar 0 is the upbeat: nobody counts it as a bar. */
export const barName = (number: string) => number === '0' ? 'Levée' : `Mesure ${number}`;

export function rangeName(score: Score | null, first: number, last: number) {
    if (!score) return '';
    if (first <= 0 && last >= score.barNumber.length - 1) return 'Tout le morceau';
    const from = score.barNumber[first] === '0' && last > first ? score.barNumber[first + 1] : score.barNumber[first], to = score.barNumber[last];
    return from === to ? barName(`${from}`) : `Mesures ${from} à ${to}`;
}

const dueText = (days: number) => days <= 0 ? 'À réviser' : days === 1 ? 'Révision demain' : `Révision dans ${days} jours`;
const tile = (value: string, text: string) => h('div', {class: 'tile'}, h('strong', {}, value), h('span', {}, text));

/// The accuracy of each run, from the oldest: one line, whose points say more when they are pointed at.
function accuracyChart(runs: {time: number; accuracy: number; range: string; mode: number; speed: number}[]) {
    const ns = 'http://www.w3.org/2000/svg', width = 300, height = 130, left = 34, bottom = 112, top = 10;
    const svg = document.createElementNS(ns, 'svg');
    svg.setAttribute('viewBox', `0 0 ${width} ${height}`);
    svg.setAttribute('class', 'chart');
    svg.setAttribute('role', 'img');
    svg.setAttribute('aria-label', `Justesse des ${runs.length} derniers passages, le dernier à ${percent(runs[runs.length - 1].accuracy)}`);
    const add = (name: string, attributes: Record<string, string | number>, text = '') => {
        const node = document.createElementNS(ns, name);
        for (const [k, v] of Object.entries(attributes)) node.setAttribute(k, String(v));
        node.textContent = text;
        svg.append(node);
        return node;
    };
    const floor = Math.min(.5, Math.floor(Math.min(...runs.map((r) => r.accuracy)) * 4) / 4);
    const x = (i: number) => runs.length === 1 ? (left + width - 10) / 2 : left + 8 + i * (width - left - 22) / (runs.length - 1), y = (v: number) => bottom - (v - floor) / (1 - floor) * (bottom - top);
    for (const v of [floor, (1 + floor) / 2, 1]) { add('line', {class: 'grid-line', x1: left, x2: width - 6, y1: y(v), y2: y(v)}); add('text', {x: left - 5, y: y(v) + 3.5, 'text-anchor': 'end'}, percent(v)); }
    if (runs.length > 1) add('polyline', {class: 'series', points: runs.map((r, i) => `${x(i)},${y(r.accuracy)}`).join(' ')});
    const dot = add('circle', {class: 'dot', r: 4.5, cx: x(runs.length - 1), cy: y(runs[runs.length - 1].accuracy)});
    const caption = h('p', {class: 'legend chart-caption'});
    const show = (i: number) => {
        dot.setAttribute('cx', String(x(i)));
        dot.setAttribute('cy', String(y(runs[i].accuracy)));
        caption.textContent = `${percent(runs[i].accuracy)} : ${runs[i].range.toLowerCase()}, ${runs[i].mode === 1 ? `en rythme à ${percent(runs[i].speed)}` : 'en attente'}, ${new Intl.DateTimeFormat('fr', {day: 'numeric', month: 'long'}).format(runs[i].time * 1000)}`;
    };
    show(runs.length - 1);
    svg.addEventListener('pointermove', (e) => {
        const box = svg.getBoundingClientRect(), at = (e.clientX - box.left) / box.width * width;
        show(runs.reduce((best, _, i) => Math.abs(x(i) - at) < Math.abs(x(best) - at) ? i : best, 0));
    });
    svg.addEventListener('pointerleave', () => show(runs.length - 1));
    return h('figure', {}, svg, caption);
}
