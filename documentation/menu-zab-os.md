# Le menu de zab-os

![Arbre du menu avec les écrans de chaque application](arborescence-menu.png)

65 applications, 19 dossiers. Relevé dans `firmware/src/main.cpp`.

```text
ZAB-OS
├── Audio/
│   ├── Player/
│   │   ├── Web Radio          radios sur internet (Wi-Fi)
│   │   └── Music Player       les musiques de la carte SD
│   ├── Tools/
│   │   ├── Voice Memo         dictaphone
│   │   └── Sound Meter        sonomètre
│   ├── Fun/
│   │   ├── Sound Box          boîte à sons
│   │   └── Moo Box            vache, canard, cochon : pivote-le
│   ├── Guitar/
│   │   ├── Guitar Tuner       accordeur
│   │   └── Metronome          métronome
│   └── Relaxation/
│       ├── Relax              bruits et ambiances pour dormir
│       ├── Car Travel         sons d'un voyage en voiture
│       └── Fireworks          feu d'artifice
├── Assistant          Pixel, l'assistant vocal (Wi-Fi)
├── Tools/
│   ├── Torch              lampe torche
│   ├── Spirit Level       niveau à bulle
│   ├── Calculator         calculatrice
│   ├── Converter          convertisseur d'unités
│   ├── QR Code            crée un QR code
│   ├── TV Remote          télécommande de télé
│   ├── Morse              code morse
│   └── PC/
│       ├── Keyboard           clavier Bluetooth ou USB
│       ├── Air Mouse          souris en bougeant le Cardputer
│       ├── ShortCut           raccourcis envoyés au PC
│       ├── Vault              coffre de mots de passe, tapés sur le PC
│       └── Gamepad            manette
├── Organizer/
│   ├── TaskList           listes à cocher, dont les courses
│   ├── Calendar           évènements et anniversaires
│   ├── Days Left          jours restants avant une date
│   └── Notepad            bloc-notes
├── Clock/
│   ├── Alarm              réveil
│   ├── Countdown          compte à rebours
│   ├── Stopwatch          chronomètre
│   ├── Pomodoro           travail et pauses
│   └── World Clock        heure dans le monde (Wi-Fi)
├── Game/
│   ├── Brain/
│   │   ├── Mystery Word       mot de 5 lettres à trouver
│   │   ├── Hangman            pendu
│   │   ├── Numbers & Letters  le compte est bon, des lettres
│   │   ├── Minesweeper        démineur
│   │   └── Echo               suite de couleurs ou de lettres à répéter
│   ├── Action/
│   │   ├── Marble Maze        labyrinthe à bille
│   │   ├── Tightrope          rester debout sur la corde
│   │   ├── Brick Breaker      casse-briques
│   │   ├── Reflex Duel        réflexes à deux joueurs
│   │   ├── Word Rain          taper les mots qui tombent
│   │   └── Vocalize           chanter des notes, note sur 20
│   └── Party/
│       ├── Dice               dés
│       └── PassBomb           bombe à mèche secrète
├── Modules/
│   ├── BLE/
│   │   ├── BLE Scanner        appareils détectés, triés par signal
│   │   └── BLE Radar          les appareils détectés autour de soi
│   ├── Cap LoRa/
│   │   ├── GPS                position, altitude et satellites
│   │   ├── Speedometer        vitesse, distance, moyenne
│   │   ├── GPS Track          enregistre un parcours en GPX
│   │   ├── Find Back          retrouver un point mémorisé
│   │   ├── Geocaching         aller vers des coordonnées
│   │   ├── Zone Alert         sonne hors d’un rayon
│   │   ├── Sun Clock          heure par satellite, lever et coucher
│   │   └── Radio Analyzer     activité radio autour de 868 MHz
│   └── MeshChat           autre programme installé (redémarre)
├── Internet/
│   ├── Weather            météo (Wi-Fi)
│   └── News               flux RSS, lus à voix haute par Pixel
└── System/
    ├── Language           langue de zab-os
    ├── Wallpaper          fond d'écran du menu
    ├── Wi-Fi Setup        choisir le réseau
    ├── Wi-Fi Transfer     échanger des fichiers par le Wi-Fi (Wi-Fi)
    ├── USB Drive          la carte SD vue comme une clé USB
    └── Charge             recharge de la batterie
```

| Touche | Action |
|---|---|
| `, /` | élément précédent, suivant |
| `Entrée ou .` | ouvrir |
| `;  ou Del` | remonter d'un niveau |
| `Esc` | retour au premier niveau |
| `- =` | luminosité |
| `C` | couleur |
| `[ ]` | transparence des icônes |
| `Fn + Aa` | aide |

La même page dépliable : [menu-zab-os.html](menu-zab-os.html) (à télécharger puis ouvrir dans un navigateur).
