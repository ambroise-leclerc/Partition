# Développer Partition

## Organisation

```text
piano USB ── partition.midi ──┐
                              ├── partition.studio ── Host.hpp ── WebFront ── ui/ (TypeScript)
partition.practice (moteur) ──┘        │
partition.score, .engraving, .pedagogy, .library, .synth
```

- **Le C++ tient le temps et juge.** Un seul verrou protège le studio ; un fil avance le moteur toutes les 2 ms. Une touche
  est jugée à l'instant où CoreMIDI la livre, sans passer par la page.
- **Le moteur n'a pas d'horloge** : on lui donne l'heure. Les tests choisissent donc le temps.
- **La page montre.** Elle reçoit la position quatre fois par seconde et avance entre-temps au même rythme.
- Ce qui traverse le pont est décrit dans `src/app/Host.hpp` ; `ui/bridge.ts` suit le même ordre de champs. Les deux
  se modifient ensemble.

## Tests

```sh
ctest --preset mac -j4
```

Les tests ne font aucun bruit et ignorent le vrai piano. Pour essayer la fenêtre sans piano :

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

## Régénérer la partition

```sh
python3 -I tools/ly2musicxml.py assets/sources/fur_Elise_WoO59.ly assets/scores/fur-elise.musicxml
python3 -I tools/check_score.py assets/scores/fur-elise.musicxml assets/sources/fur_Elise_WoO59.mid
```

La seconde commande signale trois écarts attendus, les trois petites notes, et se termine donc avec le code 1.
