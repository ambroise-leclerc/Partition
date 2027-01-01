// Partition: the page. C++ holds the time and judges; the page shows, and asks.
import './style.css';
import {onFailure, studio, toDevices, toJudgements, toReport, toState, type Devices, type Report, type Request, type Score, type State, type Timeline} from './bridge';
import {Cascade} from './cascade';
import {h, icon, percent, Segmented} from './dom';
import {Library} from './library';
import {Mode, Verdict} from './music';
import {barName, Panel, rangeName, stageNames, type Settings} from './panel';
import {ScoreSheet} from './score';

const Aid = {all: 0, noNames: 1, scoreOnly: 2, byHeart: 3} as const;
const helpAfterErrors = 2, helpAfterSeconds = 5;      // when the hints are hidden, they come back by themselves

const defaults: Settings = {zoom: 1, continuous: false, french: true, full: false, onTimeWindow: .07, countIn: true, accompany: true, repeats: false, progressive: false, autoStart: true, stretch: 1.4};
const remembered = (): Settings => { try { return {...defaults, ...JSON.parse(localStorage.getItem('partition.settings') ?? '{}')}; } catch { return defaults; } };

let settings = remembered();
let score: Score | null = null;
let line: Timeline | null = null;
let devices: Devices | null = null;
let aid: number = Aid.all;
let request: Request = {first: 0, last: 0, mode: Mode.wait, right: true, left: true, speed: .7, loop: false, metronome: false, accompany: true, countIn: true, repeats: false,
    progressive: false, stage: -1, onTimeWindow: .07, autoStart: true};
let passage = -1;                                      // of the learning path
let state: State = {mode: Mode.wait, running: false, waiting: false, position: 0, ticksPerSecond: 0, limit: 0, speed: 1};
let stateAt = 0, shown = 0, errorsHere = 0, waitingSince = 0, awaitedAt = -1, faultsByHand = [0, 0];

// ----- the page -----------------------------------------------------------------------------------------------------------

const scoreView = h('section', {class: 'score', 'aria-label': 'Partition', tabindex: '-1'});
const keyboard = h('div', {class: 'cascade', role: 'img', 'aria-label': 'Notes à venir et clavier du piano'});
const sheet = new ScoreSheet(scoreView);
const cascade = new Cascade(keyboard);
const toasts = h('div', {class: 'toasts', role: 'status'});
const card = h('section', {class: 'card', hidden: true, 'aria-live': 'polite'});
const title = h('h1', {}), where = h('p', {}), composer = h('span', {class: 'composer'}), device = h('span', {class: 'device'});
const beat = h('i', {class: 'beat', 'aria-hidden': 'true'});

const playButton = h('button', {type: 'button', id: 'play', class: 'play', onclick: () => void toggle()});
const mode = new Segmented<number>('Mode', 'mode', [
    {value: Mode.listen, text: 'Écouter', title: 'L’application joue le passage'},
    {value: Mode.wait, text: 'Attente', title: 'La partition attend que vous jouiez les bonnes touches'},
    {value: Mode.rhythm, text: 'Rythme', title: 'La partition avance seule, au tempo choisi'},
], (value) => void change({mode: value, speed: value === Mode.listen ? 1 : request.speed}));
const hands = new Segmented<string>('Mains', 'hands', [
    {value: 'left', text: 'Gauche', className: 'left-hand'}, {value: 'both', text: 'Les deux'}, {value: 'right', text: 'Droite', className: 'right-hand'},
], (value) => void change({right: value !== 'left', left: value !== 'right'}));
const aids = h('select', {id: 'aids', 'aria-label': 'Aides', onchange: () => setAid(Number(aids.value))},
    ...['Toutes les aides', 'Sans le nom des notes', 'Partition seule', 'De mémoire'].map((text, value) => h('option', {value}, text)));
const tempo = h('input', {type: 'range', min: 30, max: 120, step: 5, 'aria-label': 'Tempo', oninput: () => setTempo(Number(tempo.value) / 100)});
const tempoText = h('output', {class: 'tempo'});
const loop = h('button', {type: 'button', id: 'loop', class: 'icon-button', title: 'Boucle', 'aria-label': 'Boucle', onclick: () => option({loop: !request.loop})}, icon('loop'));
const metronome = h('button', {type: 'button', id: 'metronome', class: 'icon-button', title: 'Métronome', 'aria-label': 'Métronome', onclick: () => option({metronome: !request.metronome})}, icon('metronome'));
const selection = h('button', {type: 'button', class: 'selection', title: 'Revenir au morceau entier', onclick: () => void select(0, (score?.barNumber.length ?? 1) - 1)});

