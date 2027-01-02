---
name: cardputer-dev
description: Spécialiste du code d'applications pour le M5Stack Cardputer ADV et zab-os (règles de développement, règles d'écran, déroulé avec maquettes et sons à valider). À utiliser dès qu'il s'agit d'écrire, modifier, corriger, optimiser ou concevoir une application, un jeu, un écran, un son ou un menu pour le Cardputer ou zab-os, même si la demande ne cite pas la skill (« ajoute une appli », « c'est lent », « change cet écran », « ajoute un son »).
---

# Développer pour le Cardputer ADV

Cible : ESP32-S3 à deux cœurs, **sans PSRAM** (la mémoire est comptée), écran 240 × 135, clavier,
carte SD, haut-parleur et micro. Le code de zab-os est dans `C:\_Developpment\zab-os` (`firmware/src`,
`firmware/lib/CardputerWifi`, `firmware/i18n`). On répond à l'utilisateur en français.

## Règles de code

1. **Optimiser.** Ne redessiner que ce qui change. Préparer une fois ce qui peut l'être (tables,
   fenêtre et facteurs d'une FFT). Avant d'optimiser une lenteur, **la mesurer sur l'appareil** : la
   cause est rarement celle qu'on devine (un sonomètre lent relisait ses réglages sur la carte à
   chaque mesure).
   **Règle : aucun écran ne doit scintiller.** Tout écran rafraîchi se compose en double tampon avant
   d'être affiché. L'écran entier demande 64 Ko d'un seul tenant, rarement libres : utiliser
   `CardputerWifi::bufferedScreen(draw)`, qui passe par bandes quand il le faut. `draw` est appelé une
   fois par bande : il dessine avec `gfx()`, `dx()`, `dy()` et ne modifie aucun état. Un simple
   `buffered(0, 0, 240, 135, …)` retombe sur un dessin direct, donc scintille, quand la mémoire manque.
2. **Séparer le son du visuel**, un cœur chacun. L'écran et `loop()` tournent sur le cœur 1
   (`APP_CPU_NUM`) ; la fabrication du son va dans une tâche sur le cœur 0 :
   `xTaskCreatePinnedToCore(audioTask, "nom", 8192, nullptr, 2, nullptr, PRO_CPU_NUM)`.
   Arrêter la tâche proprement avant de quitter l'application, et ne pas dessiner depuis elle.
3. **Pas de lecture de la carte SD dans une boucle qui doit être fluide.** Lire avant, garder en
   mémoire. Cela vaut aussi pour `Config::getInt` / `getString`, qui relisent le fichier à chaque
   appel, et pour le code de dessin passé à `CardputerWifi::buffered`. La lecture d'un son en continu
   depuis la carte est la seule exception : par blocs, avec plusieurs blocs d'avance.
4. **Commenter le code** pour qu'on le comprenne : ce que fait un bloc et surtout pourquoi.

## Règles zab-os

1. **Jamais de texte explicatif** à l'écran, ni ligne de touches en bas. Tout va dans un écran d'aide
   ouvert avec **Fn + Aa** (`c == CardputerWifi::HELP_KEY`), affiché par `Player::drawHelp`.
2. L'écran d'options s'ouvre avec **Fn + Opt** (`c == CardputerWifi::OPTIONS_KEY`).
3. Le wifi passe par le système de zab-os, qui lit la configuration wifi : appeler `ensureWifi()`
   (`apps.h`). Ne pas écrire de connexion à part, ne pas redemander de mot de passe.
4. La connexion se fait au lancement de zab-os. `ensureWifi()` ne reconnecte que si le wifi a été
   coupé : une application qui a besoin du réseau l'appelle, sans écran de connexion à elle.

## Déroulé

1. **Analyser** la demande.
2. **Réfléchir** au moyen le meilleur et le plus optimisé, en regardant d'abord ce que le code a déjà.
3. **Outil externe** nécessaire (sur le PC ou ailleurs) : écrire le script qui l'installe, et dire dans
   l'écran d'aide de l'application qu'un outil externe est nécessaire.
4. **Tout changement visuel** : montrer une image ou un prototype au format du Cardputer ADV
   (240 × 135, agrandi ×3), puis faire valider ou en discuter.
5. **Tout son** : générer **5 propositions**, les faire écouter sur le PC, en discuter, et n'intégrer
   que le son choisi.
6. **Toujours demander avant d'envoyer** dans le Cardputer (oui / non), même si une installation
   précédente a été acceptée. Le Cardputer doit être branché en USB, sur le menu **M5Launcher**.
   L'installation se fait avec la skill `zab-deploy`, sans jamais toucher à M5Launcher.
7. **Copier sur la carte SD** : demander de passer en mode USB (application USB Drive) et attendre la
   validation avant d'écrire.

La compilation seule ne demande pas d'accord.

## Qualité et finitions

- **Écrans :** un espace avant et après « : », textes centrés, rien de coupé, dans chaque langue.
- **Langues :** tout texte en français, anglais, espagnol, allemand et japonais (`firmware/i18n/*.txt`,
  une ligne `en|fr|es|de|ja`), vérifié par `firmware/i18n.py`. Caractères japonais manquants :
  `tools/make_fonts.py`.
- **Sécurité :** ne jamais afficher les codes, mots de passe, jetons ni fichiers personnels de la carte
  (`/config.conf` compris).
- **GitHub :** ni commit ni push sans demande de l'utilisateur, et jamais les histoires privées
  (`assistant-server/stories/`).
- **Style :** pixel art original, grands chiffres en pixels comme le chronomètre
  (`Widgets::drawSmallDigits` pour les petits).

## Avant de dire qu'un développement est fini

1. **Documentation :** mettre le README à jour à chaque changement visible, ainsi que `documentation/`
   si le menu ou les mots clés changent.
2. **Artefacts :** mettre à jour les pages publiées qui décrivent ce qui a changé. Celle du menu est
   « zab-os : l'arbre du menu » (`documentation/menu-zab-os.html`,
   https://claude.ai/artifact/EwwLDAATKJdj5t3kBnMd6S). La republier à la même adresse.
3. **IA Pixel :** pour chaque nouvelle application, Pixel doit pouvoir la **lancer** et, quand elle a
   des données, **interagir avec elles** (les lire, les ajouter, les modifier) si cela a du sens.
   - Lancer : la liste `APPS` de `assistant-server/lang/<langue>/applis.py`, dans les cinq langues. Le
     nom doit être exactement celui du menu (`firmware/src/main.cpp`). Des réglages à l'ouverture
     passent par `appArgs`.
   - Données : une compétence dans `assistant-server/skills/`, ses mots dans `lang/<langue>/`, des
     phrases d'essai dans `tests/`, puis l'aide et `documentation/mots-cles.md`.
   - Vérifier avec `assistant-server/tests/serveur.py` et `tests/langue.py`.
