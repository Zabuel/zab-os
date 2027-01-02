# Firmwares Cardputer

- `firmware/` : le firmware zab-os (ESP32-S3, PlatformIO).
- `assistant-server/` : le serveur de l'assistant vocal, à lancer sur le PC ([mode d'emploi](assistant-server/README.md)).
- `documentation/` : les aide-mémoire, dont les [mots clés de l'assistant](documentation/mots-cles.md) et l'[arbre du menu](documentation/menu-zab-os.md).
- `sdcard/` : le contenu à copier sur la carte SD pour bien démarrer ([détails](sdcard/README.md)).
- `tools/` : les scripts qui fabriquent les sons.
- `firmware/lib/CardputerWifi/` : réseaux Wi-Fi enregistrés sur la carte SD.
- `flasher/` : application Windows qui écrit un `.bin` par le port COM.
- `installer/` : [Zab-OS Installer](#personnaliser-zab-os--zab-os-installer), pour composer son firmware application par application.

## Personnaliser zab-os : Zab-OS Installer

**Zab-OS Installer** (`installer/`) est l'application Windows qui sert à **personnaliser zab-os, générer le
firmware et l'envoyer au Cardputer ADV branché en USB**, sans jamais toucher à M5Launcher. Le firmware ne
contient que les applications choisies, ce qui le garde petit, et le catalogue peut grandir sans que tout
doive tenir en même temps dans la partition.

![Zab-OS Installer : le catalogue en tuiles avec les captures, le panier et la jauge de taille](documentation/screens/installer.png)

### Comment ça marche

1. **Choisir.** Les applications sont présentées en tuiles, avec leurs captures d'écran (en carrousel quand il y
   en a plusieurs), leur description et ce qu'elles demandent (serveur sur le PC, Cap LoRa, Wi-Fi). La recherche,
   les sections, le filtre « Cochées / Décochées » et « Tout cocher / décocher » aident à faire son choix.
   `Language` et `Wi-Fi Setup` sont toujours inclus.
2. **Visualiser en arborescence.** L'onglet « Arborescence » montre, directement dans l'application, le même
   arbre que celui du [menu de zab-os](#arborescence-du-menu) : une icône verte a au moins une application
   cochée en dessous, jaune si aucune ne l'est. Cliquer sur l'icône d'une application la coche ou la décoche ;
   cliquer sur celle d'un dossier fait de même pour toutes ses applications. Les autres onglets et les
   compteurs se mettent à jour aussitôt.

   ![Zab-OS Installer : l'onglet Arborescence, applications vertes (cochées) ou jaunes (décochées)](documentation/screens/installer-arbre.png)
3. **Surveiller la taille.** Le panier liste la sélection et la jauge estime le firmware, sur les 3,01 Mo de la
   partition zab-os.
4. **Garder un pack.** « Enregistrer le pack » conserve la sélection sous un nom, à recharger plus tard (le menu
   « Pack » liste les packs déjà enregistrés).
5. **Compiler.** « Compiler sans installer » donne la taille exacte. « Compiler et installer » envoie aussi le
   firmware au Cardputer branché en USB (hors du mode USB Drive) : seule la partition zab-os est réécrite.

À titre d'exemple, tout coché donne 2,81 Mo, et presque rien environ 1,28 Mo. Le Bluetooth pèse à lui seul près
de 0,6 Mo : il n'est inclus que si une application l'emploie. La case **« USB seulement »** retire le Bluetooth
du clavier, de la souris, de la manette et des raccourcis.

### L'installer

Il faut Windows, [PlatformIO](https://platformio.org/) (chaque sélection est recompilée) et un Cardputer ADV
avec M5Launcher. Rien d'autre à télécharger pour l'application, compilée avec le compilateur C# de Windows :

```
installer\build.cmd
installer\ZabOSInstaller.exe
```

Le bouton « Raccourci sur le bureau » crée l'icône de lancement.

### Sans l'interface, et pour les développeurs

- `python tools/zab_builder.py list` liste les applications ;
  `python tools/zab_builder.py build --apps "Dice,Weather" [--usb-only] [--install]` compile une sélection
  (`--profile packs/<nom>.json` pour un pack, `--all` pour tout).
- `tools/zab_mcp.py` (déclaré dans `.mcp.json`) : serveur MCP pour un assistant de code, qui compile et mesure
  des sélections sans rien installer.
- Une nouvelle application s'entre dans le menu avec `ONLY(Nom, runNom)`, plus `HAS_Nom` dans
  `firmware/src/appflags.h`. Sa taille est dans `catalog/sizes.json`, ses liens dans `catalog/extra.json` et ses
  captures dans `catalog/screens/<nom du menu>/`.
- `python tools/import_screens.py D:\zab\screenshot` reprend les captures faites avec `G0` sur le Cardputer
  (dossier `InApp`), en masquant ce qui est personnel.

## Arborescence du menu

Chaque dossier et chaque application avec sa vraie icône du Cardputer, reliés par des traits qui suivent le
parcours du menu (captures refaites avec `python tools/capture_apps.py <dossier> --menu`). Vue interactive
(défilement horizontal) : [documentation/menu-zab-os-arbre.html](documentation/menu-zab-os-arbre.html).
Le même contenu par niveau, en trois blocs indépendants : [documentation/menu-zab-os-niveaux.html](documentation/menu-zab-os-niveaux.html).
C'est aussi ce que montre [l'onglet « Arborescence » de Zab-OS Installer](#personnaliser-zab-os--zab-os-installer),
directement dans l'application.

## zab-os (`firmware/`)

Un seul firmware, avec tout ou avec [les seules applications choisies](#personnaliser-zab-os--zab-os-installer) : au démarrage, un menu en tuiles, rangé en dossiers.
`←→` choisit, Entrée ouvre un dossier ou lance une appli, `↓` ouvre aussi un dossier (marqué d'une
petite flèche), `↑` ou Del remonte d'un niveau, Esc revient au premier niveau. `-` / `=` règlent la
luminosité, `C` change la couleur, `[` / `]` rendent les tuiles du menu plus ou moins transparentes
(de 0 à 100 %, par pas de 10, pour voir le fond d'écran), `Fn + Aa` affiche l'aide. Les écrans ne rappellent plus les touches en bas : `Fn + Aa` les
donne dans les applications, et revoit les règles pendant Brick Breaker, Marble Maze, Tightrope et au choix de
Vocalize. Dans Echo et Word Rain, `H` sert au jeu : les règles sont à l'écran de départ.

Le **code PIN** se tape sur un pavé numérique dessiné : chaque chiffre allume sa touche et joue sa note.

<p align="center">
  <img src="documentation/screens/code-pin.png" width="240" alt="Saisie du code PIN">
</p>

**En fond** : le chronomètre, le compte à rebours, le Pomodoro et le réveil continuent quand on quitte leur
application. Un point après le titre du menu le signale (orange : décompte, vert : chronomètre, rouge : réveil).
À la fin, un bandeau sonne par-dessus l'application en cours ; une touche l'arrête (`Espace` reporte le réveil de
9 minutes). Cardputer éteint, rien ne sonne ; dans Gamepad et Keyboard, l'alerte attend qu'on en sorte.

**Capture d'écran** : le bouton `G0` (BtnGO), dans n'importe quelle application, enregistre l'écran dans
`/zab/screenshot/shot-0001.bmp` (240 × 135) sur la carte SD. La lumière clignote une fois quand c'est fait, trois fois en
cas d'échec (pas de carte). Le bouton est sans effet en mode `USB Drive`.

Au lancement, le code PIN est demandé une fois et le Wi-Fi est connecté pour toutes les applis. Sans réseau qui
réponde, la configuration du Wi-Fi s'ouvre ; `Esc` la passe (comme à la demande du code) : c'est le **mode local**,
où les applis qui ont besoin du Wi-Fi sont cachées. Elles portent de petites barres à côté de leur nom : Web Radio,
Assistant, World Clock, Wi-Fi Transfer et Weather. Elles reviennent dès qu'une connexion est établie.

| Dossier | Applis |
|---|---|
| Audio > Player | Web Radio, Music Player |
| Audio > Tools | Voice Memo, Sound Meter |
| Audio > Fun | Sound Box, Moo Box |
| Audio > Guitar | Guitar Tuner, Metronome |
| Audio > Relaxation | Relax, Car Travel, Fireworks |
| (menu principal) | Assistant |
| Tools | Torch, Spirit Level, Calculator, Converter, QR Code, TV Remote, Morse |
| Tools > PC | Keyboard, Air Mouse, ShortCut, Vault, Gamepad |
| Organizer | TaskList, Calendar, Days Left, Notepad |
| Clock | Alarm, Countdown, Stopwatch, Pomodoro, World Clock |
| Game > Brain | Mystery Word, Hangman, Numbers & Letters, Minesweeper, Echo |
| Game > Action | Marble Maze, Tightrope, Brick Breaker, Reflex Duel, Word Rain, Vocalize |
| Game > Party | Dice, PassBomb |
| Modules | MeshChat |
| Modules > BLE | BLE Scanner, BLE Radar |
| Modules > Cap LoRa | GPS, Speedometer, GPS Track, Find Back, Geocaching, Zone Alert, Sun Clock, Radio Analyzer |
| Internet | Weather, News |
| System | Language, Wallpaper, Wi-Fi Setup, Wi-Fi Transfer, USB Drive, Charge |

Dans les lecteurs, Esc revient au menu. Pour accéder à la carte SD depuis le PC, utilise le mode USB de M5Launcher,
qui la présente à Windows comme un lecteur.

```powershell
pio run -d firmware
```

Pour ajouter une appli : son fichier `.cpp` dans `firmware/src`, sa déclaration dans `apps.h`
et une ligne dans le tableau de `main.cpp` avec son icône (`icons.cpp`).

### Listes de radios

<p>
  <img src="documentation/screens/web-radio.png" width="240" alt="Web Radio">
</p>

La touche `L` affiche les listes, c'est-à-dire les fichiers `/zab/radio/zab-radio-<liste>.json` de
la carte SD : ajouter un fichier suffit pour avoir une liste de plus (80 stations au plus) :

```json
[
  {"name": "FIP", "url": "http://icecast.radiofrance.fr/fip-lofi.aac", "format": "aac"}
]
```

`url` est un flux en `http://`, 64 kb/s au maximum. `format` vaut `aac` ou `mp3` ; sans lui, le
format est reconnu dans les données reçues. Les stations sont triées par ordre alphabétique et
la dernière liste choisie est retenue. Si un fichier contient une erreur de syntaxe, une liste
intégrée est jouée à sa place (le fichier n'est pas modifié).

Sans aucune liste sur la carte, `zab-radio-france.json` et `zab-radio-nova.json` sont créées.
NRJ, Nostalgie et Chérie FM utilisent le flux de Lyon (le flux national est à 128 kb/s).

Dans `zab-os`, la web radio se pilote avec `;` `.` (volume), `,` `/` (station), `=` `-`
(luminosité), `I` (état), `L` (listes), `P` ou espace (pause, puis retour au direct), `Fn + Aa` (aide), Del (retour au lecteur depuis l'aide ou les listes)
et Esc (menu).

### Lecteur de musique

<p>
  <img src="documentation/screens/mp3-player.png" width="240" alt="Music Player">
</p>

**Music Player** lit les fichiers `.mp3`, `.flac` et `.mid` d'un dossier de la carte SD (sans les sous-dossiers),
dans l'ordre alphabétique (FLAC en 44,1 ou 48 kHz de préférence). `,` `/` morceau précédent / suivant, `;` `.` volume, `P` ou espace pause, `[` `]` recul et avance de
10 s, `R` répétition
(tout le dossier, le morceau seul, ou aucune ; une icône en bas de l'écran l'indique), `L` choix du dossier, `Fn + Aa` aide, Esc menu. Le
dossier et le mode de répétition sont retenus.

Les fichiers MIDI (`.mid`, `.midi`) sont joués avec la soundfont General MIDI choisie avec `S`
(retenue dans les réglages ; à défaut, le premier `.sf2` de `/zab/soundfont/` ; environ 3 Mo conviennent, plus petit sollicite
moins la carte). Le synthétiseur joue 24 notes à la fois au plus, en mono à 22 kHz ; les
réverbérations et chorus ne sont pas rendus. Code : `firmware/src/midi.h`, `synth.*` et `tsf.h`.

### Visualiseur

`C` (dans la radio ou le lecteur) change la couleur des barres et du volume, reprise par
l'accordeur et le métronome (vert, bleu clair, bleu, rouge, rose, violet, orange, jaune, blanc) et `V` le
style : barres, onde, colonnes de couleurs selon la fréquence et la force (`C` n'agit pas sur
ce style), ou spectre (60 bandes fines avec leurs crêtes). Les deux choix sont retenus au démarrage suivant.

### Réglages

`/zab/config/zab-os.json` sur la carte SD retient la couleur, le style du visualiseur, la liste de
radios, le dossier de musique et le mode de répétition. Il reste quand le firmware est réinstallé.

Tout est rangé sous `/zab` : `config/` (réglages et Wi-Fi), `radio/` (listes), `notes/`
(mémos), `soundfont/`. Les anciens emplacements ne sont plus lus.

### Code commun aux applis

`firmware/src/player.*` : sortie audio, visualiseur, volume, luminosité, aide.
`firmware/src/browser.*` : choix d'un dossier de la carte SD (`pickFolder`).
`firmware/src/config.*` : réglages conservés (`Config::getString`, `Config::set`).

### Accordeur

<p>
  <img src="documentation/screens/guitar-tuner.png" width="240" alt="Guitar Tuner">
</p>

**Guitar Tuner** écoute le micro et affiche la note jouée (C à B, avec l'octave), sa fréquence
et un curseur : à gauche la corde est trop basse, à droite trop haute, au centre, avec le cartouche
`IN TUNE`, elle est juste (à 5 centièmes de demi-ton près). Il reconnaît toute note de 55 à 1000 Hz, donc tout
accordage, avec La = 440 Hz. Joue une corde à la fois.

`;` `.` règlent le gain du micro, de 0 à +30 dB par pas de 6 (+18 dB par défaut). Le réglage est
retenu et commun à l'accordeur et aux mémos (mêmes touches sur l'écran d'accueil de Voice Memo, où il
s'affiche en haut à droite). Monte-le si le son est faible, baisse-le s'il sature.

Le dictaphone est une cassette dont les bobines tournent pendant l'enregistrement et la lecture, avec
le temps et le niveau en dessous. `R` enregistre, `L` ouvre la liste, `Fn + Aa` donne toutes les touches.

### Métronome

<p>
  <img src="documentation/screens/metronome.png" width="240" alt="Metronome">
</p>

`,` `/` tempo (30 à 260 BPM, maintenir pour aller vite), `;` `.` volume, `P` ou espace
arrêt / reprise. Le tempo est retenu.

### Mémos vocaux

<p>
  <img src="documentation/screens/voice-memo.png" width="240" alt="Voice Memo">
</p>

**Voice Memo** : `R` enregistre (`R` ou Entrée pour arrêter), puis demande le nom ; Esc abandonne
après confirmation. `L` affiche la liste : `P` écoute, `D` supprime après confirmation. Les
fichiers sont des WAV 16 kHz mono dans `/zab/notes/`, environ 2 Mo par minute.

**Volume :** dans les applications qui jouent du son, `Fn + Haut / Bas` ou `Fn + - / +` règlent le volume, même
quand les flèches seules servent à autre chose (listes des actualités et des mémos, jeux, dés, Car Travel). Une
petite barre le montre un instant. Seule exception : Morse, où `Fn` sert à taper les signes.

## BLE (Modules > BLE)

<p>
  <img src="documentation/screens/ble-radar.png" width="240" alt="BLE Radar">
</p>

Ces applications n'ont besoin d'aucun module : c'est la puce Bluetooth du Cardputer lui-même, en BLE
(Bluetooth Low Energy, pas le Bluetooth "classique" des écouteurs). Elles n'écoutent que ce que les
appareils autour annoncent, sans jamais s'y connecter, sauf « Read it », qui s'y connecte quand
l'appareil l'accepte. Le Bluetooth s'éteint quand on les quitte ; après une application qui n'en a pas
l'usage, le Cardputer demande à redémarrer pour le retrouver. Dans chacune, `Fn` + `Aa` ouvre l'aide, `Del` revient au menu.

| Appli | Rôle | Touches |
|---|---|---|
| BLE Scanner | liste des appareils détectés, triée par force du signal | `Haut / Bas` sélectionne, `Entrée` : Trouver ou Lire |
| BLE Radar | les appareils détectés autour de soi ; seule la distance (estimée) a un sens, pas l'angle | `Haut / Bas` sélectionne, `Entrée` : Trouver ou Lire |
| Find it (`Entrée` sur un appareil) | jauge de proximité et bip qui s'accélère en approchant | `Haut / Bas` change d'appareil |
| Read it (`Entrée` sur un appareil) | se connecte et affiche ce que l'appareil accepte de donner sans appairage (nom, fabricant, modèle, numéro de série, niveau de batterie) | `Haut / Bas` fait défiler |

La distance du radar et de « Find it » est une estimation faite à partir du signal, pas une vraie
mesure : elle varie avec les obstacles et l'orientation. « Read it » ne fonctionne qu'avec les
appareils qui exposent ces informations en clair (trackers génériques, bracelets, capteurs...) ; un
AirTag ou des écouteurs d'une grande marque refusent le plus souvent la connexion.

## MeshChat (Modules > MeshChat)

Un raccourci vers le programme installé avec M5Launcher dans une autre partition, celle de Bruce par exemple.
L'icône n'apparaît que si un tel programme est là. `Entrée` redémarre le Cardputer dessus ; zab-os ne le modifie pas.
Pour revenir : éteindre, rallumer, puis choisir zab-os dans M5Launcher.

## Cap LoRa : GPS et radio (Modules > Cap LoRa)

<p>
  <img src="documentation/screens/gps.png" width="240" alt="GPS">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/speedometer.png" width="240" alt="Speedometer">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/gps-track.png" width="240" alt="GPS Track">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/find-back.png" width="240" alt="Find Back">
</p>

<p>
  <img src="documentation/screens/geocaching.png" width="240" alt="Geocaching">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/zone-alert.png" width="240" alt="Zone Alert">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/sun-clock.png" width="240" alt="Sun Clock">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/radio-analyzer.png" width="240" alt="Radio Analyzer : spectre">
</p>

<p>
  <img src="documentation/screens/radio-analyzer-cascade.png" width="240" alt="Radio Analyzer : cascade">
</p>

Ces applications demandent le module M5Stack **Cap LoRa-1262** sur un Cardputer **ADV**, dehors ou près d'une
fenêtre. **Visse l'antenne LoRa avant d'allumer.** Aucune n'émet : elles reçoivent le GPS ou écoutent la radio.
Dans chacune, `Fn` + `Aa` ouvre l'aide, `C` change la couleur, `Del` revient au menu.

| Appli | Rôle | Touches |
|---|---|---|
| GPS | ciel des satellites, latitude, longitude, altitude, précision | |
| Speedometer | vitesse, distance, durée en mouvement, moyenne, maximum | `R` remet à zéro |
| GPS Track | parcours enregistré en GPX dans `/zab/tracks/` | `Entrée` démarre et arrête |
| Find Back | jusqu'à 10 points gardés, flèche et distance | `Entrée` garde, `, /` change, `D` supprime |
| Geocaching | points en degrés, nommés et gardés dans `/zab/config/zab-geocaches.json` | `N` nouveau, `L` liste, `, /` autre point ; dans la liste : `Entrée` guide, `D` supprime, `R` renomme, `G` coordonnées ; `I` photo aérienne |
| Zone Alert | sonar quand on sort d'un rayon de 50 m à 2 km | `Entrée` active, `, /` rayon |
| Sun Clock | heure des satellites, lever et coucher du soleil | |
| Radio Analyzer | activité de 863 à 870 MHz, spectre ou cascade ; plus le niveau est proche de 0 dBm, plus c'est fort | `Entrée` vue, `, /` curseur, `P` suit le plus fort |

**Photo aérienne (`I`) :** l'image [IGN](https://geoservices.ign.fr) du point, à 100 m, 500 m ou 2 km de large (`;` et `.`),
avec la cible et ta position. La première ouverture demande le Wi-Fi ; les images sont ensuite gardées dans
`/zab/geocaches/`. Les coordonnées du point sont envoyées à l'IGN pour obtenir l'image. Couverture surtout française.

Le Cardputer n'a pas de boussole : la flèche n'est juste qu'en marchant. À l'arrêt, elle est orientée par
rapport au nord. GPS Track et Zone Alert s'arrêtent quand on quitte l'application.

## Écran de lancement

Au démarrage, un coucher de soleil rétro s'affiche trois secondes avec, en bas à droite, « Aide : Fn+Aa » dans la
langue choisie. N'importe quelle touche le passe.

## Écran éteint

La touche `Opt` éteint l'écran pour économiser la batterie, sur tous les écrans, sans arrêter la
lecture, le décompte, l'enregistrement ou le serveur. N'importe quelle touche le rallume, sans autre
effet. L'alarme d'un décompte le rallume aussi.

## Stopwatch, Countdown et Pomodoro

<p>
  <img src="documentation/screens/stopwatch.png" width="240" alt="Stopwatch">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/countdown.png" width="240" alt="Countdown">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/pomodoro.png" width="240" alt="Pomodoro">
</p>

Affichage en pixels (`MM:SS.CC` pour le chrono, `HH:MM:SS` après une heure et pour le compte à rebours, `MM:SS` pour le Pomodoro) dans la couleur de `zab-os`. `Fn + Aa` affiche l'aide, Esc revient au menu
sans arrêter le chronomètre ni le décompte.

| Appli | Touches |
|---|---|
| Stopwatch | Entrée : démarrer / arrêter. Espace : enregistrer le temps et repartir de zéro (le dernier s'affiche en bas). `L` : tous les temps sur deux colonnes, flèches haut / bas pour défiler, Del pour revenir. Del sur le chrono : remettre à zéro le temps et la liste |
| Countdown | Flèches gauche / droite : choisir un chiffre ; haut / bas : le changer. Entrée : démarrer / pause. Del : revenir à la durée réglée, une seconde fois pour la mettre à zéro |
| Pomodoro | `1` `2` `3` `4` : 50, 25, 10 ou 5 minutes. Entrée : démarrer / pause. Del : recommencer |

À la fin d'un décompte, l'alarme sonne trois fois et les zéros clignotent ; n'importe quelle touche
l'arrête. La durée du compte à rebours et le choix du Pomodoro sont retenus.

## World Clock, Weather, Spirit Level et Sound Meter

<p>
  <img src="documentation/screens/worldclock.png" width="240" alt="World Clock">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/spirit-level.png" width="240" alt="Spirit Level">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/sound-meter.png" width="240" alt="Sound Meter">
</p>

<p align="center">
  <img src="documentation/screens/weather.png" width="240" alt="Weather : aujourd'hui">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/weather-2.png" width="240" alt="Weather : les jours suivants">
</p>

| Appli | Touches |
|---|---|
| World Clock | Flèches gauche / droite : pays ; haut / bas : continent. `W` : choisir le Wi-Fi. La dernière ville vue sur chaque continent est retenue |
| Weather | `S` : chercher une ville, ajoutée à `/zab/config/zab-weather.json`. Flèches haut / bas : passer d'une ville enregistrée à l'autre. Flèches gauche / droite : maintenant / 3 jours suivants. `R` : actualiser (automatique toutes les 15 min). `W` : Wi-Fi |
| Spirit Level | La bulle monte du côté le plus haut. Entrée : prendre la position actuelle comme niveau. `R` : effacer ce calage |
| Sound Meter | Flèches haut / bas : gain du micro ; gauche / droite : étalonnage. `R` : remettre min et max à zéro. `V` / `C` : style et couleur |

L'heure vient d'un serveur NTP et la météo d'[open-meteo.com](https://open-meteo.com), qui reçoit le
nom cherché et les coordonnées de la ville. Le sonomètre n'est pas étalonné : ses décibels sont
indicatifs.

## News (Internet > Actualités)

Des flux RSS ou Atom. La première page liste les flux enregistrés : `N` en ajoute un (son adresse, vérifiée en
le lisant, puis son nom, proposé d'après le flux), `D` le supprime avec son cache, `Entrée` l'ouvre. Les articles
vont du plus récent au plus ancien ; `Entrée` affiche le texte, `R` recharge le flux, `Fn + Aa` donne l'aide.

Le Cardputer télécharge les flux lui-même et les garde dans `/zab/news/` : sans réseau, on relit la dernière
version. Il en lit au plus 700 Ko et 50 articles, dans un flux en UTF-8, ISO-8859-1 ou Windows-1252.

`L` fait lire l'article par Pixel (`Del` arrête, `,` et `/`, ou `Fn +` flèches, règlent le volume). Il faut pour cela le **serveur de
l'assistant sur le PC** : il va chercher la page de l'article pour le lire en entier, et s'en tient au résumé du
flux quand la page est illisible. À la voix : « Pixel, ouvre les actualités » ou « lis mes actualités » (les
titres récents des quatre premiers flux).

## TaskList

`Organizer > TaskList` : des listes d'éléments à cocher, gardées dans `/zab/tasks/lists.txt`. Écran des listes : `;` `.` choisir,
`Entrée` ouvrir, `N` nouvelle liste, `D` supprimer (avec confirmation). Dans une liste : `Espace` cocher ou décocher, `N` ajouter,
`D` supprimer (avec confirmation), `Del` revenir. Les éléments cochés descendent en bas. `Fn + Aa` affiche l'aide.

Pixel y tient la liste de courses (`ajoute du lait à la liste de courses`) : la liste « Courses » est créée au besoin. L'ancienne liste
du Notepad (`/zab/notepad/courses.txt`) est reprise une fois puis renommée `courses.bak`.

## Coffre de mots de passe (Tools > PC > Vault)

Les identifiants de Bitwarden, chiffrés sur la carte et tapés sur le PC par le Cardputer vu comme un clavier (USB ou Bluetooth).

**Gérer le coffre sur le PC** : **Zab-OS Coffre**. Le construire une fois avec `coffre\build.cmd` (compilateur livré avec
Windows), lancer `coffre\ZabOSCoffre.exe`, puis « Raccourci sur le bureau ». Il faut Python avec le paquet `cryptography`.

- **Ouvrir un export Bitwarden** (JSON « protégé par mot de passe ») et cocher les éléments à emporter.
- **Lire le coffre du Cardputer** (phrase secrète) : ce qui y est déjà est coché, les saisies à la main sont gardées et un mot
  de passe changé dans Bitwarden est marqué « modifié ».
- **Ajouter, Modifier, Supprimer** : des entrées à la main, avec ou sans Bitwarden.
- **Envoyer au Cardputer** : par le câble, zab-os sur son menu principal. Seul le coffre chiffré (AES-256-GCM, clé tirée d'une
  phrase d'au moins 14 caractères sans accents) est écrit dans `/zab/vault/`. Pense ensuite à supprimer l'export.

Le transfert par le câble demande PlatformIO ; sans lui, le fichier chiffré peut être enregistré et copié à la main.

**Sur le Cardputer** : taper la phrase secrète, puis quelques lettres pour filtrer la liste (`;` `.` choisir, `Entrée` ouvrir).
Cliquer dans le champ du PC, puis `Entrée` tape identifiant, `Tab`, mot de passe, `Entrée` ; `L` l'identifiant seul, `P` le mot de
passe seul, `T` le code 2FA, `Tab` envoie la touche Tab pour changer de champ. `Fn + Opt` règle la disposition du PC (FR ou US), `Fn + Aa` affiche l'aide. Sur l'écran de la phrase, `Fn + V` l'affiche ou la cache. Le coffre se referme
après une minute sans touche. Un caractère absent du clavier du PC est envoyé par code Alt (Windows seulement). Le Cardputer ne
voit pas l'écran du PC : il ne détecte pas un faux site, et garde Bitwarden comme référence.

## Journal des plantages

Si le Cardputer redémarre tout seul après un plantage, la raison, l'appli ouverte et la pile d'appels sont ajoutées à
`/zab/log/crash.txt` au démarrage suivant. Les adresses se traduisent avec `xtensa-esp32s3-elf-addr2line` et le `firmware.elf`
de la même version.

## Le port USB

Les applis USB partagent un seul périphérique (clavier, souris, manette, multimédia et un lecteur de carte vide en dehors de
`USB Drive`) : les quitter débranche ce périphérique et rend le port série, sans redémarrer. En Bluetooth, elles redémarrent.

## Torch

`Tools > Torch` : l'écran devient blanc à la luminosité maximale. `Del` ou `Esc` sort et rend la luminosité d'avant.

## TV Remote

<p>
  <img src="documentation/screens/tv-remote.png" width="240" alt="TV Remote">
</p>

Télécommande infrarouge. Vise la TV avec la tranche supérieure du Cardputer.

| Touche | Action |
|---|---|
| Flèches haut / bas | Volume (maintenir pour répéter) |
| Flèches droite / gauche | Chaîne suivante / précédente |
| `0`-`9` puis Entrée | Aller à une chaîne (Del efface un chiffre) |
| Entrée seule | OK |
| `M` / `O` | Muet / marche-arrêt |
| `P` ou Espace | Lecture / pause |
| `L` | Choisir la TV |

Chaque TV est un fichier de `/zab/remote/`. `TCL.json` (protocole RCA) et `TCL-Roku.json` (NEC) sont
créés si le dossier n'en contient aucun. Pour ajouter une TV, copie un fichier et change ses codes :

```json
{"name": "TCL", "protocol": "rca", "address": "0F", "keys": {"power": "54", "vol_up": "F4"}}
```

`protocol` vaut `rca` (adresse et codes sur un octet, en hexadécimal) ou `nec` (deux octets, dans
l'ordre d'envoi). Les noms des touches sont ceux de `TCL.json`. Codes tirés de
[Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB/tree/main/TVs/TCL).

## Days Left (Clock)

<p align="center">
  <img src="documentation/screens/days-left.png" width="240" alt="Days Left">
</p>

Le nombre de jours avant chaque événement (gauche / droite pour changer). `L` ouvre la liste : `N` ajoute
(nom, puis date JJ/MM/AAAA aux flèches ou aux chiffres), `D` supprime. `Fn + Aa` l'aide, `C` la couleur. Les
événements sont dans `/zab/config/zab-days.json` ; la date est prise sur Internet si l'horloge n'est pas
à l'heure.

## Relax (Audio)

<p>
  <img src="documentation/screens/relax.png" width="240" alt="Relax">
</p>

Des sons calmes calculés en direct : bruits blanc, rose et brun, pluie, orage, vagues, vent, feu de camp,
chauffage de voiture (Fan). Gauche / droite pour changer, `P` ou Espace pour la pause, haut / bas pour le
volume, `T` pour l'arrêt automatique (15, 30, 60 ou 90 min), `C` / `V` pour le visualiseur, `Fn + Aa` l'aide.

## Fireworks (Audio > Relaxation)

<p>
  <img src="documentation/screens/fireworks.png" width="240" alt="Fireworks">
</p>

Un feu d’artifice au-dessus de la ville, avec son reflet dans l’eau : sifflement, détonation et crépitement
calculés par le Cardputer. De temps en temps, trois jets d’étincelles jaillissent du sol, et éclats comme
étincelles sont entourés d’un halo. Les fusées partent seules ; `Espace` en lance une, `J` les jets, `A` coupe l’automatique, les
flèches règlent le volume et la luminosité, `B` mesure les performances (résultat dans
`/zab/fireworks-bench.txt`), `Fn + Aa` affiche l’aide.

## Car Travel (Audio > Relaxation)

<p>
  <img src="documentation/screens/car-travel.png" width="240" alt="Car Travel : la route">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/car-travel-2.png" width="240" alt="Car Travel : la liste du trajet">
</p>

Un trajet en voiture à écouter, tiré au hasard : ville, campagne, route, autoroute (tunnels, péage) puis
retour en ville, environ trois quarts d'heure, et un nouveau départ à l'arrivée. Boîte 6 rapports,
clignotant, voitures croisées, pluie, orage, vent, essuie-glaces. L'écran, façon GPS, montre la route et son décor
(maisons en ville, arbres et carrefours à la campagne, panneaux sur l'autoroute, tunnels, rond-point vu
de dessus), la prochaine manœuvre, la limite, la vitesse, le rapport et la distance restante. `Fn + Opt` les options (véhicule : berline, break, moto ou camion ; trafic de 0 à 15 voitures par km,
météo, autoroute, route, campagne, ville), `L` le trajet prévu en frise, `S` les sons d'ambiance à cocher, `V` les volumes
(0 à 20 par groupe de sons, chauffage compris ; `D` y remet les valeurs par défaut, ainsi que dans les options), `N` nouveau trajet, droite pour
sauter au prochain événement, `P` pause, `M` arrêt automatique, `W` vent, `R` pluie, `T` orage
et `X` ciel clair sur la prochaine étape, `fn` allume ou coupe le chauffage, `Fn + Aa` l'aide.

De temps en temps un son d'ambiance passe, choisi selon le lieu (pompiers, travaux, passants, tramway,
cloches, oiseaux, tracteur…) : jamais en tunnel, ni d'oiseaux sous la pluie. Ces sons sont lus dans
`/zab/car/` sur la carte SD ; sans eux, le trajet reste silencieux de ce côté. Pour les régénérer
(`python tools/car_sounds.py`, fichiers dans `sdcard/zab/car`) puis les copier avec
`zab.py sd put <fichier> /zab/car/<fichier>`.

La pluie, l’orage et le vent sont les mêmes que ceux de `Relax`.

Dans la liste du trajet (`L`), haut / bas choisissent une ligne ; on peut alors la retoucher en roulant :

| Touche | Effet |
|---|---|
| `D` | supprime la ligne (changement de temps ou étape) |
| `R` / `T` / `W` | pluie, orage ou vent après la ligne, jusqu’au changement suivant |
| Gauche / Droite | raccourcit ou allonge l’étape de 1 km (100 m au moins) |
| `C` | ciel clair après la ligne |
| `I` | insère après la ligne une étape tirée au hasard |
| `[` / `]` | change la manœuvre de fin d’étape (virage, stop, feu, rond-point…, tunnel sur autoroute) |
| `S` | enregistre le trajet sous un nom (`/zab/car/trips`) |
| `O` | ouvre un trajet enregistré et repart du début |

Les étapes déjà passées ne se modifient plus, et un trajet compte 40 étapes au plus.

Le ciel suit l’heure réelle (fuseau réglé, France par défaut) et la saison : course du soleil le jour,
lune et étoiles la nuit, aube et couchant aux tons pastel. Il est bleu par temps clair, gris clair sous la
pluie, gris foncé sous l’orage, et tout le décor s’éclaircit le jour. L’heure est prise sur Internet ;
sans elle, on roule en début d’après-midi. Le réglage `Weather : Sunny` veut dire temps clair.

## Assistant

<p>
  <img src="documentation/screens/pixel-aiassistant.png" width="240" alt="Le visage de Pixel">
</p>

Un assistant vocal à visage expressif. Tout ce qui est écoute, réflexion et voix tourne sur le PC
(`assistant-server/`) : le lancer avec `assistant-server/start.bat` (raccourci « Serveur Assistant Cardputer » sur le
bureau), PC et Cardputer sur le même réseau.

**La première fois**, lancer `assistant-server/install.bat`, carte SD du Cardputer branchée : il installe tout ce qu'il
faut sur le PC, dont Ollama et le modèle `gemma4:e4b` (plusieurs Go). Détails et options dans le
[mode d'emploi du serveur](assistant-server/README.md).

| Touche | Action |
|---|---|
| `R` (maintenue) | parler |
| `R` | interrompre la réponse |
| `P` | activer ou couper l'écoute de « Pixel » (choix enregistré) |
| `,` `/` | sensibilité de l'écoute, de 1 à 5 (enregistrée) |
| `C` | couleur du visage |

Écoute activée, dire d'une traite « Pixel, on est quel jour ? ». « Pixel » seul fait répondre
« Oui ? », puis la question suit. Tout ce qui se dit près du Cardputer part alors vers le PC, qui
oublie ce qui ne commence pas par « Pixel ». Après trois minutes sans échange, l'écran s'éteint.

« Minuteur 25 minutes », « combien reste-t-il ? », « annule le minuteur » : le Cardputer décompte
lui-même et annonce quand il reste 10, 5 et 1 minutes, puis dit que la minuterie est terminée, sans
sonnerie (un seul bip si le PC n'avait pas pu envoyer la voix). Il n'annonce que dans l'application
Assistant (le décompte continue si on la quitte, et elle annonce la fin au retour).

Le visage joue aussi des animations à la demande (« fais un clin d'œil », « danse », « sois triste »,
« montre-moi tes animations ») : une touche les arrête.

Il explique aussi chaque application (« comment fonctionne la Sound Box ? », « comment ajouter des histoires ? ») : ce qu'elle fait, les fichiers qu'elle lit sur la carte SD et comment les personnaliser.

`S` affiche la liste de ce qu'on peut lui demander. Il sait même roter et péter quand on le lui demande.

Il joue aussi : pierre feuille ciseaux, devine le nombre, boule magique (« est-ce que je devrais… »),
dé, pile ou face, blague du jour et horoscope. Quand il pose une question en mode écoute, on répond
sans redire « Pixel ».

Il gère aussi des rappels à heure fixe, un pomodoro, une liste de courses (liste « Courses » de TaskList),
des traductions, des compliments ou des clashs, et change de voix (robot, géant, souris, fantôme) jusqu'à
« voix normale ». Rappels et pomodoro ne parlent que dans l'application Assistant, PC allumé. Posé à plat
sur le dos, il s'endort ; reprends-le ou appuie sur une touche pour le réveiller.

« Dors » (ou « va te coucher », « fais dodo ») : il ferme les yeux et ne se réveille que si on l'appelle
(« Pixel », écoute activée avec P) ou qu'on appuie sur R. Ses annonces passent quand même, puis il se
rendort.

Il prend aussi des notes (« note que… », dans la note `notes` du Notepad), retient où sont les choses
(« retiens que la voiture est au niveau 2 », puis « où est la voiture ? »), fait un briefing (météo de la
ville choisie dans l'application Weather, sinon il la demande à la fin, rappels du jour, actualités, puis le planning des sept prochains jours), calcule et convertit, donne le programme télé
(« il y a quoi à la télé ce soir sur TF1 ? »), raconte des histoires
(celle du soir l'endort), mène une aventure dont tu es le héros (« raconte-moi une aventure de pirates » :
sept tours, tu choisis à la voix, `stop` pour quitter) et règle son volume ou sa luminosité (« parle moins fort »).

« Ouvre le métronome », « mets la radio » : il ouvre l'application, n'importe laquelle du menu ([mots exacts](documentation/mots-cles.md)). `Esc` en sortant ramène à l'assistant,
puis `Esc` au menu. Une application ouverte depuis le menu revient au menu. Les minuteries de l'assistant
sont annoncées au retour.

Une longue réponse est dite dès les premières phrases : la suite arrive pendant qu'il parle. `R` l'arrête.

`Fn + Opt` ouvre les options : la voix (Pixel, robot, géant, ogre, souris, lutin, hélium, fantôme), la vitesse de parole et le
caractère (normal, grognon, coach, pirate, majordome, dragueur, grossier, technique). « Pixel, sois grognon » ou
« redeviens normal » font de même. Le caractère règle le ton des réponses rédigées par le modèle, et la voix si aucune
n'est choisie ; les réponses toutes faites (minuteur, jeux, blagues) ne changent pas.

Il sait aussi :

- **réveil** : « réveille-moi à 7 h » ouvre l'application Alarm déjà armée. Tant qu'il est dans cette application,
  il n'entend plus ; `Esc` laisse le réveil armé et ramène à l'assistant ;
- **ambiances** : « mets la pluie pendant 20 minutes » ouvre Relax sur ce son, qui s'arrête seul et éteint
  l'écran (« que peux-tu mettre pour dormir ? » donne la liste) ;
- **respiration** : « exercice de respiration », une minute, le visage suit le rythme ;
- **Google Agenda** : « synchronise le calendrier Google » copie dans Calendar les rendez-vous des 12 prochains
  mois (250 évènements au plus venant de Google, 300 au total). Ceux saisis sur le Cardputer restent ; ceux venus de Google sont remplacés
  à chaque synchronisation, donc se modifient et se suppriment dans Google Agenda
  ([mise en place](assistant-server/README.md#google-agenda)) ;
- **calendrier** : « retiens que l'anniversaire de Marie est le 3 mars », « qu'est-ce que j'ai demain ? », « mon planning » (de la semaine, de la semaine prochaine, de janvier) ;
- **notes** : « lis-moi mes notes » ;
- **interprète** : « fais l'interprète en anglais », puis chacun parle à son tour, jusqu'à « stop ». Il faut
  la voix de la langue : `assistant-server/install.bat` la propose (o/n).

L'application **Calendar** (menu Clock) montre un mois, les évènements d'un jour et ceux à venir ; elle les
garde dans `/zab/config/zab-calendar.json` sur la carte.

`N` ouvre le formulaire d'un nouvel évènement : titre, date et heure de début et de fin (on ne tape que les
chiffres), toute la journée, chaque année et alarme. `Haut / Bas` change de champ, `Espace` bascule un
interrupteur, `Entrée` enregistre, `Del` efface (sur un titre vide : abandon), `Fn` + `.` met un point dans le titre.

Dans la liste d'un jour ou des évènements à venir, `Entrée` ouvre le même formulaire pour modifier l'évènement, et
`D` le supprime après confirmation (`,` / `/` pour choisir, « Non » d'office). Un rendez-vous Google modifié devient
local et n'est plus remplacé à la synchronisation ; supprimé, ou renommé ou déplacé, son original revient alors.

L'alarme sonne 1 heure, 30, 15 ou 5 minutes avant le début, au choix (aucun délai coché : à l'heure de début) ;
pour une journée entière, à 9 h. Elle s'affiche par-dessus l'application en cours. Elle ne sonne que si le
Cardputer est allumé sur zab-os et connaît l'heure ; une alarme passée pendant qu'il était éteint n'est pas rejouée.

<p>
  <img src="documentation/screens/calendar.png" width="240" alt="Calendar">
</p>

Au repos il vit sa vie : petites surprises, ennui si on l'oublie, joie au retour, un mot sur l'heure
après 23 h, et le tournis si on le secoue.

L'assistant écoute et répond en français, anglais, espagnol, allemand ou japonais selon la langue de zab-os ([détails](assistant-server/README.md#langues)).

L'assistant connaît la date et peut consulter la météo, Wikipédia et le web (DuckDuckGo) : ces
questions-là sortent du réseau local.

## Alarm

<p>
  <img src="documentation/screens/alarm.png" width="240" alt="Alarm">
</p>

Règle l'heure avec les chiffres ou les flèches, puis Entrée arme le réveil. Après quelques secondes le
Cardputer passe en veille légère (écran, son et Wi-Fi coupés) et repart à l'heure dite. Une touche
montre l'alarme réglée, Del la désarme, Esc quitte en la laissant armée. Quand il sonne, Espace reporte de 9 minutes, toute
autre touche arrête.

Le Cardputer doit rester allumé (il ne passe en veille que si l'application Alarm est ouverte). L'heure vient d'Internet (`W` pour la
reprendre) ; le fuseau est celui de la France, ou la règle POSIX de la clé `timezone` de
`zab-os.json`. L'horloge de veille n'est pas un quartz précis : vérifie l'écart sur une nuit avant de
t'y fier.

## Calculator et Converter

<p>
  <img src="documentation/screens/calculator.png" width="240" alt="Calculator">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/converter.png" width="240" alt="Converter">
</p>

**Calculator** : tape le calcul, Entrée le résout, avec priorités et parenthèses. `=` ou `+`
additionne, `x` ou `*` multiplie, `[ ]` ou `( )` parenthèses, `^` puissance, `r` racine, `%` divise
par 100 (`200*10%` = 20), `a` dernier résultat, `c` efface. `Fn + Aa` ouvre
l'historique (haut / bas, Entrée reprend le calcul), `Fn + Aa` l'aide.

**Converter** : longueurs, masses, températures, volumes, vitesses, surfaces, données, durées et monnaies. La
valeur tapée est montrée dans toutes les unités ; haut / bas choisit son unité, Entrée l'y fixe pour parcourir les résultats, gauche / droite change
de famille, Espace (ou `Fn + ,`) est la virgule, `-` change le signe.

Pour les monnaies (`Currency`), les taux sont téléchargés par le Wi-Fi au premier passage, puis `R`
les rafraîchit ; ils sont gardés dans
`/zab/config/zab-rates.json` et leur date s'affiche en bas. Taux indicatifs, fournis par
[ExchangeRate-API](https://www.exchangerate-api.com).

## Morse

<p>
  <img src="documentation/screens/morse.png" width="240" alt="Morse">
</p>

Tape un message (lettres, chiffres, ponctuation) : il s'écrit sur la dernière ligne et ses points et
traits se posent sur le ruban au centre. Entrée le joue : le ruban défile de droite à gauche, chaque
symbole sonne en passant au repère et
la LED RGB s'allume. Del arrête. Flèches haut / bas : volume ; gauche / droite : vitesse (8 mots par minute au
départ). `Fn` + ces touches tape `;` `.` `,` `/`.
`Fn + S` son, `Fn + L` répétition, `Fn + G` LED, `Fn + C` efface, `Fn + Aa` aide. Son, répétition et
LED sont actifs à chaque lancement. La LED partageant l'alimentation du rétroéclairage, l'écran passe
à pleine luminosité pendant la lecture, et elle ne s'allume pas écran éteint.

`Fn + M` change de mode : au lieu du ruban, tout l'écran passe du noir au blanc, à la luminosité maximale, au rythme du code. Le dernier mode choisi est gardé.

## Batterie

<p>
  <img src="documentation/screens/charge.png" width="240" alt="Charge">
</p>

Le niveau est en haut à droite, près du Wi-Fi (rouge sous 15 %), avec le pourcentage dans le menu. Il
est estimé d'après la tension : il reste approximatif, surtout câble branché.

`System > Charge` sert à recharger : Wi-Fi coupé, processeur ralenti, grande pile à cinq crans, écran
éteint après 30 secondes (une touche le rallume). Le câble USB doit être branché et l'interrupteur sur ON.

## Notepad

<p>
  <img src="documentation/screens/notepad.png" width="240" alt="Notepad">
</p>

Des notes en texte UTF-8 dans `/zab/notepad/`, à lire aussi sur le PC. Dans la liste : `N` nouvelle,
Entrée ouvrir, `R` renommer, `D` supprimer, `Fn + Aa` aide. Dans une note, on tape directement ;
`Fn` + `;` `.` `,` `/` déplace le curseur, `Fn` + `e r a c u` donne é è à ç ù, Esc revient à la
liste (puis au menu), `Fn + Aa` affiche l'aide. La note s'enregistre en quittant et après quelques secondes sans
frappe (`*` : pas encore enregistrée). Au-delà de 6000 caractères environ, édite-la sur le PC.

## QR Code

<p>
  <img src="documentation/screens/qrcode.png" width="240" alt="QR Code">
</p>

Affiche un code à scanner avec un téléphone : un texte ou un lien tapé au clavier (150 caractères,
les 20 derniers sont gardés dans `/zab/config/zab-qr.json`), ou l'accès à un Wi-Fi enregistré. Pour un
Wi-Fi le code PIN est redemandé, car qui scanne obtient le mot de passe. `D` supprime un texte
enregistré, `Fn + Aa` l'aide (`Fn + Aa` pendant la saisie).

## Dice (Game)

<p>
  <img src="documentation/screens/dice.png" width="240" alt="Dice">
</p>

De 1 à 8 dés (haut / bas), Entrée ou Espace pour lancer. Chaque dé tourne en 3D, ralentit, affiche sa
valeur puis rejoint le bandeau du bas ; le total s'affiche à droite. `C` change la couleur, partagée
avec le reste de `zab-os`.

## Autres jeux (Game)

<table>
<tr>
  <td align="center"><img src="documentation/screens/pass-bomb.png" width="240" alt="PassBomb"><br>PassBomb</td>
  <td align="center"><img src="documentation/screens/maze.png" width="240" alt="Marble Maze"><br>Marble Maze</td>
  <td align="center"><img src="documentation/screens/tightline.png" width="240" alt="Tightrope"><br>Tightrope</td>
  <td align="center"><img src="documentation/screens/breakout.png" width="240" alt="Brick Breaker"><br>Brick Breaker</td>
</tr>
<tr>
  <td align="center"><img src="documentation/screens/memory.png" width="240" alt="Echo"><br>Echo</td>
  <td align="center"><img src="documentation/screens/vocalize.png" width="240" alt="Vocalize"><br>Vocalize</td>
  <td align="center"><img src="documentation/screens/reflex.png" width="240" alt="Reflex Duel"><br>Reflex Duel</td>
  <td align="center"><img src="documentation/screens/word-falling.png" width="240" alt="Word Rain"><br>Word Rain</td>
</tr>
</table>

Chaque jeu affiche ses règles puis démarre avec Entrée ; `Del` ou `Esc` revient au menu.

| Jeu | Principe |
|---|---|
| PassBomb | Une mèche de durée secrète brûle, on se passe le Cardputer. `Fn + Opt` règle la durée minimale et maximale (20 s à 2 min 30). Pendant la partie : haut / bas le volume, gauche / droite la luminosité, `Opt` l'écran, `Fn + Aa` l'aide. |
| Marble Maze | On incline pour mener la bille à la case en damier, sans tomber dans les trous. Labyrinthe en briques plus grand que l'écran, qui défile avec la bille ; une flèche au bord indique la direction de la sortie. Tiré au hasard, toujours faisable, avec des culs-de-sac. |
| Tightrope | On incline à gauche ou à droite pour garder le funambule debout malgré le vent. Meilleur temps gardé. |
| Brick Breaker | Casse-briques en 10 niveaux : `Ctrl` ou flèche gauche, `Espace` ou flèche droite, ou en inclinant. 3 balles. Des bonus tombent : **G** glue (la balle colle à la raquette, seule `Entrée` la relance), **M** mitraillette (10 tirs avec `Entrée`), **I** gauche et droite inversées, **B** trois balles. |
| Echo | Une suite à répéter qui s'allonge : 4 couleurs (touches `D` `F` `G` `H`) ou des lettres au clavier. |
| Vocalize | Des notes à écouter puis à chanter à la suite, en une seule prise (octave libre, 1,5 s par note) : un repère en escalier par note, le tracé de la voix, puis la note sur 20, seule au milieu de l'écran et ondulante ; `Entrée` montre ensuite l'écart de chaque note. Facile (1 note) et moyen (3) sans dièse ni bémol, difficile (5) avec toutes ; `←→` le niveau, `↑↓` le nombre de notes. |
| Reflex Duel | Deux joueurs, `Ctrl` et `Espace` : le premier au signal marque, un départ trop tôt donne le point à l'autre. Cinq scènes en plein écran, au choix avec `←→` ou au hasard à chaque manche : western, la claque en gros plan, samouraï, tarte à la crème, le dernier gâteau. `Fn` + `Aa` affiche les touches et la règle, y compris pendant la partie (la manche est alors rejouée). |
| Word Rain | Des mots tombent, dans la langue choisie : les taper avant qu'ils touchent le sol. Trois vitesses. |
| Minesweeper | Démineur en pixel art, grille de 16 × 9 et 25 mines : `;` `,` `.` `/` pour se déplacer, `Entrée` dévoile, `F` pose un drapeau. Le premier coup est sûr ; une mine fait exploser comme dans PassBomb. |
| Hangman | Pendu : le mot est tiré de `/zab/words/hangman-<langue>.txt` (100 mots par langue), 7 erreurs au maximum. |
| Mystery Word | Trouver un mot de 5 lettres en 6 essais (`/zab/words/mystery-<langue>.txt`) : vert, bien placée ; jaune, présente ailleurs. À la validation, chaque lettre est encadrée et prend sa couleur au moment de son bip. Une petite musique salue le mot trouvé. |
| Numbers & Letters | Au choix : « Le compte est bon » (6 jetons, un nombre à atteindre, la solution à la fin, 2 minutes) ou « Des lettres » (le plus long mot avec 9 lettres en 45 secondes, sans vérification par dictionnaire). |

Les listes de mots sont dans [`sdcard/zab/words`](sdcard/zab/words), à copier dans `/zab/words/` sur la carte (en japonais, les mots sont en romaji).
Ces quatre jeux s'ouvrent directement, sans écran de règles : `Fn + Aa` affiche l'aide.

<p>
  <img src="documentation/screens/moo-box.png" width="240" alt="Moo Box">
</p>

Au menu **Audio > Fun** : `Moo Box` (écran face à soi, on le pivote d'un quart de tour à gauche ou à droite : vache,
canard ou cochon, au choix avec les flèches). La boîte à meuh lit `/zab/moobox/cow.wav`, `duck.wav` et
`pig.wav` sur la carte (WAV 16 bits, mono de préférence) : on peut y mettre ses propres sons.

## Gamepad (Tools > PC)

<p>
  <img src="documentation/screens/pc-gamepad.png" width="240" alt="Gamepad">
</p>

Le Cardputer comme manette de jeu, en USB ou en Bluetooth (`ZAB Input`) : 52 touches font 52 boutons,
`;` `.` `,` `/` font la croix, et pencher l'appareil bouge le stick (`Fn + T` pour l'arrêter, `Fn + C`
pour recentrer). L'écran montre le numéro des boutons enfoncés, à reporter dans le jeu. `Fn + Opt`
éteint ou rallume l'écran (on peut jouer écran éteint), `Fn + Aa` l'aide, `Fn + Esc` quitte. Les jeux qui n'acceptent qu'une manette Xbox
demandent une correspondance (Steam par exemple).

## ShortCut (Tools > PC)

<p>
  <img src="documentation/screens/pc-shortcut.png" width="240" alt="ShortCut">
</p>

Des raccourcis pour le PC, en USB ou en Bluetooth (`ZAB Input`) : lecture / pause (`Espace`), piste
précédente et suivante (`,` `/`), volume (`;` `.`), son coupé (`M`), micro (`K`, Win+Alt+K, selon les
applications), micro Teams (`T`), verrouillage (`L`), bureau (`D`), capture (`S`), diapos (`[` `]` ou
Entrée). `Fn + Aa` l'aide, `C` la couleur, `P` oublie les appairages, `Opt` éteint l'écran, `Esc` quitte.

## Air Mouse

<p>
  <img src="documentation/screens/pc-airmouse.png" width="240" alt="Air Mouse">
</p>

Le Cardputer comme souris, en USB ou en Bluetooth (`ZAB Input`). `M` change de mode :

- **Jiggler** : petits mouvements au hasard pour garder l'ordinateur actif. Entrée ou Espace met en
  pause, haut / bas règle le délai (2 à 60 s).
- **6 Axis** : pencher le Cardputer fait avancer le pointeur du côté qui descend, plus vite si on penche
  plus, jusqu'à ce qu'on le redresse. La position à l'entrée du mode est la position « droite », `C` la
  redéfinit. Entrée ou Espace = clic gauche, `Ctrl` = clic droit, touche tenue pour glisser. Les flèches
  font défiler (haut / bas et gauche / droite), `-` / `=` règle la vitesse.

`Opt` éteint l'écran sans arrêter la souris, Esc quitte (en USB sans redémarrer).

## Keyboard

<p>
  <img src="documentation/screens/pc-keyboard.png" width="240" alt="Keyboard">
</p>

En Bluetooth, Keyboard et Air Mouse sont le même appareil (`ZAB Input`) : un seul appairage.

Le Cardputer devient le clavier d'un PC ou d'un téléphone, en USB ou en Bluetooth (nom à appairer :
`ZAB Input`). Si une autre application a servi depuis
le démarrage, le Bluetooth demande d'abord un redémarrage. `Fn + L` bascule la disposition **du PC** (FR ou US) pour que le caractère imprimé
sur la touche soit celui qui sort ; le choix est retenu.

| Touche | Envoie |
|---|---|
| Opt | touche Windows |
| Fn + `;` `.` `,` `/` | flèches |
| Fn + `1` ... `=` | F1 à F12 |
| Esc | Échap sur le PC (avec Shift : `~`) |
| Fn + Del | Suppr |
| Fn + e r a c u | é è à ç ù (disposition FR) |
| Fn + Opt | éteint l'écran |
| Fn + Aa | aide |

`Fn + Esc` quitte (en Bluetooth, le Cardputer redémarre). L'écran n'affiche pas ce qui est tapé. Tant que
l'application attend en Bluetooth, n'importe quel appareil proche peut s'appairer et recevoir ce que
tu tapes : vérifie que c'est bien le tien qui affiche la connexion.

## Sound Box

<p>
  <img src="documentation/screens/sound-box.png" width="240" alt="Sound Box">
</p>

Une touche, un son : lettres, chiffres, flèches gauche et droite, Espace, Del, Tab, ponctuation, Ctrl, Alt, Opt, Fn et
Aa. Une touche coupe le son en cours et lance le sien (la même le reprend au début). `Entrée` arrête le son, ou en joue un au hasard s'il n'y en a pas, les flèches haut et
bas règlent le volume, `Fn + Aa` liste les sons et Esc revient au menu. Ici, Opt joue un son au lieu d'éteindre l'écran.

Les sons sont les WAV (PCM 16 bits) de `/zab/soundbox/`. Le début du nom donne la touche : le
caractère (`a - Police siren.wav`) ou un nom suivi de ` - ` : `space`, `left`, `right`,
`del`, `tab`, `minus`, `plus`, `lbracket`, `rbracket`, `backslash`, `quote`, `ctrl`, `alt`, `opt`,
`fn`, `aa`. `;`, `.`, Entrée et `` ` `` gardent leur rôle. `Fn + Aa` ouvre l'aide et coupe le son (`Fn` et `Aa` ont aussi le leur).

Les 52 sons fournis, dans `sdcard/zab/soundbox/`, sont fabriqués par synthèse par `tools/make_sounds.py`.
Copie les fichiers `.wav` dans `/zab/soundbox/` (mode USB ou Wi-Fi Transfer) ; remplace ou ajoute
les tiens à ta guise.

## Choix du Wi-Fi

Dans **Web Radio** et **Wi-Fi Transfer**, la touche `W` liste les réseaux enregistrés avec
Wi-Fi Setup et se connecte à celui choisi. Une fois la connexion réussie, il est retenu dans
`/zab/config/zab-os.json` et essayé en premier les fois suivantes, les autres en secours.

## Wi-Fi Transfer

<p>
  <img src="documentation/screens/wifi-transfert.png" width="240" alt="Wi-Fi Transfer">
</p>

Envoie et récupère des fichiers depuis un navigateur, sans passer par le mode USB. Après la
connexion Wi-Fi (code PIN), le Cardputer affiche son adresse (`http://…`) et un code à 4 chiffres.
Sur un PC ou un téléphone du même réseau, ouvre l'adresse, identifiant `zab` et ce code.
La page permet de parcourir **toute la carte**, d'envoyer des fichiers (bouton ou glisser-déposer),
d'en télécharger et de créer des dossiers. Un fichier envoyé remplace celui de même nom.
Chaque ligne a des boutons pour renommer, copier, couper et supprimer ; avec les cases à cocher,
on supprime, coupe ou copie plusieurs éléments, puis **Paste** les colle dans le dossier ouvert.
La suppression demande une confirmation et efface aussi le contenu des dossiers : elle est définitive.
Les icônes viennent de Font Awesome, chargé depuis Internet par le navigateur.

Le code change à chaque ouverture ; après 20 codes faux l'accès est bloqué. La liaison n'est pas
chiffrée (HTTP) : à utiliser sur un réseau de confiance. Esc arrête le serveur.

## Couleurs

`C` dans le menu change la couleur. La dernière, multicolore, donne une teinte à chaque rubrique (menus et applis)
et des visualiseurs audio arc-en-ciel.

## Wallpaper

<p align="center">
  <img src="documentation/screens/wallpaper.png" width="240" alt="Wallpaper">&nbsp;&nbsp;&nbsp;&nbsp;
  <img src="documentation/screens/language.png" width="240" alt="Choix de la langue">
</p>

`System > Wallpaper` choisit le fond affiché derrière les tuiles du menu : aucun, nuit, coucher de soleil,
montagnes, grille néon, océan, forêt, ville, manga, course ou heavy metal. `Gauche` / `Droite` pour prévisualiser, `Entrée` pour
garder, `Del` pour annuler.

## USB Drive

<p>
  <img src="documentation/screens/usb-drive.png" width="240" alt="USB Drive">
</p>

La carte SD apparaît dans Windows comme une clé USB (le Wi-Fi est coupé). Éjecte le lecteur sur le PC
avant de quitter. Esc quitte, et il est refusé tant que le PC écrit. Le débit est
modeste (USB 1.1, carte lue en SPI).

## Wi-Fi Setup

<p align="center">
  <img src="documentation/screens/wifi-setup.png" width="240" alt="Wi-Fi Setup">
</p>

Les titres prennent la couleur de `zab-os`. Del revient d'un écran, Esc revient au menu principal
(Fn+Esc tape le caractère `` ` `` dans un mot de passe).

Le code PIN (au moins 6 caractères, créé la première fois) est demandé quand une fonction
en a besoin.

| Menu | Action |
|---|---|
| Connection test | Essaie les réseaux enregistrés un par un (`Testing [SSID]...OK/Fail`) |
| Stored Wi-Fi | Se connecter à un réseau enregistré |
| Remove Wi-Fi | Supprimer un réseau, après confirmation |
| Change PIN | Code actuel, puis nouveau code (deux fois) : les mots de passe sont rechiffrés |
| Scan Wi-Fi | Nouveau réseau : mot de passe, test, enregistrement |

Touches : `;` monter, `.` descendre, Entrée choisir, Del revenir. Mot de passe : Tab pour
masquer. Code PIN : Tab pour un code oublié (supprime les réseaux).

## Réutiliser dans un autre firmware

Son `platformio.ini`, dans un dossier à côté de `firmware` :

```ini
[env:cardputer]
platform = espressif32@^6.7.0
board = m5stack-stamps3
framework = arduino
build_flags =
    -DARDUINO_USB_CDC_ON_BOOT=1
    -DARDUINO_USB_MODE=1
lib_extra_dirs = ../firmware/lib
lib_deps =
    m5stack/M5Cardputer@^1.1.1
    bblanchon/ArduinoJson@^7.0.0
```

Puis :

```cpp
#include <M5Cardputer.h>
#include <CardputerWifiUI.h>

void setup() {
    M5Cardputer.begin(M5.config(), true);
    CardputerWifi::connectWifi();   // PIN, "Testing [SSID]...", rend la main connecté
}
```

`connectWifi()` utilise les réseaux préparés par **Wi-Fi Setup** : il ne crée pas de code PIN
et n'efface rien.

## Fichier `/zab/config/zab-wifi.json`

Le préfixe `zab-` évite qu'un autre programme écrase nos fichiers.

`version`, `salt`, `iterations`, `check` (vérifie le code), puis `networks[]` : `ssid`,
`password` (`iv`, `tag`, `data` en hexadécimal, AES-256-GCM, SSID authentifié), `bssid`,
`channel`, `ip`, `gateway`, `mask`, `dns`. L'adresse IP est enregistrée à titre
d'information : la connexion reste en DHCP.

## Sécurité

- Le code PIN n'est enregistré nulle part. La clé en est dérivée (PBKDF2-SHA256) avec un
  sel aléatoire et l'identifiant de la puce, et reste en mémoire vive.
- Quelqu'un qui a la carte SD et connaît l'identifiant de la puce (proche de son adresse
  MAC) peut essayer des codes sur un PC. Un code de 6 chiffres ne résiste pas à cela ;
  préfère au moins 8 caractères mêlant lettres et chiffres.
- Les SSID et adresses IP sont en clair.

## Application Windows (`flasher/`)

```powershell
cargo build --release --manifest-path flasher/Cargo.toml
```

L'exécutable est `flasher/target/release/cardputer-flasher.exe`. Ses tests lisent la
compilation de `zab-os` : lance `pio run -d firmware` avant `cargo test`.

## Licence

`zab-os` utilise ESP8266Audio 1.9.9 (GPL-3.0) et une version modifiée de TinySoundFont
(`firmware/src/tsf.h`, licences MIT et GPL-3.0).

## Déploiement par le câble

`.claude/skills/zab-deploy/scripts/zab.py deploy` compile, installe `zab-os` dans sa partition sans
toucher à M5Launcher, vérifie la version démarrée et copie `zab-os.bin` sur la carte. Tant que `zab-os`
affiche son menu principal, le PC branché en USB peut aussi lire et écrire la carte SD (`zab.py sd`).