const panel = new Panel({
    practise: (p, stage) => { closeOnSmall(); void practise(p, stage); },
    practiseBars: (first, last) => { closeOnSmall(); void practiseBars(first, last); },
    change: (changes) => void changeSettings(changes),
    output: (id) => void studio.chooseOutput(id),
}, () => settings);
const library = new Library({
    open: (id) => openPiece(studio.open(id)),
    reading: (clefs, level) => openPiece(studio.openReading(clefs, level, crypto.getRandomValues(new Uint32Array(1))[0])),
    scale: (key) => openPiece(studio.openScale(key)),
    chords: () => openPiece(studio.openBrokenChords()),
    import: (file) => importFile(file),
    tell: (message, kind) => toast(message, kind),
});

const small = matchMedia('(max-width: 999px)');          // the panel then comes over the score instead of beside it (style.css)
const panelButton = h('button', {type: 'button', id: 'panel', class: 'icon-button', title: 'Parcours, progrès et réglages', 'aria-label': 'Parcours, progrès et réglages', onclick: () => showPanel(!app.classList.contains('with-panel'))}, icon('panel'));
const optionsButton = h('button', {type: 'button', id: 'options', class: 'icon-button options-button', title: 'Mains, tempo et aides', 'aria-label': 'Mains, tempo et aides', 'aria-expanded': 'false', onclick: () => showOptions(!app.classList.contains('with-options'))}, icon('sliders'));
const app = h('main', {class: 'app'},
    h('header', {class: 'bar'},
        h('button', {type: 'button', id: 'library', class: 'library-button', title: 'Bibliothèque', 'aria-label': 'Bibliothèque', onclick: () => void library.open()}, icon('library'), h('span', {}, 'Bibliothèque')),
        h('div', {class: 'title'}, title, where),
        h('div', {class: 'transport'}, h('button', {type: 'button', id: 'start', class: 'icon-button', title: 'Revenir au début (Entrée)', 'aria-label': 'Revenir au début', onclick: () => void toStart()}, icon('start')), playButton, mode.node, optionsButton),
        h('div', {class: 'tools'}, hands.node, h('label', {class: 'tempo-field'}, tempo, tempoText), h('div', {class: 'pair'}, beat, metronome, loop), aids),
        device, panelButton),
    h('div', {class: 'stage'}, scoreView, keyboard, card), h('div', {class: 'shade', onclick: () => { showPanel(false); showOptions(false); }}), panel.node, library.node, toasts);
document.body.append(app);
const viewport = document.querySelector('meta[name=viewport]') ?? document.head.appendChild(h('meta', {name: 'viewport'}));
viewport.setAttribute('content', 'width=device-width, initial-scale=1, viewport-fit=cover');     // the page keeps clear of the rounded corners itself

function showPanel(on: boolean) {
    app.classList.toggle('with-panel', on);
    if (on) app.classList.remove('with-options');
    panelButton.setAttribute('aria-pressed', String(on));
}
function showOptions(on: boolean) {
    app.classList.toggle('with-options', on);
    optionsButton.setAttribute('aria-expanded', String(on));
}
const closeOnSmall = () => { if (small.matches) showPanel(false); };
showPanel(!small.matches);
small.addEventListener('change', () => showPanel(!small.matches));

// A file dropped anywhere is imported.
addEventListener('dragover', (e) => { e.preventDefault(); app.classList.add('dropping'); });
addEventListener('dragleave', (e) => { if (!e.relatedTarget) app.classList.remove('dropping'); });
addEventListener('drop', (e) => { e.preventDefault(); app.classList.remove('dropping'); const file = e.dataTransfer?.files[0]; if (file) void importFile(file).then(() => library.close()); });

function toast(text: string, kind = '') {
    const node = h('p', {class: `toast ${kind}`}, text);
    toasts.append(node);
    setTimeout(() => node.remove(), 6000);
}
onFailure((message) => toast(message, 'error'));

// ----- what is practised --------------------------------------------------------------------------------------------------

