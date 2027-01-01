// What the signs of a score mean, in French. A sign is recognised on Verovio's drawing: the class of its group, the data-…
// attributes that partition.engraving asks for, and the SMuFL numbers of its glyphs.
import type {Score} from './bridge';
import type {Figure} from './figures';
import {noteName, ticksPerQuarter} from './music';

export interface Explanation { title: string; text: string; figures: Figure[] }
export interface Context { score: Score; french: boolean }

// ----- examples -------------------------------------------------------------------------------------------------------------

// The signs that change what is played are shown on a G (sol), with the F below it and the A above it.
const degree = (step: number, french: boolean) => noteName({step, alter: 0}, french);
/// Notes played one after the other: [height, length, loudness, part of the length that the finger holds].
function sequence(french: boolean, notes: [step: number, length: number, force?: number, held?: number][], caption = 'Ce qu’on joue, sur un sol'): Figure {
    let from = 0;
    return {kind: 'sounds', caption, sounds: notes.map(([step, length, force, held]) => {
        const sound = {step, from, length, force, held, label: degree(step, french)};
        from += length;
        return sound;
    })};
}
const neighbour = 'La « note voisine » est la suivante de la gamme : au-dessus d’un sol, le la ; au-dessous, le fa (avec leur dièse ou bémol si l’armure en donne un). Un petit ♯, ♭ ou ♮ placé près du signe la modifie.';

const loudness = [.15, .28, .4, .55, .7, .85, 1];
const loudnessNames = ['ppp', 'pp', 'p', 'mp', 'mf', 'f', 'ff'];
const scaleOfForce = (mark: string): Figure => ({kind: 'force', levels: loudness, names: loudnessNames.map((n) => n === mark ? `▲ ${n}` : n), caption: 'Du plus doux au plus fort'});
const growing = (up: boolean): Figure => ({kind: 'force', levels: up ? [.2, .35, .5, .65, .8, 1] : [1, .8, .65, .5, .35, .2], names: ['1', '2', '3', '4', '5', '6'], caption: 'La force de six notes à la suite'});
/// Eight beats whose length changes: the music slows down or speeds up.
const pace = (lengths: number[], french: boolean): Figure => sequence(french, lengths.map((l) => [4, l, .6, .7]), 'Les mêmes notes, au fil du morceau');

// ----- the words written on the score ---------------------------------------------------------------------------------------

type Kind = 'slower' | 'faster' | 'louder' | 'softer';
interface Word { meaning: string; kind?: Kind; full?: string }
const word = (meaning: string, kind?: Kind, full?: string): Word => ({meaning, kind, full});

const slowly = 'Ralentissez petit à petit, jusqu’à la prochaine indication de vitesse.';
const quickly = 'Accélérez petit à petit, jusqu’à la prochaine indication de vitesse.';
const up = 'Jouez de plus en plus fort, note après note, sans à-coup.';
const down = 'Jouez de moins en moins fort, note après note.';
const backToTempo = 'Reprenez la vitesse normale, après un ralenti ou une accélération.';
const toStart = 'Reprenez la vitesse du début du morceau.';

