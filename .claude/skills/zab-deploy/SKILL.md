---
name: zab-deploy
description: Compile zab-os et l'installe sur le Cardputer ADV branché en USB, sans toucher à M5Launcher, et lit ou écrit sa carte SD par le port série. À utiliser dès qu'une application zab-os vient d'être développée ou corrigée, ou quand l'utilisateur dit « déploie », « installe », « flashe », « mets à jour le Cardputer », « copie le firmware », ou veut voir ou déposer des fichiers sur la carte SD du Cardputer.
---

# Déployer zab-os

Le script fait tout le travail ; lance-le avec le Python de PlatformIO, depuis la racine du projet :

```bash
~/.platformio/penv/Scripts/python.exe .claude/skills/zab-deploy/scripts/zab.py deploy
```

## Toujours demander avant de déployer

Avant chaque `deploy`, pose la question à l'utilisateur avec un choix **Oui / Non** (outil `AskUserQuestion`) :
le déploiement est long et il a peut-être d'autres demandes à ajouter avant. Sans « Oui », ne déploie pas
(`build` reste permis pour vérifier que le code compile).

## Workflow après un développement ou une correction

1. Modifie le code dans `firmware/src` (et le README si le comportement change).
2. Lance `deploy` : compilation, installation par le câble, redémarrage, vérification que le Cardputer
   exécute bien la nouvelle version, puis copie de `zab-os.bin` dans `/_favFirmware/Zabuel/` sur sa carte.
3. Dis à l'utilisateur ce qui est installé et ce qu'il doit essayer. La vérification prouve que la
   nouvelle version démarre, pas que la fonction développée marche.

`build` compile seulement. `status` montre les partitions (lecture seule, redémarre le Cardputer).

## Carte SD

zab-os doit être affiché sur son **menu principal** :

```bash
python zab.py sd ls /zab
python zab.py sd get /zab/notepad/note.txt note.txt
python zab.py sd put son.wav /zab/soundbox/son.wav
```

Ne lis que les fichiers nécessaires à la tâche : la carte contient des réglages et des notes personnelles,
et `/config.conf` (M5Launcher) des identifiants à ne jamais afficher.

## Ce que le script touche

- Uniquement la partition `zabos*`. Elle est réécrite sur place (équivaut à la supprimer et réinstaller).
  Si le firmware ne tient plus, elle est agrandie dans l'espace libre qui suit ; les doublons `zabos*`
  sont retirés de la table. L'ancienne table est gardée dans `zab-os/.pio/partitions.before.bin`.
- Jamais M5Launcher (`app0`), le chargeur de démarrage, la NVS (appairages Bluetooth, réglages) ni les
  autres partitions.

N'efface jamais toute la flash et n'utilise pas `pio run -t upload` : cela remplacerait M5Launcher.

## Quand ça échoue

| Message | Cause et remède |
|---|---|
| Cardputer introuvable | pas branché, ou en `USB Drive` / clavier USB : quitter avec `Esc` (`Fn + Esc` dans Keyboard). Demander à l'utilisateur. |
| zab-os ne répond pas | une application est ouverte : revenir au menu. Une version sans accès série ne répond jamais : faire un `deploy` d'abord. |
| un autre firmware occupe la place | zab-os absent et un autre firmware installé : demander à l'utilisateur, ne rien supprimer de sa part. |
| pas assez de place | réduire le firmware, ou demander à l'utilisateur quelle partition libérer. |

Si l'écriture est interrompue, relancer `deploy` : M5Launcher n'est pas touché et le Cardputer reste
accessible par le câble (au pire, maintenir `G0` en le branchant).
