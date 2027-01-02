---
name: zab-os-refresh-screens
description: Rafraîchit les captures d'écran de zab-os après un changement de menu ou d'applications : icônes du menu, arbre (artefact et page du README), onglet Arborescence de Zab-OS Installer, captures de chaque application, et leur mise à jour dans le README. À utiliser quand l'utilisateur demande de refaire les captures, de mettre à jour l'arborescence du menu ou les images du README, ou après avoir ajouté, renommé ou déplacé une application dans le menu de zab-os.
---

# Rafraîchir les captures de zab-os

Ce déroulé refait, dans l'ordre, tout ce qui dépend des captures d'écran du Cardputer : les icônes du
menu, l'artefact et les pages qui montrent l'arbre, l'onglet Arborescence de Zab-OS Installer, les
captures de chaque application, et leur placement dans le README. Le lancer en entier après avoir ajouté,
renommé ou déplacé une application ; un sous-ensemble (captures d'une seule application, par exemple)
suffit après une retouche visuelle locale.

**Montrer chaque résultat avant de passer à l'étape suivante** (icônes, arbre, captures) : règle de la
skill `cardputer-dev`, qui s'applique aussi ici.

## 0. Avant de commencer

Le Cardputer doit porter une **version de capture** du firmware, qui répond aux commandes `ZAB ...` par
le câble (le firmware ordinaire les ignore) :

```powershell
PLATFORMIO_BUILD_FLAGS=-DZAB_CAPTURE=1 ~/.platformio/penv/Scripts/python.exe .claude/skills/zab-deploy/scripts/zab.py deploy --no-card
```

Demander à l'utilisateur de **brancher le Cardputer en USB** et de **lancer zab-os**, puis, au premier
démarrage de cette version, de taper son **code PIN** à la main sur l'appareil (ou `Esc` pour rester en
mode local) : ce script ne redémarre plus jamais zab-os ensuite, donc ne le redemande jamais.

Une fois les captures de ce déroulé terminées (étapes 1 à 6), **réinstaller la version ordinaire** avec
la skill `zab-deploy` (`deploy`, sans le flag) : ne jamais laisser le Cardputer de l'utilisateur sur la
version de capture.

## 1. Icônes et arbre du menu

```powershell
~/.platformio/penv/Scripts/python.exe tools/capture_apps.py captures_menu --menu
```

Une capture par entrée du menu (icône + nom), rangée dans `captures_menu/<dossier>/.../- <nom>.png`. Le
script vérifie sa position à chaque pas (`ZAB WHERE`) et saute sans rien presser au hasard toute entrée
absente du menu réel (`shown()` dans `firmware/src/main.cpp`) : une absence inattendue dans le résultat
veut dire que le menu diffère de `tools/zab_menu.py` (voir plus bas).

```powershell
python tools/build_menu_views.py
```

(Avec le Python système, qui a Pillow — pas celui de PlatformIO, qui a pyserial mais pas Pillow.) Ce
script recadre chaque icône (coins rendus transparents) dans `documentation/screens/menu-icons/<slug>.png`
— le même fichier que lit Zab-OS Installer, via la même règle de nommage (`PathKey`/`Slug` dans
`installer/ZabOSInstaller.cs`) — puis régénère :

- `documentation/menu-zab-os-niveaux.html` et `documentation/menu-zab-os-arbre.html` (pages interactives) ;
- `documentation/arborescence-menu.png` (image figée, pour un lien externe).

Il affiche en fin d'exécution toute entrée du menu sans capture retrouvée : ne jamais deviner une icône
manquante, la reporter à l'utilisateur.

**Une nouvelle application ou un nouveau dossier** doit déjà être dans `tools/zab_menu.py` (`MENU`,
`SKIPPED`) pour apparaître à l'étape précédente et ici — c'est la référence commune à
`tools/capture_apps.py` et `tools/build_menu_views.py`, tenue à jour à la main dans le même ordre que
`firmware/src/main.cpp`. L'ajouter d'abord si ce n'est pas déjà fait, avant de relancer les deux commandes
ci-dessus.