/// The tempo of the place where the music is, at the chosen speed.
function showTempo() {
    tempoText.textContent = `${percent(request.speed)}${line ? ` · ♩ = ${Math.round(cascade.tempoAt(shown) * request.speed)}` : ''}`;
}
let tempoShown = 0;

function showControls() {
    const listening = request.mode === Mode.listen;
    mode.show(request.mode);
    hands.show(request.right && request.left ? 'both' : request.right ? 'right' : 'left');
    hands.node.classList.toggle('off', listening);
    tempo.value = String(Math.round(request.speed * 100));
    showTempo();
    loop.setAttribute('aria-pressed', String(request.loop));
    metronome.setAttribute('aria-pressed', String(request.metronome));
    aids.value = String(aid);
    const whole = !score || (request.first === 0 && request.last === score.barNumber.length - 1);
    selection.replaceChildren(rangeName(score, request.first, request.last), whole ? '' : icon('close'));
    selection.disabled = whole;
    where.replaceChildren(composer, selection, request.stage >= 0 ? h('span', {class: 'stage-name'}, `Étape : ${stageNames[request.stage].toLowerCase()}`) : '');
    playButton.replaceChildren(icon(state.running ? 'pause' : 'play'));
    playButton.setAttribute('aria-label', state.running ? 'Pause' : 'Lecture');
    playButton.title = state.running ? 'Pause (Espace)' : `Lecture (Espace)${request.autoStart && !listening ? ', ou jouez la première note' : ''}`;
}

async function prepare(keepPlace = false) {
    const place = keepPlace ? state.position : 0;
    const next = await studio.prepare(request);
    if (!next) return;
    line = next;
    state = {...state, mode: request.mode, running: false, waiting: false, position: next.start};
    shown = next.start;
    faultsByHand = [0, 0];
    card.hidden = true;
    cascade.setTimeline(next);
    sheet.setTimeline(next);
    if (place > 0 && place < next.length) await studio.seek(place);
    showControls();
}

/// A change of the way to practise. It leaves the stage of the learning path.
async function change(changes: Partial<Request>) {
    request = {...request, ...changes, stage: -1};
    await prepare(true);
    panel.show({current: {passage: -1, stage: -1}});
}
function option(changes: Partial<Request>) {
    request = {...request, ...changes};
    void studio.setOptions(request);
    showControls();
}
function setTempo(speed: number) {
    request = {...request, speed};
    void studio.setSpeed(speed);
    showControls();
}
function setAid(level: number) {
    aid = level;
    app.classList.toggle('score-only', level >= Aid.scoreOnly);
    cascade.setOptions({falling: level < Aid.scoreOnly, names: level === Aid.all, hints: level < Aid.scoreOnly});
    sheet.setByHeart(level === Aid.byHeart);
    showControls();
}
async function select(first: number, last: number) { await change({first, last}); await prepare(); }

async function practise(p: number, stage: number) {
    const asked = await studio.requestFor(p, stage);
    if (!asked) return;
    passage = p;
    request = {...asked, countIn: settings.countIn, onTimeWindow: settings.onTimeWindow, autoStart: settings.autoStart, loop: false};
    setAid((await studio.aidFor(stage)) ?? Aid.all);
    await prepare();
    panel.show({current: {passage: p, stage}});
    sheet.resume();
}
async function practiseBars(first: number, last: number) {
    request = {...request, first, last, loop: true, stage: -1, mode: request.mode === Mode.listen ? Mode.wait : request.mode};
    await prepare();
}

/// The staves are smaller on a telephone: two bars a line at least when it stands, both staves in sight when it lies.
const zoom = () => settings.zoom * Math.min(scoreView.clientWidth < 700 ? .74 : 1, Math.max(.5, scoreView.clientHeight / 230));
async function engrave() { if (score) { sheet.french = settings.french; await sheet.engrave(score, zoom(), settings.continuous); if (line) sheet.setTimeline(line); } }