const words: Record<string, Word> = {
    // speed
    'largo': word('Vitesse très lente, avec de l’ampleur.'), 'larghetto': word('Vitesse assez lente, un peu moins que « largo ».'),
    'lento': word('Jouez lentement.'), 'lent': word('Jouez lentement.'), 'adagio': word('Jouez lentement et calmement.'),
    'adagiosissimo': word('Jouez aussi lentement que possible.'), 'andante': word('Vitesse tranquille, comme quand on marche.'),
    'andantino': word('Un peu plus vite qu’« andante », le pas de la marche.'), 'moderato': word('Vitesse moyenne, ni lente ni rapide.'),
    'allegretto': word('Assez vite, avec légèreté.'), 'allegro': word('Vite et avec entrain.'), 'vivace': word('Très vite, avec vivacité.'), 'vivo': word('Très vite, avec vivacité.'),
    'presto': word('Très vite.'), 'prestissimo': word('Le plus vite possible.'), 'maestoso': word('Avec majesté : posé et large.'),
    'grave': word('Très lentement, avec gravité.'), 'sostenuto': word('Soutenu : tenez bien les sons, sans vous presser.'),
    'agitato': word('Avec agitation, de façon nerveuse.'), 'con brio': word('Avec éclat et énergie.'), 'con moto': word('Avec du mouvement : sans traîner.'),
    'poco moto': word('Avec un peu de mouvement.'), 'slow': word('Lentement (en anglais).'), 'march tempo': word('Au pas d’une marche (en anglais).'),
    'langsam': word('Lentement (en allemand).'), 'immer': word('Toujours (en allemand).'), 'feierlich': word('De façon solennelle (en allemand).'),
    'im zeitmass': word(`${backToTempo} (En allemand.)`), 'das zeitmass': word('La vitesse du morceau (en allemand).'),
    // changes of speed
    'a tempo': word(backToTempo), 'tempo i': word(toStart), 'i tempo': word(toStart), 'tempo primo': word(toStart), 'al tempo i': word('Jusqu’à retrouver la vitesse du début.'),
    'al tempo': word('Jusqu’à retrouver la vitesse normale.'), 'l’istesso tempo': word('Gardez la même vitesse, même si l’écriture change.'), 'di sopra': word('Comme plus haut sur la partition.'),
    'rit': word(slowly, 'slower', 'ritardando'), 'ritard': word(slowly, 'slower', 'ritardando'), 'ritardando': word(slowly, 'slower'),
    'rall': word(slowly, 'slower', 'rallentando'), 'rallent': word(slowly, 'slower', 'rallentando'), 'rallentando': word(slowly, 'slower'),
    'riten': word('Retenez : jouez plus lentement tout de suite, et non petit à petit.', undefined, 'ritenuto'), 'ritenuto': word('Retenez : jouez plus lentement tout de suite, et non petit à petit.'),
    'accel': word(quickly, 'faster', 'accelerando'), 'accelerando': word(quickly, 'faster'), 'stringendo': word('Pressez le mouvement, de plus en plus.', 'faster'),
    'meno mosso': word('Moins vite qu’avant.'), 'piu mosso': word('Plus vite qu’avant.'), 'piu presto': word('Encore plus vite.'),
    'cedez': word('Ralentissez un peu, comme si vous cédiez du terrain.', 'slower'), 'cedez un peu': word('Ralentissez un peu.', 'slower'),
    'retenu': word('Jouez en retenant la vitesse.'), 'un peu retenu': word('Un peu moins vite.'), 'zuruckhaltend': word('En retenant (en allemand).', 'slower'),
    'sin al fine': word('Continuez ainsi jusqu’à la fin.'),
    // loudness
    'cresc': word(up, 'louder', 'crescendo'), 'cres': word(up, 'louder', 'crescendo'), 'crescendo': word(up, 'louder'),
    'dim': word(down, 'softer', 'diminuendo'), 'dimin': word(down, 'softer', 'diminuendo'), 'diminuendo': word(down, 'softer'), 'decresc': word(down, 'softer', 'decrescendo'),
    'calando': word('Jouez de moins en moins fort et de plus en plus lentement.', 'softer'), 'smorzando': word('Laissez le son s’éteindre : de plus en plus doux, en ralentissant un peu.', 'softer'),
    'perdendosi': word('Le son se perd : de plus en plus doux, jusqu’à presque rien.', 'softer'), 'morendo': word('En mourant : de plus en plus doux et lent.', 'softer'),
    'piano': word('Jouez doucement.'), 'forte': word('Jouez fort.'), 'sotto voce': word('Comme à voix basse.'), 'mezza voce': word('À mi-voix, sans force.'),
    // character and touch
    'dolce': word('Avec douceur et tendresse.'), 'dolciss': word('Avec la plus grande douceur.', undefined, 'dolcissimo'), 'dolcissimo': word('Avec la plus grande douceur.'),
    'espressivo': word('Avec expression : faites chanter la mélodie, en dosant la force.'), 'espress': word('Avec expression : faites chanter la mélodie.', undefined, 'espressivo'),
    'expressif': word('Avec expression : faites chanter la mélodie.'), 'cantabile': word('Comme si vous chantiez : la mélodie bien en dehors et liée.'),
    'legato': word('Liez les notes : n’enfoncez la suivante qu’au moment de lâcher la précédente.'),
    'legg': word('Avec légèreté, des doigts peu appuyés.', undefined, 'leggiero'), 'leggiero': word('Avec légèreté, des doigts peu appuyés.'), 'leggiermente': word('Légèrement.'), 'leggierissimo': word('Avec la plus grande légèreté.'),
    'stacc': word('Détachez : des notes courtes, avec un petit silence entre elles.', undefined, 'staccato'), 'staccato': word('Détachez : des notes courtes, avec un petit silence entre elles.'),
    'ten': word('Tenez la note pendant toute sa durée.', undefined, 'tenuto'), 'tenuto': word('Tenez la note pendant toute sa durée.'),
    'pesante': word('Pesant : avec le poids du bras.'), 'con forza': word('Avec force.'), 'con fuoco': word('Avec feu, avec passion.'), 'con fantasia': word('Avec fantaisie, librement.'),
    'ad lib': word('Comme vous voulez : vitesse et expression sont libres.', undefined, 'ad libitum'), 'senza rigore': word('Sans compter strictement : la vitesse est souple.'),
    'veloce': word('Avec vélocité, très rapidement.'), 'delicatissimamente': word('Avec la plus grande délicatesse.'), 'grazioso': word('Avec grâce.'), 'appassionato': word('Avec passion.'),
    'tranquillo': word('Tranquillement.'), 'scherzando': word('En badinant, avec esprit.'), 'marcato': word('En marquant bien chaque note.'), 'douloureux': word('Avec un caractère douloureux.'), 'doux': word('Avec douceur.'),
    // small words, which go with others
    'poco': word('un peu'), 'poco a poco': word('petit à petit'), 'un peu': word('un peu'), 'molto': word('beaucoup, très'), 'tres': word('très'), 'meno': word('moins'), 'piu': word('plus'),
    'sempre': word('toujours : continuez ainsi'), 'simile': word('continuez de la même façon', undefined, 'simile'), 'simili': word('continuez de la même façon'), 'subito': word('tout d’un coup, sans transition'),
    'ma non troppo': word('mais pas trop'), 'non troppo': word('pas trop'), 'quasi': word('presque, à la manière de'), 'assai': word('très'), 'e': word('et'), 'et': word('et'), 'and': word('et'),
    'senza': word('sans'), 'con': word('avec'), 'sans lenteur': word('sans traîner'),
    // where to go, and which hand
    'fine': word('« Fin » : après une reprise « da capo » ou « dal segno », le morceau s’arrête ici.'), 'da capo': word('Retournez au tout début du morceau.'),
    'dc': word('Retournez au tout début du morceau.', undefined, 'da capo'), 'al fine': word('Puis jouez jusqu’au mot « Fine ».'), 'dal segno': word('Retournez au signe 𝄋 et continuez à partir de là.'),
    'ds': word('Retournez au signe 𝄋 et continuez à partir de là.', undefined, 'dal segno'), 'al coda': word('Puis, à l’indication « coda », sautez à la conclusion.'), 'to coda': word('Sautez d’ici à la coda, la conclusion.'),
    'coda': word('La coda : la conclusion du morceau.'), 'trio': word('La partie du milieu, d’un caractère différent.'), 'attacca': word('Enchaînez la suite sans vous arrêter.'),
    'subito il seguente': word('Enchaînez aussitôt avec ce qui suit.'), 'senza repetizione': word('Sans refaire les reprises.'), 'col': word('avec le'),
    'mg': word('À jouer avec la main gauche.', undefined, 'main gauche'), 'md': word('À jouer avec la main droite.', undefined, 'main droite'),
    'senza sordini': word('Sans les étouffoirs : gardez la pédale de droite enfoncée.'), 'senza sordino': word('Sans les étouffoirs : gardez la pédale de droite enfoncée.'),
    'una corda': word('Enfoncez la pédale de gauche, qui adoucit le son.'), 'tre corde': word('Relâchez la pédale de gauche.'), 'ped': word('Enfoncez la pédale de droite : les sons se prolongent.', undefined, 'pédale'),
};
const longest = 4;      // words in the longest entry