**Artefact publié :** si un changement d'arbre est visible, republier « zab-os : l'arbre du menu »
(`documentation/menu-zab-os.html`, https://claude.ai/artifact/EwwLDAATKJdj5t3kBnMd6S) à la même adresse,
comme le demande la skill `cardputer-dev`.

## 2. Vérifier l'arbre dans Zab-OS Installer

`installer/ZabOSInstaller.cs` garde sa **propre copie** du menu (`MenuTree`, en C# : aucun import possible
depuis Python). Si `tools/zab_menu.py` a changé, répercuter le même changement dans `MenuTree`, dans le
même ordre.

```powershell
cd installer
.\build.cmd
.\ZabOSInstaller.exe
```

Ouvrir l'onglet **Arborescence** et vérifier (capture d'écran à l'appui) :

- chaque nouvelle entrée a son icône (elle vient de `documentation/screens/menu-icons/`, régénérées à
  l'étape 1) ;
- cliquer sur une application la coche/décoche ; cliquer sur un dossier fait de même pour tout son
  contenu ; les compteurs et le panier suivent.

Fermer l'application avant de continuer (elle verrouille son `.exe`, nécessaire pour un prochain build).

## 3. Captures de chaque application

Proposer d'abord à l'utilisateur de lancer cette étape (elle prend du temps sur le Cardputer). Les
scénarios (touches à jouer avant la capture) sont dans `APPS` (`tools/capture_apps.py`) : une application
qui n'y figure pas prend le scénario par défaut (2,5 s d'attente puis capture), qui suffit à une appli déjà
entièrement affichée à l'ouverture ; une nouvelle application avec un écran d'introduction, un choix de
mode, ou qui mérite plusieurs captures a besoin d'un scénario dédié (voir les exemples déjà dans `APPS`).

```powershell
~/.platformio/penv/Scripts/python.exe tools/capture_apps.py catalog/screens "Nom App 1" "Nom App 2"
```

(Sans nom d'application, seules celles listées dans `APPS` sont rejouées — pour tout recapturer, donner
la liste complète de `python tools/zab_builder.py list`, hors `MeshChat` qui ne se pilote pas par le câble
— `USB Drive`, elle, se capture normalement : voir `tools/zab_menu.py`.) Les captures vont dans
`catalog/screens/<Application>/NN.png` : c'est ce que montre le carrousel de Zab-OS Installer, sans rien
à reporter ailleurs pour cette partie-là.

Le script signale en fin d'exécution deux captures aux pixels quasi identiques pour une même application :
souvent un scénario qui n'a pas atteint l'appli (écran d'introduction non refermé, menu USB/Bluetooth) —
à corriger dans `APPS` plutôt qu'à ignorer.

**Piège Bluetooth (BLE Scanner, BLE Radar) :** `launch()` (`firmware/src/main.cpp`) libère la mémoire
Bluetooth à l'ouverture de toute application qui ne la demande pas (voir la table juste en dessous). Si une
autre application passe avant BLE Scanner/BLE Radar dans la même session, leur capture montre l'écran
« Redémarrage pour Bluetooth » au lieu de l'appli — sans erreur du script, donc sans avertissement. Les
capturer juste après un redémarrage de zab-os (`ZAB REBOOT` par le câble, ou rebrancher), avant toute autre
application, ou vérifier l'image obtenue avant de la placer dans le README.

## 4. Mettre les captures du README à leur place

Le README utilise un **second jeu d'images**, choisies à la main : `documentation/screens/<nom>.png`,
une ou deux par application, intégrées dans sa section (`<img src="documentation/screens/...">`). Le nom
de fichier n'est pas toujours celui de l'application (ex. `mp3-player.png` pour Music Player,
`worldclock.png` pour World Clock) : chercher le nom exact déjà utilisé dans la section de l'application
avant de choisir un fichier.

Pour chaque application capturée à l'étape 3 :

1. Repérer sa section dans le README et le(s) nom(s) de fichier déjà utilisés (ou choisir un nom en
   kebab-case s'il n'y en a pas encore).
2. Copier la meilleure capture de `catalog/screens/<Application>/` vers
   `documentation/screens/<nom-choisi>.png` (convertir en PNG si la capture est dans un autre format).
3. Si une nouvelle application n'a pas encore de section, en ajouter une (modèle : une section `##` par
   application ou groupe, une image centrée, un tableau touches/actions si besoin — voir une section
   existante du même menu pour le format).

## 5. Installer : captures obsolètes

Vérifier si `documentation/screens/installer.png` (vue Toutes/Cartes) et
`documentation/screens/installer-arbre.png` (onglet Arborescence) montrent encore l'état actuel de
l'application (nombre d'applications, onglets, disposition) : sinon, reprendre deux captures de
Zab-OS Installer (ordinateur, pas le Cardputer) et les remplacer.

## À la fin

- Réinstaller la version ordinaire du firmware (skill `zab-deploy`, sans `ZAB_CAPTURE`).
- Dire à l'utilisateur ce qui a changé (icônes, arbre, applications capturées, sections du README
  modifiées) et ce qui reste à vérifier à l'œil (texte des nouvelles sections, cohérence des captures).
- Ne committer et ne pousser sur GitHub qu'à la demande explicite de l'utilisateur.
