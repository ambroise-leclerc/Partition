# Développer Partition

## Organisation

```text
piano ────── partition.midi ──┐
                              ├── partition.studio ── Host.hpp ── WebFront ── ui/ (TypeScript)
partition.practice (moteur) ──┘        │
partition.score, .engraving, .pedagogy, .exercises, .library, .synth, .tone
```

| Dossier | Contenu |
| --- | --- |
| `src/core` | un module C++ par sujet, sans rien de propre à un système |
| `src/platform` | le piano et le son de chaque système |
| `src/app` | le démarrage : `Main.cpp` (ordinateurs), `MainIos.cpp`, `MainAndroid.cpp` ; `Host.hpp` relie le studio à la page |
| `ui` | la page, en TypeScript, la même partout |
| `platform` | ce qu'il faut autour du programme : projet Android, lanceur Linux |

| Système | Fenêtre | Piano | Son |
| --- | --- | --- | --- |
| macOS | WKWebView | CoreMIDI | AudioToolbox |
| iOS | WKWebView | CoreMIDI | miniaudio et `partition.tone` |
| Linux | WebKitGTK | ALSA | miniaudio et `partition.tone` |
| Windows | WebView2 | WinMM | miniaudio et `partition.tone` |
| Android | WebView | MidiManager, en Java | miniaudio et `partition.tone` |

- **Le C++ tient le temps et juge.** Un seul verrou protège le studio ; un fil avance le moteur toutes les 2 ms. Une touche
  est jugée à l'instant où le système la livre, sans passer par la page.
- **Le moteur n'a pas d'horloge** : on lui donne l'heure. Les tests choisissent donc le temps.
- **La page montre.** Elle reçoit la position quatre fois par seconde et avance entre-temps au même rythme.
- Ce qui traverse le pont est décrit dans `src/app/Host.hpp` ; `ui/bridge.ts` suit le même ordre de champs. Les deux
  se modifient ensemble.

## Tests

```sh
ctest --preset mac -j4      # ou linux, windows
```

`.github/workflows/build.yml` compile l'application pour les cinq systèmes, lance les tests sur ordinateur et ouvre l'application sur un simulateur
d'iPhone et un émulateur Android.

Les tests ne font aucun bruit et ignorent le vrai piano. Sous Linux, ils ont besoin du séquenceur d'ALSA (`/dev/snd/seq`), sans quoi celui de l'instrument est passé. Pour essayer la fenêtre sans piano :

```sh
PARTITION_SILENT=1 PARTITION_DATA=/tmp/partition PARTITION_INSTRUMENT="Piano virtuel" build/partition_dev
printf 'on 76\nwait 200\noff 76\n' | build/virtual_piano
```

| Variable | Effet |
| --- | --- |
| `PARTITION_SILENT` | aucun son |
| `PARTITION_DATA` | un autre dossier que celui de l'utilisateur |
| `PARTITION_INSTRUMENT` | n'écouter que l'instrument de ce nom |

## Modifier l'interface

`build/partition_dev` ouvre la page avec l'environnement de développement de WebFront. Dans son terminal, ou par MCP :
`wf install` (la première fois), `wf dev main`, `wf check`, puis **`wf embed PartitionUI`**, qui régénère
`generated/PartitionUI.hpp`. Ce fichier est celui que l'application compile : sans cette étape, elle garde l'ancienne page.

Ce programme laisse la page prévisualisée appeler le C++ sans prouver qu'elle est la fenêtre de l'application. Il est réservé
au développement et n'est pas inclus dans `Partition.app`.

## Téléphones et tablettes

**iPhone et iPad.** Il faut Xcode, en plus des outils du Mac. Xcode ne fournit pas l'outil qui analyse les modules : c'est donc le Clang de Homebrew qui compile, avec le
SDK de Xcode.

```sh
cmake --preset ios-simulator && cmake --build --preset ios-simulator
xcrun simctl boot "iPhone 17"
xcrun simctl install booted build-ios-simulator/Partition.app
xcrun simctl launch booted org.partition.app
```

Le préréglage `ios-device` compile pour un appareil. Il faut ensuite signer `Partition.app` avec votre certificat de développeur.

**Android.** Il faut le SDK avec le NDK 30.0.14904198 et CMake 3.31.6, un JDK 17, Gradle 9, et une copie de WebFront à côté du projet
(ou `-PwebfrontDir=<chemin>`), à la révision nommée dans `cmake/Dependencies.cmake`.

```sh
gradle -p platform/android :app:assembleRelease
adb install platform/android/app/build/outputs/apk/release/app-release.apk
```

Cet APK est signé avec la clé de débogage : il s'installe à la main, mais ne peut pas être publié ainsi.

## Régénérer le catalogue

```sh
git clone https://github.com/NobiDevs/keyframe-library.git /tmp/keyframe
cmake --build --preset mac --target measure_scores
find /tmp/keyframe/scores -name '*.mxl' | build/measure_scores > /tmp/mesures.jsonl
python3 -I tools/catalogue.py /tmp/keyframe /tmp/mesures.jsonl assets/catalogue.json
```

La mesure lit et dessine les 1 602 partitions, soit une dizaine de minutes ; partagez la liste entre plusieurs processus pour aller plus vite. Le script affiche ce
qu'il écarte et l'erreur de son estimation des niveaux.

## Régénérer la partition fournie

```sh
python3 -I tools/ly2musicxml.py assets/sources/fur_Elise_WoO59.ly assets/scores/fur-elise.musicxml
python3 -I tools/check_score.py assets/scores/fur-elise.musicxml assets/sources/fur_Elise_WoO59.mid
```

La seconde commande signale trois écarts attendus, les trois petites notes, et se termine donc avec le code 1.
