# D'où viennent les partitions et les bibliothèques

## Le catalogue

Le catalogue propose 1 277 partitions pour piano. Elles viennent de
[Keyframe library](https://github.com/NobiDevs/keyframe-library), qui a retenu 1 602 fichiers de
[PDMX](https://zenodo.org/records/15571083), un ensemble de partitions MusicXML que leurs auteurs ont publiées sur MuseScore avec la mention
« domaine public » ou « CC0 ».

PDMX est décrit dans : Phillip Long, Zachary Novack, Taylor Berg-Kirkpatrick et Julian McAuley,
[*PDMX: A Large-Scale Public Domain MusicXML Dataset for Symbolic Music Processing*](https://arxiv.org/abs/2409.10831v2), 2024. Ses métadonnées sont sous licence CC-BY 4.0.

L'application ne contient que la liste (`assets/catalogue.json`). Chaque partition est téléchargée quand vous la demandez, depuis GitHub ou, s'il ne
répond pas, depuis jsDelivr. L'adresse désigne une version précise des fichiers et leur taille est vérifiée.

**Le tri.** `tools/catalogue.py` a écarté 325 fichiers : ceux qui ont plus de deux portées, ceux où une main ne joue presque pas, ceux que l'application ne
dessine pas en entier, les essais, et les morceaux ou arrangements récents publiés sous un nom ancien. Les titres courants ont été traduits.

**Le classement.** L'époque se déduit du compositeur ; le genre et le thème, des mots du titre. Il reste donc des erreurs, et des « Autres pièces ».

**Le niveau** est une estimation. Un calcul s'appuie sur la vitesse, les écarts, les accords, l'indépendance des mains et la longueur, réglé sur 184 partitions
dont la difficulté est connue. Vérifié sur des recueils laissés de côté, il se trompe en moyenne de 0,58 niveau sur cinq, et tombe à un niveau près dans 81 % des cas.

**Les droits.** Tous les compositeurs sont morts avant 1955. La mention « domaine public » est celle de la personne qui a saisi la partition : nous ne
l'avons pas vérifiée une par une. Si une partition n'a pas sa place ici, [signalez-la](https://github.com/ambroise-leclerc/Partition/issues).

## La partition fournie

*Für Elise* vient du [projet Mutopia, pièce 931](https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=931), saisie par Stelios Samelis d'après l'édition
Breitkopf & Härtel de 1888 et placée par lui dans le domaine public. Les fichiers d'origine sont dans `assets/sources` ; `tools/ly2musicxml.py` en tire
`assets/scores/fur-elise.musicxml`. Comparée au MIDI de Mutopia par `tools/check_score.py`, la partition donne 902 notes identiques ; seules trois petites notes
diffèrent, parce que le MIDI leur donne une durée.

Les éditions ne sont pas toutes d'accord. À la mesure 7 et à ses reprises (21, 44, 58, 88, 102), celle-ci donne un mi là où d'autres donnent un ré. Si vous avez
appris la version avec le ré, l'application signalera donc cette note comme fausse. Cette édition ne contient pas de doigtés.

## Trouver d'autres morceaux

L'application ouvre le MusicXML (`.musicxml`, `.xml`, `.mxl`).

| Source | Ce qu'on y trouve | À vérifier |
| --- | --- | --- |
| [Mutopia](https://www.mutopiaproject.org) | Partitions LilyPond, PDF et MIDI, libres | Pas de MusicXML : il faut convertir |
| [IMSLP](https://imslp.org) | Le plus grand fonds du domaine public, surtout en PDF numérisé | Les droits varient selon l'édition et le pays |
| [MuseScore](https://musescore.com) | Partitions partagées par leurs auteurs, exportables en MusicXML | La licence indiquée sur chaque page |

Une œuvre du domaine public peut être publiée dans une édition récente encore protégée : c'est l'édition qu'il faut vérifier.

## Les bibliothèques

| Bibliothèque | Rôle | Licence |
| --- | --- | --- |
| [WebFront](https://github.com/BareNative/WebFront) | la fenêtre et le lien avec l'interface | Apache-2.0 ou CeCILL-B, au choix |
| [Verovio](https://www.verovio.org) | le dessin des partitions | LGPL-3.0 |
| [miniaudio](https://miniaud.io) | la sortie du son, hors macOS | domaine public ou MIT-0, au choix |

Verovio est téléchargé à la compilation et lié statiquement. Si vous distribuez l'application compilée, joignez sa licence et permettez de la relier avec une
autre version de Verovio, par exemple en donnant les sources.