const simple = (text: string) => text.normalize('NFD').replace(/\p{M}/gu, '').toLowerCase().replace(/ß/g, 'ss').replace(/['’]/g, '’').replace(/\./g, '').replace(/[^a-z’]+/g, ' ').trim();

/// The known expressions of a written indication, longest first. Nothing when most of it is unknown (a remark in prose).
export function translate(written: string): {text: string; kind?: Kind} | null {
    // Each word as written, to quote it, and without accents or dots, to find it.
    const pairs = written.replace(/\b([mdMD])\.\s?([gdcsGDCS])\./g, '$1$2').split(/[^\p{L}\p{M}'’.]+/u).map((w) => [w.replace(/\./g, ''), simple(w)]).filter((p) => p[1]);
    const parts = pairs.map((p) => p[1]);
    const found: string[] = [];
    let known = 0, kind: Kind | undefined;
    for (let i = 0; i < parts.length;) {
        let n = Math.min(longest, parts.length - i);
        while (n && !words[parts.slice(i, i + n).join(' ')]) --n;
        if (n) {
            const entry = words[parts.slice(i, i + n).join(' ')], said = pairs.slice(i, i + n).map((p) => p[0]).join(' ').toLowerCase();
            found.push(`« ${said} »${entry.full && entry.full !== said ? ` (${entry.full})` : ''} : ${entry.meaning}`);
            kind ??= entry.kind;
            known += n;
        }
        i += n || 1;
    }
    return found.length && known * 2 >= parts.length ? {text: found.join('\n'), kind} : null;
}

const figureOf = (kind: Kind | undefined, french: boolean): Figure | undefined => kind === 'louder' ? growing(true) : kind === 'softer' ? growing(false)
    : kind === 'slower' ? pace([1, 1.1, 1.3, 1.6, 2, 2.5], french) : kind === 'faster' ? pace([2.5, 2, 1.6, 1.3, 1.1, 1], french) : undefined;

// ----- the signs ------------------------------------------------------------------------------------------------------------

const say = (title: string, text: string, ...figures: (Figure | undefined)[]): Explanation => ({title, text, figures: figures.filter((f): f is Figure => Boolean(f))});
const data = (node: Element, name: string) => node.getAttribute(`data-${name}`);
const glyphs = (node: Element) => [...node.querySelectorAll('use')].map((use) => parseInt((use.getAttribute('href') ?? use.getAttribute('xlink:href') ?? '').slice(1), 16));
/// The visible characters: without the tooltips of the drawing and its indentation.
const textOf = (node: Element) => [...node.querySelectorAll('text')].map((t) => t.textContent ?? '').join(' ').replace(/\s+/g, ' ').trim();

const durations: Record<string, [string, number]> = {
    long: ['Longue', 16], breve: ['Carrée', 8], 1: ['Ronde', 4], 2: ['Blanche', 2], 4: ['Noire', 1], 8: ['Croche', .5], 16: ['Double croche', .25], 32: ['Triple croche', .125], 64: ['Quadruple croche', .0625],
};
const beatsText = (beats: number) => {
    const fraction: Record<number, string> = {0.5: 'un demi-temps', 0.25: 'un quart de temps', 0.125: 'un huitième de temps', 0.0625: 'un seizième de temps', 0.75: 'trois quarts de temps', 1.5: 'un temps et demi'};
    return fraction[beats] ?? `${String(beats).replace('.', ',')} temps`;
};
const beatsOf = (value: string | null, dots: number) => (durations[value ?? '']?.[1] ?? 0) * (2 - 2 ** -dots);
const theBeat = 'On compte ici avec la noire pour un temps.';
const dotted = 'Le point après la note l’allonge de la moitié de sa durée.';

const dynamicLetters: Record<number, string> = {0xE520: 'p', 0xE521: 'm', 0xE522: 'f', 0xE523: 'r', 0xE524: 's', 0xE525: 'z', 0xE527: 'pppppp', 0xE528: 'ppppp', 0xE529: 'pppp', 0xE52A: 'ppp',
    0xE52B: 'pp', 0xE52C: 'mp', 0xE52D: 'mf', 0xE52E: 'pf', 0xE52F: 'ff', 0xE530: 'fff', 0xE531: 'ffff', 0xE532: 'fffff', 0xE533: 'ffffff', 0xE534: 'fp', 0xE535: 'fz', 0xE536: 'sf', 0xE537: 'sfp',
    0xE538: 'sfpp', 0xE539: 'sfz', 0xE53A: 'sfzp', 0xE53B: 'sffz', 0xE53C: 'rf', 0xE53D: 'rfz'};
const dynamics: Record<string, [string, string]> = {
    pppp: ['pianississississimo', 'aussi doucement que possible'], ppp: ['pianississimo', 'extrêmement doucement'], pp: ['pianissimo', 'très doucement'], p: ['piano', 'doucement'], mp: ['mezzo piano', 'assez doucement'],
    mf: ['mezzo forte', 'assez fort'], f: ['forte', 'fort'], ff: ['fortissimo', 'très fort'], fff: ['fortississimo', 'extrêmement fort'], ffff: ['fortissississimo', 'aussi fort que possible'],
};
const accents: Record<string, [string, string]> = {
    fp: ['forte piano', 'Attaquez fort, puis continuez aussitôt doucement.'], sf: ['sforzando', 'Frappez cette note (ou cet accord) nettement plus fort que les autres.'],
    sfz: ['sforzando', 'Frappez cette note (ou cet accord) nettement plus fort que les autres.'], fz: ['forzando', 'Frappez cette note nettement plus fort que les autres.'],
    sffz: ['sforzatissimo', 'Un accent très violent sur cette note.'], sfp: ['sforzando piano', 'Un accent fort, puis aussitôt doucement.'],
    rf: ['rinforzando', 'Renforcez le son sur ces notes.'], rfz: ['rinforzando', 'Renforcez le son sur ces notes.'], pf: ['poco forte', 'Un peu fort.'],
};

type Made = (french: boolean) => Explanation;
const articulations: Record<string, Made> = {
    stacc: (french) => say('Staccato (note piquée)', 'Le point au-dessus ou au-dessous de la note demande de la détacher : enfoncez la touche et relâchez-la aussitôt. La note dure environ la moitié de sa valeur ; le reste est un silence.',
        sequence(french, [[4, 1, .7, .45], [4, 1, .7, .45], [4, 1, .7, .45]], 'Le doigt reste peu sur la touche')),
    stacciss: (french) => say('Staccatissimo', 'Encore plus court que le staccato : touchez la touche et quittez-la immédiatement, comme si elle était brûlante.',
        sequence(french, [[4, 1, .8, .2], [4, 1, .8, .2], [4, 1, .8, .2]], 'Le doigt ne fait que toucher')),
    spicc: (french) => say('Spiccato', 'Note très courte et bien séparée des autres.', sequence(french, [[4, 1, .8, .3], [4, 1, .8, .3]])),
    acc: (french) => say('Accent', 'Jouez cette note plus fort que celles qui l’entourent : enfoncez la touche plus vivement. Sa durée ne change pas.',
        sequence(french, [[4, 1, .35], [4, 1, 1], [4, 1, .35]], 'Au milieu, la note accentuée')),
    marc: (french) => say('Marcato (accent fort)', 'Un accent plus énergique que l’accent ordinaire : marquez franchement cette note et séparez-la un peu de la suivante.',
        sequence(french, [[4, 1, .35], [4, 1, 1, .8], [4, 1, .35]], 'Au milieu, la note marquée')),
    ten: (french) => say('Tenuto (note tenue)', 'Le petit trait demande de garder le doigt sur la touche pendant toute la durée de la note, en l’appuyant un peu : ne la raccourcissez pas.',
        sequence(french, [[4, 1], [4, 1], [4, 1]], 'Chaque note tenue jusqu’au bout')),
};

const fermata: Made = (french) => say('Point d’orgue', 'Arrêtez le décompte : gardez la note (ou le silence) plus longtemps que d’habitude, aussi longtemps que cela vous semble beau, souvent environ deux fois sa durée. Reprenez ensuite la pulsation.',
    sequence(french, [[3, 1], [4, 2.5], [2, 1]], 'La note du milieu porte le point d’orgue'));
const pedal = (french: boolean, down: boolean): Explanation => say(down ? 'Pédale de droite : enfoncer' : 'Pédale : relâcher', down
    ? 'Appuyez avec le pied droit sur la pédale de droite. Tant qu’elle est enfoncée, les notes continuent de résonner même quand vos doigts ont quitté les touches. L’application n’évalue pas la pédale.'
    : 'Relevez le pied : les sons qui résonnaient s’arrêtent, sauf ceux des touches que vous tenez encore.',
    {kind: 'sounds', caption: 'Plein : le doigt sur la touche. Pâle : le son continue grâce à la pédale', sounds: [{step: 2, from: 0, length: 3, held: down ? .3 : 1, label: degree(2, french)}, {step: 4, from: 1, length: 2, held: down ? .45 : 1, label: degree(4, french)}]});

// SMuFL: ornaments, and other signs that are a single glyph.
const byGlyph: Record<number, Made> = {
    0xE566: (french) => say('Trille (tr)', `Faites alterner très vite la note écrite et sa voisine du dessus, pendant toute la durée de la note. Pour débuter, quelques allers-retours réguliers suffisent. Dans la musique ancienne (Bach, Mozart), on commence souvent par la note du dessus.\n${neighbour}`,
        sequence(french, [[4, 1], [5, 1], [4, 1], [5, 1], [4, 1], [5, 1], [4, 2]])),
    0xE567: (french) => say('Gruppetto (« petit groupe »)', `Ce signe en forme de S couché remplace quatre petites notes qui tournent autour de la note écrite : d’abord la voisine du DESSUS, puis la note, puis la voisine du DESSOUS, et de nouveau la note.\n${neighbour}`,
        sequence(french, [[5, 1], [4, 1], [3, 1], [4, 2]])),
    0xE568: (french) => say('Gruppetto renversé', `Le gruppetto ordinaire, mais dans l’autre sens : on commence par le bas. Jouez la voisine du DESSOUS, puis la note écrite, puis la voisine du DESSUS, et de nouveau la note. Les quatre notes sont rapides et prennent place dans la durée de la note.\n${neighbour}`,
        sequence(french, [[3, 1], [4, 1], [5, 1], [4, 2]])),
    0xE56C: (french) => say('Mordant supérieur', `Un aller-retour éclair avec la voisine du DESSUS : la note, la voisine, puis la note, que vous gardez pour le reste de sa durée.\n${neighbour}`,
        sequence(french, [[4, .5], [5, .5], [4, 3]])),
    0xE56D: (french) => say('Mordant inférieur', `Le signe est barré d’un trait : l’aller-retour se fait avec la voisine du DESSOUS. La note, la voisine, puis la note, que vous gardez pour le reste de sa durée.\n${neighbour}`,
        sequence(french, [[4, .5], [3, .5], [4, 3]])),
    0xE4C0: fermata, 0xE4C1: fermata,
    0xE4CE: (french) => say('Respiration', 'La virgule au-dessus de la portée demande de reprendre son souffle comme un chanteur : levez un instant la main, très brièvement, avant de continuer.',
        sequence(french, [[3, 1], [4, 1, .7, .65], [5, 1]], 'Un court silence après la deuxième note')),
    0xE4D1: (french) => say('Césure', 'Deux traits obliques : coupez nettement le son et marquez un vrai temps d’arrêt avant de repartir.', sequence(french, [[3, 1], [4, 2, .7, .4], [5, 1]], 'Une coupure franche')),
    0xE047: () => say('Renvoi (segno)', 'Ce signe est un repère, rien ne se joue ici. Plus loin, l’indication « D.S. » (dal segno) vous demandera de revenir à cet endroit.',
        {kind: 'order', caption: 'Ordre de lecture', chips: ['début', '𝄋 passage', 'D.S.', '𝄋 passage']}),
    0xE048: () => say('Coda', 'La coda est la conclusion, écrite à part. Au second passage, à l’indication « vers la coda », on saute directement à ce signe.',
        {kind: 'order', caption: 'Ordre de lecture', chips: ['A', 'B', 'reprise de A', '𝄌 coda']}),
    0xE650: (french) => pedal(french, true),
    0xE655: (french) => pedal(french, false),
};

// The signs that alter a note: name, what to do, and by how many half steps from the natural G.
const accidentals: Record<string, [string, string, number]> = {
    s: ['Dièse ♯', 'Jouez la touche immédiatement à DROITE (un demi-ton plus haut), le plus souvent une touche noire.', 1],
    f: ['Bémol ♭', 'Jouez la touche immédiatement à GAUCHE (un demi-ton plus bas), le plus souvent une touche noire.', -1],
    n: ['Bécarre ♮', 'Il annule un dièse ou un bémol : revenez à la touche blanche de la note.', 0],
    x: ['Double dièse', 'Montez de deux touches vers la droite, en comptant les noires (deux demi-tons).', 2],
    ss: ['Double dièse', 'Montez de deux touches vers la droite, en comptant les noires (deux demi-tons).', 2],
    ff: ['Double bémol', 'Descendez de deux touches vers la gauche, en comptant les noires (deux demi-tons).', -2],
};
const signsOf: Record<number, string> = {[-2]: '𝄫', [-1]: '♭', 0: '♮', 1: '♯', 2: '𝄪'};
const middle = 60;      // the pitch of middle C
function accidental(code: string, {french}: Context): Explanation {
    const found = accidentals[code];
    if (!found) return say('Altération', 'Ce signe modifie la hauteur de la note qui le suit.');
    const [name, text, shift] = found, sol = middle + 7, g = degree(4, french);
    return say(name, `${text}\nIl reste valable pour la même note jusqu’à la fin de la mesure.`,
        {kind: 'keys', french, caption: `Exemple sur un ${g}`, marks: shift ? [{pitch: sol, label: g}, {pitch: sol + shift, label: g + signsOf[shift]}] : [{pitch: sol, label: g + '♮'}]});
}

const sharps = [3, 0, 4, 1, 5, 2, 6], flats = [6, 2, 5, 1, 4, 0, 3];       // the order of a key signature
const naturals = [0, 2, 4, 5, 7, 9, 11];

function keySignature(node: Element, {french}: Context): Explanation {
    const found = glyphs(node), count = (glyph: number) => found.filter((g) => g === glyph).length;
    const names = (order: number[], n: number) => order.slice(0, n).map((step) => degree(step, french)).join(', ');
    const up = count(0xE262), down = count(0xE260);
    const parts = [
        'Les signes placés juste après la clé valent pour tout le morceau, ou jusqu’à la prochaine armure.',
        up ? `Ici, ${up} dièse${up > 1 ? 's' : ''} : chaque fois que vous lisez un ${names(sharps, up)}, à n’importe quelle hauteur, jouez la touche juste à droite.` : '',
        down ? `Ici, ${down} bémol${down > 1 ? 's' : ''} : chaque fois que vous lisez un ${names(flats, down)}, à n’importe quelle hauteur, jouez la touche juste à gauche.` : '',
        count(0xE261) ? 'Les bécarres annulent des signes de l’armure précédente.' : '',
    ];
    const order = up ? sharps.slice(0, up) : flats.slice(0, down), shift = up ? 1 : -1;
    return say('Armure', parts.filter(Boolean).join('\n'), order.length ? {kind: 'keys', french, caption: 'Les touches à jouer à la place des blanches',
        marks: order.map((step) => ({pitch: middle + naturals[step] + shift, label: degree(step, french) + signsOf[shift]}))} : undefined);
}

function timeSignature(node: Element): Explanation {
    const symbol = data(node, 'sym'), count = symbol === 'common' ? '4' : symbol === 'cut' ? '2' : data(node, 'count'), unit = symbol === 'common' ? '4' : symbol === 'cut' ? '2' : data(node, 'unit');
    const value = durations[unit ?? '']?.[0].toLowerCase() ?? '';
    const intro = symbol === 'common' ? 'Le C est une autre façon d’écrire 4/4.\n' : symbol === 'cut' ? 'Le C barré est une autre façon d’écrire 2/2.\n' : '';
    return say(`Mesure à ${count}/${unit}`, `${intro}La partition est découpée en mesures de même durée. Le chiffre du haut dit combien il y a de temps par mesure (${count}), celui du bas la valeur de chaque temps (une ${value}). Comptez à voix haute « 1, 2… » jusqu’à ${count}, en appuyant un peu le 1.`,
        {kind: 'force', caption: 'Une mesure : le premier temps est le plus marqué', levels: Array.from({length: Math.min(12, Number(count) || 1)}, (_, i) => i ? .45 : 1), names: Array.from({length: Math.min(12, Number(count) || 1)}, (_, i) => String(i + 1))});
}

function clef(node: Element, {french}: Context): Explanation {
    const shape = data(node, 'shape'), eight = data(node, 'dis') ? '\nLe petit chiffre décale tout d’une ou deux octaves.' : '';
    const intro = 'La clé, au début de la portée, dit à quelle note correspond chaque ligne.';
    const show = (pitch: number, step: number): Figure => ({kind: 'keys', french, caption: 'La note repère de cette clé, et le do du milieu du piano',
        marks: [{pitch: middle, label: degree(0, french)}, {pitch, label: degree(step, french)}].filter((_, i) => i === 1 || pitch !== middle)});
    if (shape === 'G') return say('Clé de sol', `${intro} Ici, la ligne autour de laquelle la boucle s’enroule (la deuxième en partant du bas) porte le ${degree(4, french)}. Elle sert aux notes aiguës, souvent la main droite.${eight}`, show(middle + 7, 4));
    if (shape === 'F') return say('Clé de fa', `${intro} Ici, la ligne placée entre ses deux points porte le ${degree(3, french)} situé sous le do du milieu. Elle sert aux notes graves, souvent la main gauche.${eight}`, show(middle - 7, 3));
    return say('Clé d’ut', `${intro} La ligne qu’elle désigne porte le do du milieu.${eight}`, show(middle, 0));
}

const order = (chips: string[]): Figure => ({kind: 'order', caption: 'Ordre dans lequel on joue les mesures', chips});
const barLines: Record<string, Explanation> = {
    single: say('Barre de mesure', 'Ce trait sépare deux mesures, c’est-à-dire deux groupes de temps de même durée. On ne s’arrête pas : la musique continue.'),
    dbl: say('Double barre', 'Elle marque la fin d’une partie du morceau. On continue sans s’arrêter, mais le caractère change souvent.'),
    end: say('Barre finale', 'Le trait fin suivi d’un trait épais indique la fin du morceau.'),
    rptstart: say('Début de reprise', 'Les deux points tournés vers la droite marquent le début d’un passage à jouer deux fois.', order(['1', '2', '1', '2', '3'])),
    rptend: say('Fin de reprise', 'Les deux points tournés vers la gauche demandent de revenir au début de la reprise (ou au début du morceau s’il n’y a pas de signe de début) et de rejouer le passage une fois.', order(['1', '2', '1', '2', '3'])),
    rptboth: say('Fin et début de reprise', 'Rejouez le passage qui se termine ici, puis celui qui commence sera lui aussi à jouer deux fois.', order(['1', '1', '2', '2'])),
    dashed: say('Barre en pointillés', 'Un simple repère pour lire une mesure très longue : rien ne change.'),
};

const fingers = ['pouce', 'index', 'majeur', 'annulaire', 'auriculaire'];

function note(node: Element, context: Context): Explanation | null {
    const {score, french} = context;
    const i = score.noteId.indexOf(node.id), chord = node.closest('.chord');
    const value = data(node, 'dur') ?? (chord && data(chord, 'dur'));
    const dots = Number(data(node, 'dots') ?? (chord && data(chord, 'dots')) ?? 0);
    const grace = data(node, 'grace') ?? (chord && data(chord, 'grace'));
    const spelling = i < 0 ? null : {step: score.noteStep[i], alter: score.noteAlter[i]};
    const name = spelling ? noteName(spelling, french) + (score.noteOctave[i] - (french ? 1 : 0)) : 'Note';
    const beats = beatsOf(value, dots), lines: string[] = [];
    if (grace) lines.push('Petite note d’ornement : jouez-la très vite, juste avant la note suivante, sans la compter dans la mesure.');
    else if (durations[value ?? '']) lines.push(`C’est une ${durations[value!][0].toLowerCase()}${dots ? (dots > 1 ? ' doublement pointée' : ' pointée') : ''} : elle dure ${beatsText(beats)}. ${theBeat}${dots ? ` ${dotted}` : ''}`);
    if (node.closest('.tuplet')) lines.push('Elle fait partie d’un groupe irrégulier (un triolet, par exemple) : sa durée est un peu modifiée.');
    let keys: Figure | undefined;
    if (spelling) {
        lines.push(`Main ${score.noteHand[i] === 0 ? 'droite' : 'gauche'}, mesure ${score.barNumber[score.noteBar[i]]}, sur le temps ${String(Math.round(((score.noteOnset[i] - score.barStart[score.noteBar[i]]) / ticksPerQuarter + 1) * 100) / 100).replace('.', ',')}.`);
        keys = {kind: 'keys', french, caption: 'La touche à jouer', marks: [{pitch: score.notePitch[i], label: noteName(spelling, french)}]};
    }
    return say(name, lines.join('\n'), keys, grace ? sequence(french, [[5, .4], [4, 2]], 'La petite note, puis la note principale') : [4, 2, 1, .5, .25].includes(beats) ? {kind: 'values', chosen: beats, caption: 'Comparaison des durées'} : undefined);
}

const rests: Record<string, string> = {1: 'pause', 2: 'demi-pause', 4: 'soupir', 8: 'demi-soupir', 16: 'quart de soupir', 32: 'huitième de soupir', 64: 'seizième de soupir'};
function rest(node: Element): Explanation {
    const value = data(node, 'dur'), dots = Number(data(node, 'dots') ?? 0), beats = beatsOf(value, dots);
    return say(`Silence${rests[value ?? ''] ? ` : ${rests[value!]}` : ''}`, `Ne jouez rien à cette main pendant ${beats ? beatsText(beats) : 'cette durée'}, mais continuez à compter. ${theBeat} Relâchez les touches : un silence fait partie de la musique.`,
        [4, 2, 1, .5, .25].includes(beats) ? {kind: 'values', chosen: beats, caption: 'Comparaison des durées (les silences suivent les mêmes)'} : undefined);
}

function written(node: Element, {french}: Context): Explanation | null {
    const text = textOf(node), found = translate(text);
    return found ? say(text, found.text, figureOf(found.kind, french)) : null;
}

function dynamic(node: Element, context: Context): Explanation | null {
    const letters = glyphs(node).map((g) => dynamicLetters[g] ?? '').join('') || (/^[pmfrsz]+$/.test(textOf(node)) ? textOf(node) : '');
    const level = dynamics[letters], accent = accents[letters];
    if (level) return say(`${letters} : ${level[0]}`, `C’est une nuance : elle dit avec quelle force jouer. « ${letters} » demande de jouer ${level[1]}, à partir d’ici et jusqu’à la prochaine nuance. Le dosage se fait par la vitesse à laquelle vous enfoncez la touche.`, scaleOfForce(letters));
    if (accent) return say(`${letters} : ${accent[0]}`, accent[1], sequence(context.french, letters.endsWith('p') ? [[4, 1, 1], [4, 1, .3], [4, 1, .3]] : [[4, 1, .4], [4, 1, 1], [4, 1, .4]], 'La force des notes'));
    return written(node, context);
}

function tempo(node: Element, {french}: Context): Explanation | null {
    const text = textOf(node), mark = text.match(/([\uE1D2-\uE1DF\uECA0-\uECB7][\uE1E7\uECB7]?)\s*=\s*\D*(\d+)/);
    const found = translate(text.replace(/[\uE000-\uF8FF]|=|\d+/g, ' ')), lines = [found?.text ?? ''];
    if (mark) {
        const code = mark[1].charCodeAt(0);
        const unit = [0xE1D2, 0xECA2].includes(code) ? 'rondes' : [0xE1D3, 0xE1D4, 0xECA3, 0xECA4].includes(code) ? 'blanches'
            : [0xE1D7, 0xE1D8, 0xECA7, 0xECA8].includes(code) ? 'croches' : [0xE1D9, 0xE1DA, 0xECA9, 0xECAA].includes(code) ? 'doubles croches' : 'noires';
        lines.push(`Indication de métronome : ${mark[2]} ${unit}${mark[1].length > 1 ? ' pointées' : ''} par minute. C’est la vitesse visée ; commencez bien plus lentement, avec le curseur de tempo.`);
    }
    const all = lines.filter(Boolean).join('\n');
    return all ? say('Vitesse du morceau', all, figureOf(found?.kind, french)) : null;
}

function tuplet(node: Element, {french}: Context): Explanation {
    const three = textOf(node) === '3' || glyphs(node).includes(0xE883);
    if (!three) return say('Groupe irrégulier', 'Le chiffre indique combien de notes se partagent également une durée qui en contient d’habitude un autre nombre. Jouez-les toutes régulièrement, sans accélérer à la fin.');
    return say('Triolet', 'Trois notes égales dans le temps habituel de deux. Dites « tri-o-let » régulièrement pendant la durée d’un temps.',
        {kind: 'sounds', caption: 'En haut deux notes, en bas trois dans le même temps', sounds: [...[0, 1].map((i) => ({step: 5, from: i * 3, length: 3, held: .9, label: '1/2'})), ...[0, 1, 2].map((i) => ({step: 4, from: i * 2, length: 2, held: .9, label: degree(4, french)}))]});
}

// For each class of Verovio's groups. `weight`: how much farther than another sign this one must be, in pixels, to lose.
type Sign = {weight: number; explain: (node: Element, context: Context) => Explanation | null};
const sign = (weight: number, explain: Sign['explain']): Sign => ({weight, explain});
const fixed = (weight: number, title: string, text: string, figure?: (french: boolean) => Figure) => sign(weight, (_, {french}) => say(title, text, figure?.(french)));
const ofGlyph = (weight: number) => sign(weight, (node, {french}) => glyphs(node).map((g) => byGlyph[g]).find(Boolean)?.(french) ?? null);
const beamText = 'La barre épaisse réunit des notes rapides pour les lire par groupes. Une barre : des croches (deux par temps). Deux barres : des doubles croches (quatre par temps). Trois : des triples croches.';

export const signs: Record<string, Sign> = {
    note: sign(3, note),
    rest: sign(2, rest),
    mRest: fixed(2, 'Silence d’une mesure', 'Ne jouez rien à cette main pendant toute la mesure, mais comptez ses temps.'),
    multiRest: fixed(2, 'Silence de plusieurs mesures', 'Le nombre indique combien de mesures entières se taire, en continuant à compter.'),
    accid: sign(0, (node, context) => accidental(data(node, 'accid') ?? '', context)),
    artic: sign(0, (node, {french}) => {
        const found = (data(node, 'artic') ?? '').split(' ').map((a) => articulations[a]?.(french)).filter((e): e is Explanation => Boolean(e));
        return found.length ? {title: found.map((f) => f.title).join(' et '), text: found.map((f) => f.text).join('\n'), figures: found.flatMap((f) => f.figures)} : null;
    }),
    fing: sign(0, (node) => {
        const number = textOf(node);
        return say(`Doigté ${number}`, `${fingers[Number(number) - 1] ? `Jouez cette note avec le ${fingers[Number(number) - 1]}. ` : ''}Les doigts sont numérotés de la même façon aux deux mains : 1 pouce, 2 index, 3 majeur, 4 annulaire, 5 auriculaire. Ce n’est qu’un conseil, mais il évite de se trouver coincé quelques notes plus loin.`);
    }),
    dynam: sign(0, dynamic),
    dir: sign(0, (node, context) => written(node, context) ?? ofGlyph(0).explain(node, context)),
    tempo: sign(0, tempo),
    reh: sign(0, (node) => say(`Repère ${textOf(node)}`, 'Une lettre ou un numéro qui sert à désigner un endroit du morceau (« reprenons à B »). Rien ne se joue différemment.')),
    fermata: ofGlyph(0), trill: ofGlyph(0), mordent: ofGlyph(0), turn: ofGlyph(0), breath: ofGlyph(0), caesura: ofGlyph(0), repeatMark: ofGlyph(0), ornam: ofGlyph(0),
    pedal: sign(0, (node, {french}) => pedal(french, data(node, 'dir') !== 'up')),
    arpeg: fixed(0, 'Arpège', 'La ligne ondulée devant un accord demande de ne pas frapper les notes ensemble : égrenez-les très vite l’une après l’autre, de la plus grave à la plus aiguë, en les gardant toutes enfoncées (comme à la harpe).',
        (french) => ({kind: 'sounds', caption: 'Les notes entrent l’une après l’autre et restent', sounds: [0, 2, 4, 6].map((step, i) => ({step, from: i * .5, length: 5 - i * .5, label: degree(step % 7, french)}))})),
    gliss: fixed(1, 'Glissando', 'Partez de la première note et faites glisser le dos d’un doigt sur les touches jusqu’à la note d’arrivée : on entend toutes les notes intermédiaires.',
        (french) => sequence(french, [0, 1, 2, 3, 4, 5, 6].map((step) => [step, 1]), 'Toutes les notes, très vite')),
    bTrem: fixed(0, 'Trémolo', 'Les petits traits sur la queue de la note demandent de la répéter très vite, régulièrement, pendant toute sa durée.',
        (french) => sequence(french, Array.from({length: 8}, () => [4, 1, .7, .7]))),
    fTrem: fixed(0, 'Trémolo à deux notes', 'Faites alterner très vite les deux notes (ou accords) pendant la durée indiquée.', (french) => sequence(french, Array.from({length: 8}, (_, i) => [i % 2 ? 6 : 4, 1]), 'En alternance rapide')),
    octave: sign(1, (node, {french}) => {
        const above = data(node, 'dis.place') !== 'below', far = data(node, 'dis') === '15', shift = (far ? 24 : 12) * (above ? 1 : -1), g = degree(4, french);
        return say(`${far ? 15 : 8}${above ? 'va' : 'vb'} : jouez ${far ? 'deux octaves' : 'une octave'} plus ${above ? 'haut' : 'bas'}`,
            `Tant que dure le trait, jouez ${far ? 'deux octaves' : 'une octave'} ${above ? 'à droite' : 'à gauche'} de ce qui est écrit : la même note, plus ${above ? 'aiguë' : 'grave'}. Cela évite d’empiler des lignes supplémentaires.`,
            far ? undefined : {kind: 'keys', french, caption: `Un ${g} écrit, et le ${g} à jouer`, marks: [{pitch: middle + 7, label: 'écrit'}, {pitch: middle + 7 + shift, label: 'joué'}]});
    }),
    hairpin: sign(1, (node) => data(node, 'form') === 'dim'
        ? say('Decrescendo (soufflet qui se ferme)', 'Jouez de moins en moins fort, note après note, sur toute la longueur du soufflet.', growing(false))
        : say('Crescendo (soufflet qui s’ouvre)', 'Jouez de plus en plus fort, note après note, sur toute la longueur du soufflet.', growing(true))),
    slur: fixed(1, 'Liaison de phrasé', 'Cet arc relie des notes différentes : jouez-les « legato », sans le moindre silence entre elles. Relevez un doigt seulement quand le suivant enfonce sa touche. Levez légèrement la main à la fin de l’arc, comme pour respirer.',
        (french) => sequence(french, [[3, 1], [4, 1], [5, 1], [4, 1, .7, .8]], 'Les notes se touchent')),
    tie: fixed(1, 'Liaison de prolongation', 'Cet arc relie deux fois la MÊME note : ne la rejouez pas. Enfoncez la touche une seule fois et gardez-la pendant les deux durées additionnées.',
        (french) => ({kind: 'sounds', caption: 'Une seule frappe, qui dure les deux notes', sounds: [{step: 4, from: 0, length: 2, label: `${degree(4, french)} (les deux)`}]})),
    beam: fixed(2, 'Ligature', beamText),
    beamSpan: fixed(2, 'Ligature', `${beamText} Ici, elle passe d’une portée à l’autre ou d’une mesure à l’autre.`),
    bracketSpan: fixed(1, 'Crochet', 'Ce trait réunit les notes d’un passage : par exemple le temps pendant lequel garder la pédale, ou une mélodie à faire ressortir. Son sens dépend de l’édition.'),
    tupletNum: sign(0, tuplet),
    tupletBracket: sign(1, tuplet),
    voltaBracket: sign(1, (node) => {
        const n = textOf(node), first = n.startsWith('1');
        return say(`Case ${n}`, first ? 'Jouez les mesures sous ce crochet la première fois seulement. Après la reprise, sautez-les et passez directement à la case 2.'
            : `Ces mesures remplacent la case 1 ${n.startsWith('2') ? 'la deuxième fois' : 'à la reprise indiquée'} que l’on passe ici.`, order(['A', 'case 1', 'A', 'case 2']));
    }),
    barLine: sign(5, (node) => barLines[data(node, 'form') ?? 'single'] ?? barLines.single),
    keySig: sign(0, keySignature),
    meterSig: sign(0, timeSignature),
    clef: sign(0, clef),
    mNum: sign(0, (node) => say(`Mesure ${textOf(node)}`, 'Le numéro de la première mesure de la ligne. Il aide à se repérer et à choisir un passage à travailler.')),
    ledgerLines: fixed(6, 'Lignes supplémentaires', 'Ces petits traits prolongent la portée pour les notes trop hautes ou trop basses. Comptez-les comme des lignes ordinaires.'),
    grpSym: fixed(4, 'Accolade', 'Elle réunit les deux portées du piano, à lire en même temps : en général la main droite en haut, la main gauche en bas. Les notes alignées l’une sous l’autre se jouent ensemble.'),
};
