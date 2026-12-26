// What the C++ side offers, with types. A structure crosses the bridge as the array of its fields: the names below follow
// the order of src/app/Host.hpp. Numbers in columns arrive as typed arrays.
interface Bridge {
    ready: Promise<unknown>;
    cppFunction(name: string): (...args: unknown[]) => Promise<any>;
}
declare global {
    var webFront: Bridge;
    var partition: Record<string, (...args: any[]) => unknown>;
}

type Numbers = ArrayLike<number>;

export interface Piece { id: string; title: string; composer: string; imported: boolean }
export interface Score {
    id: string; title: string; composer: string; source: string; fifths: number;
    noteId: string[]; notePitch: Numbers; noteStep: Numbers; noteOctave: Numbers; noteAlter: Numbers; noteHand: Numbers; noteOnset: Numbers; noteBar: Numbers; noteFinger: Numbers;
    barNumber: string[]; barMark: string[]; barStart: Numbers; barLength: Numbers;
    clefStaff: Numbers; clefAt: Numbers; clefSign: Numbers; clefLine: Numbers; clefOctave: Numbers;
}
export interface Timeline {
    at: Numbers; duration: Numbers; pitch: Numbers; hand: Numbers; note: Numbers; bar: Numbers; mine: Numbers;
    visitBar: Numbers; visitAt: Numbers; visitLength: Numbers; beatAt: Numbers; beatStrong: Numbers;
    length: number; start: number; tempo: number; tempoAt: Numbers; tempoValue: Numbers;
}
export interface Request {
    first: number; last: number; mode: number; right: boolean; left: boolean; speed: number; loop: boolean; metronome: boolean; accompany: boolean; countIn: boolean;
    repeats: boolean; progressive: boolean; stage: number; onTimeWindow: number; autoStart: boolean;
}
export interface State { mode: number; running: boolean; waiting: boolean; position: number; ticksPerSecond: number; limit: number; speed: number }
export interface Judgements { verdict: Numbers; event: Numbers; pitch: Numbers; bar: Numbers; at: Numbers; offset: Numbers }
export interface Report {
    mode: number; stage: number; expected: number; hit: number; wrong: number; missed: number; onTime: number; early: number; late: number;
    accuracy: number; punctuality: number; meanOffset: number; spread: number; hesitation: number; speed: number;
    bar: Numbers; barExpected: Numbers; barHit: Numbers; barWrong: Numbers; barHesitation: Numbers;
    success: boolean; canReplay: boolean; followUp: number; focusFirst: number; focusLast: number;
}
export interface Progress {
    first: Numbers; last: Numbers; validated: Numbers; streak: Numbers; streakAt: Numbers; lastDay: Numbers; dueDay: Numbers; seen: Numbers; best: Numbers; part: string[]; stages: Numbers[];
    adviceReason: number; advicePassage: number; adviceStage: number; weakBar: Numbers; weakRate: Numbers;
    runTime: Numbers; runAccuracy: Numbers; runPunctuality: Numbers; runSpeed: Numbers; runMeanOffset: Numbers; runFirst: Numbers; runLast: Numbers; runMode: Numbers; runRating: Numbers;
}
export interface Devices { inputs: string[]; outputIds: Numbers; outputs: string[]; chosen: number }

const named = <T>(...keys: (keyof T)[]) => (values: any) => Object.fromEntries(keys.map((key, i) => [key, values[i]])) as T;
const toPiece = named<Piece>('id', 'title', 'composer', 'imported');
const toScore = named<Score>('id', 'title', 'composer', 'source', 'fifths', 'noteId', 'notePitch', 'noteStep', 'noteOctave', 'noteAlter', 'noteHand', 'noteOnset', 'noteBar',
    'noteFinger', 'barNumber', 'barMark', 'barStart', 'barLength', 'clefStaff', 'clefAt', 'clefSign', 'clefLine', 'clefOctave');