async function openPiece(opening: Promise<Score | undefined>) {
    const opened = await opening;
    if (!opened) return;
    score = opened;
    line = null;
    passage = -1;
    title.textContent = title.title = opened.title;
    composer.textContent = opened.composer;
    library.show({current: opened.id});
    document.title = `${opened.title} · Partition`;
    cascade.setScore(opened);
    sheet.french = settings.french;
    await sheet.engrave(opened, zoom(), settings.continuous);
    request = {...request, ...fromSettings(), first: 0, last: opened.barNumber.length - 1, stage: -1};
    await prepare();
    panel.show({score: opened, current: {passage: -1, stage: -1}});
    await refreshProgress();
}
async function importFile(file: File) {
    const id = await studio.import(file.name, new Uint8Array(await file.arrayBuffer()));
    if (!id) return;
    library.show({pieces: await studio.pieces()});
    await openPiece(studio.open(id));
}
async function refreshProgress() {
    const progress = await studio.progress();
    if (!progress) return;
    panel.show({progress});
    sheet.setWeakBars(Array.from(progress.weakBar, (bar, i) => ({bar, rate: progress.weakRate[i]})));
}

const fromSettings = () => ({countIn: settings.countIn, accompany: settings.accompany, repeats: settings.repeats, progressive: settings.progressive, onTimeWindow: settings.onTimeWindow, autoStart: settings.autoStart});
async function changeSettings(changes: Partial<Settings>) {
    settings = {...settings, ...changes};
    try { localStorage.setItem('partition.settings', JSON.stringify(settings)); } catch { /* the settings last until the window closes */ }
    cascade.setOptions({french: settings.french, full: settings.full, stretch: settings.stretch});
    if ('zoom' in changes || 'continuous' in changes) await engrave();
    if ('repeats' in changes || 'accompany' in changes || 'countIn' in changes) { request = {...request, ...fromSettings()}; await prepare(); }
    else option(fromSettings());
    panel.render();
}

// ----- playing ------------------------------------------------------------------------------------------------------------

async function toggle() {
    if (state.running) return studio.pause();
    card.hidden = true;
    sheet.resume();
    if (state.mode === Mode.replay || state.position >= (line?.length ?? 0)) { sheet.clear(); cascade.clear(); }
    await studio.play();
}
async function toStart() {
    sheet.clear();
    cascade.clear();
    sheet.resume();
    await studio.seek(0);
}
function step(direction: number) {
    if (!line) return;
    let v = 0;
    while (v + 1 < line.visitAt.length && line.visitAt[v + 1] <= state.position) ++v;
    sheet.resume();
    void studio.seek(line.visitAt[Math.max(0, Math.min(line.visitAt.length - 1, v + direction))]);
}
sheet.onSeek = (tick) => void studio.seek(tick);
sheet.onSelect = (first, last) => void select(first, last);
cascade.onKey = (pitch, velocity) => void studio.key(pitch, velocity);

/// The events that the learner plays next: the ones waited for, or the first still to come.
function next(): number[] {
    if (!line || state.mode === Mode.listen || state.mode === Mode.replay) return [];
    const from = state.mode === Mode.rhythm ? shown - 40 : state.waiting ? state.limit : shown - 1, found: number[] = [];
    for (let e = 0; e < line.at.length; ++e) {
        if (!line.mine[e] || line.at[e] < from || cascade.judged(e)) continue;
        if (found.length && line.at[e] !== line.at[found[0]]) break;
        found.push(e);
    }
    return found;
}

/// The hands are on the piano: nobody touches the screen, which must stay on while the music plays.
let awake: WakeLockSentinel | null = null;
async function stayAwake(on: boolean) {
    try {
        if (on && (!awake || awake.released)) awake = await navigator.wakeLock.request('screen');
        else if (!on) { await awake?.release(); awake = null; }
    } catch { /* this system does not offer it, or the page is hidden */ }
}
document.addEventListener('visibilitychange', () => { if (!document.hidden) void stayAwake(state.running); });

