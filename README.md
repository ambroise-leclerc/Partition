# Partition

**Branchez votre piano, posez les mains, jouez : la partition vous écoute et avance avec vous.**

![La fenêtre de Partition pendant que l'on joue un prélude de Bach : les notes justes sont vertes sur la portée, une fausse note est marquée d'une croix, les notes suivantes descendent vers le clavier](docs/images/partition.webp)

Partition est une application libre pour apprendre le piano et travailler ses morceaux. Elle réunit sur un même écran :

- **la partition**, telle qu'un pianiste la lit. Chaque note jouée s'y inscrit aussitôt : en vert si elle est juste, par une croix à
  la hauteur de la touche si elle est fausse ;
- **les notes qui descendent** vers le clavier, comme dans les vidéos d'apprentissage : bleu pour la main droite, orange pour la gauche ;
- **le clavier**, où la prochaine touche à jouer est marquée d'un point.

Elle reconnaît les pianos numériques reliés en USB (MIDI), même branchés après l'ouverture. Sans piano, on joue sur l'écran ou avec les touches de l'ordinateur.

[Essayer un court extrait dans le navigateur](https://ambroise-leclerc.github.io/Partition/)

## Travailler un morceau

Il n'y a pas de bouton à chercher : **jouez la première note, le morceau commence.** Trois modes règlent la suite.

| Mode | Ce qui se passe | Quand s'en servir |
| --- | --- | --- |
| **Écouter** | L'application joue, la partition défile. | Pour découvrir le morceau. |
| **Attente** | La partition s'arrête sur chaque note jusqu'à ce que vous jouiez la bonne. | Pour apprendre les notes, sans se presser. |
| **Rythme** | La partition avance au tempo choisi, de 30 à 120 %. Chaque note est dite juste, en avance, en retard ou manquée. | Pour jouer en mesure. |

Vous pouvez travailler une main pendant que l'application joue l'autre, choisir quelques mesures en glissant sur la partition, les
répéter en boucle et laisser le tempo monter à mesure que vous progressez.

**Un signe vous échappe ?** Laissez la souris un instant dessus, ou gardez le doigt posé : une infobulle explique, pour un débutant, ce que
c’est et comment le jouer, souvent avec un dessin. Cela vaut pour les signes (trille, armure, liaisons…) comme pour les mentions en italien, en
français ou en allemand (« smorzando », « cédez »…).

Si vous ne savez pas par où commencer, suivez le **parcours**. Il découpe le morceau en passages d'environ quatre mesures, chacun
en huit étapes : écouter, main droite, main gauche, les deux, puis de plus en plus vite et avec de moins en moins d'aide. Les passages acquis
reviennent quelques jours plus tard, pour ne pas les oublier. Après chaque essai, un bilan montre les mesures à reprendre.

Ces choix viennent d'études sur l'apprentissage de la musique ; [les voici, avec leurs réserves](docs/PEDAGOGIE.md).

## Trouver des partitions

![Le catalogue : les époques et les compositeurs sur une frise, les filtres par niveau, genre et thème, et les partitions trouvées](docs/images/catalogue.webp)

La **Bibliothèque** donne accès à près de 1 300 partitions libres de droits, de la Renaissance au début du XXᵉ siècle. Cherchez un titre, un
compositeur ou un opus, ou parcourez le catalogue par **époque, compositeur, genre, thème, niveau et durée**. Un clic télécharge la
partition et l'ouvre ; elle reste ensuite disponible hors connexion.

Vous y trouverez aussi des exercices de lecture, des gammes avec leurs doigtés et des accords brisés. Pour ajouter vos propres partitions, déposez dans la
fenêtre un fichier MusicXML (`.musicxml`, `.xml` ou `.mxl`), le format d'échange de MuseScore, Finale, Sibelius et Dorico.

À l'ouverture, l'application reprend la dernière partition utilisée.

> Les partitions du catalogue ont été saisies par des musiciens bénévoles, et leur qualité varie. Le niveau indiqué est une estimation
> calculée d'après les notes. [D'où elles viennent](docs/SOURCES.md).