const toTimeline = named<Timeline>('at', 'duration', 'pitch', 'hand', 'note', 'bar', 'mine', 'visitBar', 'visitAt', 'visitLength', 'beatAt', 'beatStrong', 'length', 'start', 'tempo', 'tempoAt', 'tempoValue');
const requestKeys: (keyof Request)[] = ['first', 'last', 'mode', 'right', 'left', 'speed', 'loop', 'metronome', 'accompany', 'countIn', 'repeats', 'progressive', 'stage', 'onTimeWindow', 'autoStart'];
const toRequest = named<Request>(...requestKeys);
const toProgress = named<Progress>('first', 'last', 'validated', 'streak', 'streakAt', 'lastDay', 'dueDay', 'seen', 'best', 'part', 'stages', 'adviceReason', 'advicePassage', 'adviceStage',
    'weakBar', 'weakRate', 'runTime', 'runAccuracy', 'runPunctuality', 'runSpeed', 'runMeanOffset', 'runFirst', 'runLast', 'runMode', 'runRating');
export const toState = named<State>('mode', 'running', 'waiting', 'position', 'ticksPerSecond', 'limit', 'speed');
export const toJudgements = named<Judgements>('verdict', 'event', 'pitch', 'bar', 'at', 'offset');
export const toReport = named<Report>('mode', 'stage', 'expected', 'hit', 'wrong', 'missed', 'onTime', 'early', 'late', 'accuracy', 'punctuality', 'meanOffset', 'spread',
    'hesitation', 'speed', 'bar', 'barExpected', 'barHit', 'barWrong', 'barHesitation', 'success', 'canReplay', 'followUp', 'focusFirst', 'focusLast');
export const toDevices = named<Devices>('inputs', 'outputIds', 'outputs', 'chosen');

let report: (message: string) => void = () => {};
export const onFailure = (handler: (message: string) => void) => { report = handler; };
/// Calls C++. A failure is shown to the user and gives `undefined`.
const call = async <R = void>(name: string, ...args: unknown[]): Promise<R | undefined> => {
    try {
        return await globalThis.webFront.cppFunction(`studio.${name}`)(...args) as R;
    } catch (error) {
        report(error instanceof Error ? error.message : String(error));
        return undefined;
    }
};
const as = async <T>(convert: (values: any) => T, answer: Promise<any>) => { const values = await answer; return values === undefined ? undefined : convert(values); };

export const studio = {
    pieces: async () => ((await call<any[]>('pieces')) ?? []).map(toPiece),
    open: (id: string) => as(toScore, call('open', id)),
    openLast: () => as(toScore, call('openLast')),
    openReading: (clefs: number, level: number, seed: number) => as(toScore, call('openReading', clefs, level, seed)),
    openScale: (key: string) => as(toScore, call('openScale', key)),
    openBrokenChords: () => as(toScore, call('openBrokenChords')),
    import: (name: string, bytes: Uint8Array) => call<string>('import', name, bytes),
    catalogue: () => call<string>('catalogue'),
    add: (id: string, title: string, composer: string, bytes: Uint8Array) => call<string>('add', [id, title, composer], bytes),
    remove: (id: string) => call('remove', id),
    engrave: (width: number, zoom: number, continuous: boolean) => call<string>('engrave', width, zoom, continuous),
    prepare: (request: Request) => as(toTimeline, call('prepare', requestKeys.map((key) => request[key]))),
    play: () => call('play'),
    pause: () => call('pause'),
    seek: (at: number) => call('seek', Math.round(at)),
    setSpeed: (speed: number) => call('setSpeed', speed),
    setOptions: (r: Request) => call('setOptions', r.loop, r.metronome, r.progressive, r.onTimeWindow, r.autoStart),
    replay: () => call('replay'),
    rate: (rating: number) => call('rate', rating),
    key: (pitch: number, velocity: number) => call('key', pitch, velocity),
    progress: () => as(toProgress, call('progress')),
    requestFor: (passage: number, stage: number) => as(toRequest, call('requestFor', passage, stage)),
    aidFor: (stage: number) => call<number>('aidFor', stage),
    devices: () => as(toDevices, call('devices')),
    chooseOutput: (id: number) => call('chooseOutput', id),
};