globalThis.partition = {
    onState: (values) => {
        const now = toState(values), before = state;
        if (now.mode !== Mode.replay && now.position < before.position - 60 && before.mode !== Mode.replay) { sheet.clear(); cascade.clear(); }     // a new pass of the loop, or a step back
        if (now.mode === Mode.replay && before.mode !== Mode.replay) { sheet.clear(); cascade.clear(); }
        if (now.running && !before.running && now.mode !== Mode.replay) { card.hidden = true; sheet.resume(); }      // the learner's first note may have started it
        state = now;
        stateAt = performance.now();
        if (!now.running) shown = now.position;
        if (now.running !== before.running || now.speed !== request.speed) {
            if (now.mode !== Mode.replay) request.speed = now.speed;
            showControls();
        }
        if (now.running !== before.running) void stayAwake(now.running);
        app.classList.toggle('running', now.running);
    },
    onJudgements: (values) => {
        const judgements = toJudgements(values);
        cascade.judge(judgements);
        sheet.judge(judgements, state.mode);
        for (let i = 0; i < judgements.verdict.length; ++i) {
            const verdict = judgements.verdict[i], event = judgements.event[i];
            if (verdict === Verdict.wrong) ++errorsHere;
            if (verdict !== Verdict.missed) sheet.holdVerdict(judgements.pitch[i], verdict);
            if (verdict === Verdict.wrong || verdict === Verdict.missed) ++faultsByHand[event >= 0 ? line!.hand[event] : judgements.pitch[i] >= 60 ? 0 : 1];
        }
    },
    onKey: (pitch, velocity, who) => {
        cascade.hold(pitch, velocity, who);
        if (who === 0) sheet.hold(pitch, velocity > 0);
    },
    onPedal: () => {},
    onBeat: (strong) => {
        beat.className = 'beat';
        void beat.offsetWidth;        // starts the animation again
        beat.classList.add(strong ? 'strong' : 'weak');
    },
    onReport: (values) => { void finish(toReport(values)); },
    onDevices: (values) => showDevices(toDevices(values)),
};

function showDevices(now: Devices) {
    if (devices && now.inputs.length > devices.inputs.length) toast(`${now.inputs.filter((i) => !devices!.inputs.includes(i)).join(', ') || 'Piano'} : connecté.`);
    if (devices && now.inputs.length < devices.inputs.length) toast('Le piano a été débranché.');
    devices = now;
    device.textContent = now.inputs[0] ?? 'Aucun piano';
    device.classList.toggle('connected', now.inputs.length > 0);
    device.title = now.inputs.length ? `Piano connecté : ${now.inputs.join(', ')}` : 'Branchez votre piano, ou jouez sur l’écran ou avec les touches de l’ordinateur';
    panel.show({devices: now});
}

// ----- after a run --------------------------------------------------------------------------------------------------------

async function finish(report: Report) {
    if (report.mode === Mode.listen) {
        if (request.stage >= 0) await suggestNext('Vous l’avez écouté. À vous maintenant.');
        await refreshProgress();
        return;
    }
    if (request.loop) {        // the loop goes on: a word is enough
        toast(`Justesse ${percent(report.accuracy)}${report.mode === Mode.rhythm ? `, sur le temps ${percent(report.punctuality)}, tempo ${percent(report.speed)}` : ''}`, report.success ? 'good' : '');
        await refreshProgress();
        return;
    }
    // The learner judges first: comparing it with the result is part of learning to listen to oneself.
    const choices = ['À revoir', 'Fragile', 'Correct', 'Solide'];
    card.replaceChildren(h('h2', {}, 'Qu’en pensez-vous ?'), h('p', {}, 'Jugez ce que vous venez de jouer avant de voir le résultat.'),
        h('div', {class: 'actions'}, ...choices.map((text, i) => h('button', {type: 'button', id: `rate-${i + 1}`, onclick: async () => { await studio.rate(i + 1); showReport(report, i + 1); await refreshProgress(); }}, text)),
            h('button', {type: 'button', class: 'quiet', onclick: async () => { showReport(report, 0); await refreshProgress(); }}, 'Voir le résultat')));
    card.hidden = false;
}