## Sur quels appareils

<img src="docs/images/telephone.webp" width="250" align="right" alt="Partition sur un téléphone : la partition en haut, les notes qui descendent et le clavier en bas">

L'application s'ouvre dans sa propre fenêtre. L'affichage s'adapte à la taille de l'écran, du grand moniteur au téléphone.

| Système | État |
| --- | --- |
| **macOS** (Apple Silicon) | Compilé et testé ; c'est le système principal du projet. |
| **Linux** | Compilé et testé sous Ubuntu, avec un piano simulé. |
| **iPhone et iPad** | Compilé et ouvert sur le simulateur, pas encore sur un appareil. |
| **Android** 9 ou plus récent | Code écrit, à essayer. |
| **Windows** 10 ou 11 | Code écrit, à essayer. |

Il n'y a pas encore de version prête à installer : il faut compiler l'application, comme expliqué ci-dessous. Si vous l'essayez sur l'un des systèmes encore
peu testés, [vos retours](https://github.com/ambroise-leclerc/Partition/issues) sont précieux.

<br clear="right">

## Compiler et lancer

Il faut CMake 3.31, Ninja et un compilateur C++23 qui accepte les modules. Les bibliothèques sont téléchargées à la première compilation.

**macOS**

```sh
brew install cmake ninja llvm
git clone https://github.com/ambroise-leclerc/Partition.git && cd Partition
cmake --preset mac && cmake --build --preset mac
open build/Partition.app
```

**Linux** (Ubuntu 25.10 ou plus récent)

```sh
sudo apt install git cmake ninja-build clang clang-tools libasound2-dev libwebkitgtk-6.0-dev
git clone https://github.com/ambroise-leclerc/Partition.git && cd Partition
cmake --preset linux && cmake --build --preset linux
build/Partition
```

**Windows** (dans l'invite de commandes de Visual Studio)

```bat
git clone https://github.com/ambroise-leclerc/Partition.git && cd Partition
cmake --preset windows && cmake --build --preset windows
build\Partition.exe
```

Pour iPhone, iPad et Android, suivez [le guide de développement](docs/DEVELOPPEMENT.md#téléphones-et-tablettes).

Pour utiliser votre navigateur au lieu de la fenêtre de l'application, ajoutez `--browser` à la commande.

## Vos données

Vos partitions et votre journal de travail restent sur votre appareil. L'application n'a ni compte, ni publicité, ni mesure d'audience. Elle ne se
connecte à Internet que lorsque vous téléchargez une partition du catalogue.

## Ce qu'elle ne fait pas encore

- Les nuances (jouer fort ou doucement) et la pédale ne sont pas évaluées.
- Les doigtés ne s'affichent que si la partition en contient.
- Les fichiers MIDI ne sont pas acceptés : ils n'indiquent ni la main qui joue ni l'écriture des notes.
- Hors du Mac, le piano de l'application est un son calculé, plus simple que celui d'un vrai piano.

## Contribuer

Partition est écrite en C++23 avec modules, et son interface en TypeScript. Elle repose sur
[WebFront](https://github.com/BareNative/WebFront) pour la fenêtre et sur [Verovio](https://www.verovio.org) pour dessiner les partitions ;
[cppmcache](https://github.com/ambroise-leclerc/cppmcache) accélère les compilations s'il est installé. Le [guide de développement](docs/DEVELOPPEMENT.md) explique
l'organisation du code, les tests et la façon de modifier l'interface.

## Licence

Partition est un logiciel libre sous [licence CeCILL 2.1](LICENSE), compatible avec la GNU GPL ([version anglaise](LICENSE.en)). Les bibliothèques et les
partitions gardent leur propre licence : [en voici la liste](docs/SOURCES.md).
