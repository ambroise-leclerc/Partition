# Partition

Apprendre le piano, et en jouer, avec une partition qui suit ce que vous jouez.

**[Page de présentation](https://ambroise-leclerc.github.io/Partition/)** : le début de Für Elise s'y joue dans le navigateur.

![La fenêtre de Partition : la partition de Für Elise, les notes en cascade, le clavier et le parcours de travail](docs/images/partition.webp)

Partition affiche une partition de piano gravée, écoute le piano branché en USB et écrit sur la portée ce que vous
jouez : les notes justes passent au vert, les fausses apparaissent en croix à la hauteur jouée. Sous la partition, les
notes descendent en cascade sur un clavier (main droite en bleu, main gauche en orange). Le premier morceau est
**Für Elise** de Beethoven, en entier.

C'est une application macOS en C++23 avec modules, dont la fenêtre est faite avec
[WebFront](https://github.com/BareNative/WebFront) et la compilation accélérée par
[cppmcache](https://github.com/ambroise-leclerc/cppmcache).

## Construire et lancer

Il faut macOS sur Apple Silicon, CMake 3.31 ou plus récent, Ninja et le Clang de Homebrew (`brew install cmake ninja llvm`).
WebFront est pris dans `../WebFront` s'il s'y trouve, sinon téléchargé ; Verovio, qui grave la partition, est téléchargé.

```sh
git clone https://github.com/ambroise-leclerc/Partition.git
cd Partition
cmake --preset mac
cmake --build --preset mac
open build/Partition.app
```

cppmcache est utilisé s'il est trouvé dans le `PATH`, dans `~/.local/bin` ou à côté du projet
(`-DPARTITION_CPPMCACHE=<chemin>` pour le désigner, `OFF` pour s'en passer).

## Jouer

Pour commencer, jouez simplement la première note du passage : elle le lance, sans toucher à l'ordinateur. En mode Rythme, elle
remplace le décompte. Après une pause, la prochaine note attendue fait reprendre. À la fin d'un passage, attendez une seconde
avant de le relancer ainsi. Ce démarrage se désactive dans les réglages.

Branchez le piano, avant ou après avoir ouvert l'application : il est reconnu tout seul, et l'application s'en sert
aussi pour jouer ses exemples. Sans piano, la souris et le clavier du Mac jouent les notes, et le Mac les fait entendre.

| Mode | Ce qu'il fait |
| --- | --- |
| Écouter | L'application joue le passage ; la partition défile. |
| Attente | La partition s'arrête à chaque note tant que les bonnes touches n'ont pas été jouées. |
| Rythme | La partition avance seule au tempo choisi, après une mesure de décompte ; chaque note est jugée juste, en avance, en retard, fausse ou manquée. |

- **Mains** : gauche, droite ou les deux ; l'application joue l'autre main, et l'attend en mode Attente.
- **Passage** : glissez sur la partition pour choisir des mesures ; cliquez sur une note pour partir de là.
- **Aides** : toutes, sans le nom des notes, partition seule, ou de mémoire (la partition se dévoile en jouant). Quand
  elles sont masquées et que vous êtes bloqué, la touche attendue finit par s'éclairer.
- **Boucle, métronome, tempo** de 30 à 120 %, et un tempo progressif dans les réglages.
- **Parcours** : le morceau est découpé en passages d'environ quatre mesures, travaillés en huit étapes. L'application
  conseille la suite et fait revenir les passages acquis un autre jour. [Pourquoi ces choix](docs/PEDAGOGIE.md).
- **Bilan** : vous vous jugez d'abord, puis vous voyez la justesse, le rythme et les erreurs par mesure ; un bouton
  permet de se réécouter, un autre de travailler en boucle les mesures fautives.
- **Morceaux** : exercices de lecture, gammes doigtées, et import de vos fichiers MusicXML (`.musicxml`, `.xml`, `.mxl`).
  [Où en trouver de libres](docs/SOURCES.md).

Vos partitions importées et votre journal de travail restent sur ce Mac, dans
`~/Library/Application Support/Partition`. L'application n'envoie rien sur le réseau.

## Limites connues

- L'édition de Für Elise retenue ne contient pas de doigtés. Ceux d'un fichier importé sont affichés.
- Les nuances jouées et l'usage de la pédale ne sont pas jugés.
- L'import accepte le MusicXML, pas le MIDI : un fichier MIDI ne contient ni les mains ni l'écriture des notes.
- macOS seulement, l'accès au piano et au son passant par CoreMIDI et AudioToolbox.

## Le code

`src/core` contient un module par sujet : `partition.score` (lecture du MusicXML), `partition.practice` (le moteur qui
avance et juge, sans horloge propre), `partition.pedagogy`, `partition.exercises`, `partition.engraving` (Verovio),
`partition.midi`, `partition.synth`, `partition.library` et `partition.studio`, qui les réunit. `src/app` est la fenêtre,
`ui` la page en TypeScript. Voir [docs/DEVELOPPEMENT.md](docs/DEVELOPPEMENT.md).

## Licence

Partition est un logiciel libre sous [licence CeCILL 2.1](LICENSE), compatible avec la GNU GPL. La
[version anglaise](LICENSE.en) fait également foi.

Ce qui vient d'ailleurs garde sa licence :

- **Für Elise** : saisie par Stelios Samelis pour [Mutopia](https://www.mutopiaproject.org/cgibin/piece-info.cgi?id=931),
  domaine public.
- **[Verovio](https://www.verovio.org)** : LGPL-3.0, téléchargé à la construction et lié statiquement. Si vous distribuez
  l'application compilée, joignez sa licence et permettez de la relier avec une autre version de Verovio, par exemple en
  donnant les sources.
- **[WebFront](https://github.com/BareNative/WebFront)** : Apache-2.0 ou CeCILL-B, au choix.