function showReport(report: Report, rating: number) {
    const rhythm = report.mode === Mode.rhythm, offset = Math.round(report.meanOffset * 1000);
    const measure = (value: string, text: string) => h('div', {class: 'tile'}, h('strong', {}, value), h('span', {}, text));
    const bars = h('div', {class: 'bars'}, ...Array.from(report.bar, (bar, i) => {
        const errors = report.barExpected[i] - report.barHit[i] + report.barWrong[i], number = score?.barNumber[bar] ?? '';
        return h('button', {type: 'button', class: errors === 0 ? 'clean' : errors < 3 ? 'some' : 'many', title: errors ? `${barName(`${number}`)} : ${errors} erreur${errors > 1 ? 's' : ''}. La travailler en boucle` : `${barName(`${number}`)} : sans erreur`,
            onclick: () => void practiseBars(bar, bar)}, number, errors > 0 && h('small', {}, `${errors} err.`));
    }));
    const level = report.accuracy >= .98 ? 4 : report.accuracy >= .92 ? 3 : report.accuracy >= .8 ? 2 : 1;
    const comparison = !rating ? '' : rating === level ? 'Votre jugement rejoint le résultat.' : rating > level ? 'Le résultat est un peu en dessous de votre impression : réécoutez-vous.' : 'C’est mieux que vous ne le pensiez.';
    const parts: (Node | string | false)[] = [
        h('button', {type: 'button', class: 'icon-button close', 'aria-label': 'Fermer', onclick: () => { card.hidden = true; }}, icon('close')),
        h('h2', {}, report.success ? 'Passage réussi' : `${report.hit} notes justes sur ${report.expected}`),
        h('div', {class: 'tiles'}, measure(percent(report.accuracy), `justesse${report.wrong ? `, ${report.wrong} fausse${report.wrong > 1 ? 's' : ''} note${report.wrong > 1 ? 's' : ''}` : ''}`),
            rhythm ? measure(percent(report.punctuality), 'des notes sur le temps') : measure(`${report.hesitation.toFixed(1).replace('.', ',')} s`, 'd’hésitation'),
            rhythm && measure(`${Math.abs(offset)} ms`, Math.abs(offset) < 15 ? 'd’écart, sans tendance' : offset > 0 ? 'de retard en moyenne' : 'd’avance en moyenne')),
        comparison && h('p', {}, comparison),
        report.bar.length > 1 && h('div', {}, h('small', {}, 'Erreurs par mesure'), bars),
        h('div', {class: 'actions'}, ...followUp(report), report.canReplay && h('button', {type: 'button', id: 'replay', onclick: () => { card.hidden = true; void studio.replay(); }}, 'Me réécouter')),
    ];
    card.replaceChildren(...parts.filter((part) => part !== false && part !== '') as Node[]);
    card.hidden = false;
}

function followUp(report: Report): HTMLElement[] {
    const again = h('button', {type: 'button', onclick: () => void replayFromStart()}, 'Rejouer');
    const main = (text: string, action: () => void) => h('button', {type: 'button', id: 'follow-up', class: 'primary', onclick: action}, text);
    switch (report.followUp) {
        case 1: return [main('Encore une fois pour valider', () => void replayFromStart())];
        case 2: case 3: return [main(report.followUp === 2 ? 'Étape suivante' : 'Passage suivant', () => void suggestNext('')), again];
        case 4: return [main('Ralentir et rejouer', () => { setTempo(Math.max(.3, Math.round((request.speed - .15) * 20) / 20)); void replayFromStart(); }), again];
        case 5: { const right = faultsByHand[0] >= faultsByHand[1]; return [main(`Main ${right ? 'droite' : 'gauche'} seule`, () => void change({right, left: !right}).then(() => prepare())), again]; }
        case 6: return [main(`${rangeName(score, report.focusFirst, report.focusLast)} en boucle`, () => void practiseBars(report.focusFirst, report.focusLast)), again];
        default: return [main('Rejouer', () => void replayFromStart())];
    }
}
async function replayFromStart() { card.hidden = true; await prepare(); await toggle(); }

/// Goes on along the path: the next stage of the passage, or what is advised.
async function suggestNext(message: string) {
    const progress = await studio.progress();
    if (!progress) return;
    const p = passage >= 0 && progress.validated[passage] < progress.stages[passage].length ? passage : progress.advicePassage;
    if (p < 0) return;
    const stage = p === passage ? progress.stages[p][progress.validated[p]] : progress.adviceStage;
    await practise(p, stage);
    toast(`${message} ${rangeName(score, request.first, request.last)} : ${stageNames[stage].toLowerCase()}.`.trim());
}

// ----- the keys of the computer ------------------------------------------------------------------------------------------------

