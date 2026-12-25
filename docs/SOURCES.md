# Les partitions

## Für Elise

La partition vient du [projet Mutopia, pièce 931](https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=931), saisie par
Stelios Samelis d'après l'édition Breitkopf & Härtel de 1888 et placée par lui dans le domaine public. Les fichiers
d'origine sont dans `assets/sources` ; `tools/ly2musicxml.py` en tire `assets/scores/fur-elise.musicxml`.

`tools/check_score.py` compare le résultat au MIDI de Mutopia : 902 notes identiques en hauteur et en position. Seules les
trois petites notes diffèrent, parce que le MIDI leur donne une durée.

Les éditions ne sont pas toutes d'accord. À la mesure 7 et à ses reprises (21, 44, 58, 88, 102), celle-ci donne un mi là
où d'autres donnent un ré. Si vous avez appris la version avec le ré, l'application signalera donc cette note comme fausse.
Cette édition ne contient pas de doigtés.

## Trouver d'autres morceaux

L'application importe le MusicXML (`.musicxml`, `.xml`, `.mxl`).

| Source | Ce qu'on y trouve | À vérifier |
| --- | --- | --- |
| [Mutopia](https://www.mutopiaproject.org) | Partitions LilyPond, PDF et MIDI, libres | Pas de MusicXML : il faut convertir |
| [IMSLP](https://imslp.org) | Le plus grand fonds du domaine public, surtout en PDF numérisé | Les droits varient selon l'édition et le pays |
| [musetrainer/library](https://github.com/musetrainer/library) | MusicXML pour piano | La mention de droits de chaque fichier : celle du Für Elise doigté nomme un éditeur, il n'a donc pas été repris |
| Dépôts tirés de PDMX, comme [keyframe-library](https://github.com/NobiDevs/keyframe-library) et [pd-score-corpus](https://github.com/GCraftsman/pd-score-corpus) | MusicXML annoncé comme du domaine public | Qualité inégale, saisies d'amateurs |

Une œuvre du domaine public peut être publiée dans une édition récente encore protégée : c'est l'édition qu'il faut vérifier.
