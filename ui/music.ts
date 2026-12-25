// The little music theory that the page needs.
import type {Score} from './bridge';

export const Verdict = {onTime: 0, early: 1, late: 2, wrong: 3, missed: 4} as const;
export const Mode = {listen: 0, rhythm: 1, wait: 2, replay: 3} as const;
export const right = 0;
export const ticksPerQuarter = 480;

const french = ['do', 'ré', 'mi', 'fa', 'sol', 'la', 'si'];
const english = ['C', 'D', 'E', 'F', 'G', 'A', 'B'];
const naturals = [0, 2, 4, 5, 7, 9, 11];
const signs: Record<number, string> = {[-2]: '𝄫', [-1]: '♭', 0: '', 1: '♯', 2: '𝄪'};

export interface Spelling { step: number; alter: number; octave: number }

export const isBlack = (pitch: number) => [1, 3, 6, 8, 10].includes(pitch % 12);

/// How the piece writes each of the twelve notes, so that a wrong one is written the same way.
export function spellings(score: Score): (pitch: number) => Spelling {
    const votes = Array.from({length: 12}, () => new Map<number, number>());
    for (let i = 0; i < score.notePitch.length; ++i) {
        const key = score.noteStep[i] * 10 + score.noteAlter[i] + 2, vote = votes[score.notePitch[i] % 12];
        vote.set(key, (vote.get(key) ?? 0) + 1);
    }
    const chosen = votes.map((vote, chroma) => {
        const best = [...vote].sort((a, b) => b[1] - a[1])[0]?.[0];
        if (best !== undefined) return {step: Math.floor(best / 10), alter: best % 10 - 2};
        const natural = naturals.indexOf(chroma);
        if (natural >= 0) return {step: natural, alter: 0};
        return score.fifths < 0 ? {step: naturals.indexOf(chroma + 1), alter: -1} : {step: naturals.indexOf(chroma - 1), alter: 1};
    });
    return (pitch) => {
        const {step, alter} = chosen[pitch % 12];
        return {step, alter, octave: Math.floor((pitch - alter) / 12) - 1};
    };
}

/// The octave of middle C: do3 for the French, C4 for the others.
export const octaveOf = (pitch: number, inFrench: boolean) => Math.floor(pitch / 12) - (inFrench ? 2 : 1);

export const noteName = (spelling: {step: number; alter: number}, inFrench: boolean) => (inFrench ? french : english)[spelling.step] + signs[spelling.alter];

/// Whole steps above C0: the height on a staff.
export const height = (s: Spelling) => s.octave * 7 + s.step;

/// The height of the bottom line of a staff under a clef.
export function bottomLine(sign: number, line: number, octave: number): number {
    const reference = {G: 4 * 7 + 4, F: 3 * 7 + 3, C: 4 * 7}[String.fromCharCode(sign)] ?? 4 * 7 + 4;
    return reference - 2 * (line - 1) + octave * 7;
}