const pianoKeys: Record<string, number> = {KeyA: 0, KeyW: 1, KeyS: 2, KeyE: 3, KeyD: 4, KeyF: 5, KeyT: 6, KeyG: 7, KeyY: 8, KeyH: 9, KeyU: 10, KeyJ: 11, KeyK: 12, KeyO: 13, KeyL: 14, KeyP: 15, Semicolon: 16};
let octave = 5;
const pressed = new Map<string, number>();
const release = (code: string) => { const pitch = pressed.get(code); if (pitch !== undefined) { pressed.delete(code); void studio.key(pitch, 0); } };
addEventListener('keydown', (e) => {
    const target = e.target as HTMLElement, typing = target.matches?.('input:not([type=checkbox]), select, textarea');
    if (e.metaKey || e.ctrlKey || e.altKey || typing || library.isOpen) return;
    const onButton = target.matches?.('button, summary, input');
    const actions: Record<string, () => void> = {Space: () => void toggle(), ArrowLeft: () => step(-1), ArrowRight: () => step(1), KeyZ: () => { octave = Math.max(2, octave - 1); }, KeyX: () => { octave = Math.min(8, octave + 1); },
        Escape: () => { card.hidden = true; showOptions(false); closeOnSmall(); }, ...(onButton ? {} : {Enter: () => void toStart()})};
    if (e.code in pianoKeys) {
        if (!e.repeat) { const pitch = octave * 12 + pianoKeys[e.code]; if (pitch <= 108) { pressed.set(e.code, pitch); void studio.key(pitch, 80); } }
        e.preventDefault();
    } else if (actions[e.code] && !(onButton && e.code === 'Space' && target.closest('.panel, .card'))) {
        if (!e.repeat || e.code.startsWith('Arrow')) actions[e.code]();
        e.preventDefault();
    }
});
addEventListener('keyup', (e) => {
    if (e.code === 'Space' && (e.target as HTMLElement).matches?.('.bar button')) e.preventDefault();   // the button would act too
    release(e.code);
});
addEventListener('blur', () => { for (const code of [...pressed.keys()]) release(code); });

// ----- every frame --------------------------------------------------------------------------------------------------------

function frame(time: number) {
    requestAnimationFrame(frame);
    if (!line) return;
    if (state.running) {
        // C++ gives the position a few times a second; between two, the page goes on at the same pace.
        const limit = state.ticksPerSecond > 0 ? Math.max(state.limit, state.position) : state.position;
        const target = Math.min(state.position + state.ticksPerSecond * Math.max(0, performance.now() - stateAt) / 1000, limit);
        // It advances by the time gone by, then closes a part of what separates it from C++: smoothing alone would stay behind.
        shown = Math.min(shown + state.ticksPerSecond * Math.min(100, Math.max(0, time - frameAt)) / 1000, limit);
        shown = Math.abs(target - shown) > 200 ? target : shown + (target - shown) * .15;
        if (Math.abs(target - shown) < .5) shown = target;
    }
    frameAt = time;
    if (cascade.tempoAt(shown) !== tempoShown) { tempoShown = cascade.tempoAt(shown); showTempo(); }
    const awaited = next(), at = awaited.length ? line.at[awaited[0]] : -1;
    if (at !== awaitedAt) { awaitedAt = at; errorsHere = 0; waitingSince = time; }
    const stuck = state.mode === Mode.wait && state.running && (errorsHere >= helpAfterErrors || (state.waiting && time - waitingSince > helpAfterSeconds * 1000));
    cascade.options.hints = aid < Aid.scoreOnly || stuck;
    const before = cascade.awaited;
    if (awaited.length !== before.length || awaited.some((e, i) => e !== before[i]) || stuck !== wasStuck) { cascade.awaited = awaited; cascade.setHints(); wasStuck = stuck; }
    const sounding: number[] = [];
    if (state.running && state.mode !== Mode.replay)
        for (let e = 0; e < line.at.length && line.at[e] <= shown; ++e) if (!line.mine[e] && shown < line.at[e] + line.duration[e]) sounding.push(e);
    sheet.light(sounding, state.running && state.mode === Mode.wait && aid < Aid.byHeart ? awaited : []);
    sheet.move(shown);
    cascade.draw(shown);
}
let wasStuck = false, frameAt = 0;

let resizing = 0;
new ResizeObserver(() => { clearTimeout(resizing); resizing = window.setTimeout(() => void engrave(), 200); }).observe(scoreView);

async function start() {
    await globalThis.webFront.ready;
    cascade.setOptions({french: settings.french, full: settings.full, stretch: settings.stretch});
    setAid(Aid.all);
    const [pieces, now] = await Promise.all([studio.pieces(), studio.devices()]);
    library.show({pieces});
    if (now) showDevices(now);
    await openPiece(studio.openLast());
    requestAnimationFrame(frame);
}
void start();
