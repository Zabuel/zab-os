# Le menu de zab-os

![Arbre du menu avec les écrans de chaque application](arborescence-menu.png)

46 applications, 12 dossiers. Relevé dans `firmware/src/main.cpp`.

```text
ZAB-OS
├── Audio/
│   ├── Player/
│   │   ├── Web Radio       radios sur internet (Wi-Fi)
│   │   └── Music Player    les musiques de la carte SD
│   ├── Tools/
│   │   ├── Voice Memo      dictaphone
│   │   ├── Sound Meter     sonomètre
│   │   └── Morse           code morse
│   ├── Fun/
│   │   ├── Sound Box       boîte à sons
│   │   └── Moo Box         vache, canard, cochon : pivote-le
│   ├── Guitar/
│   │   ├── Guitar Tuner    accordeur
│   │   └── Metronome       métronome
│   └── Relaxation/
│       ├── Relax           bruits et ambiances pour dormir
│       ├── Car Travel      sons d'un voyage en voiture
│       └── Fireworks       feu d'artifice
├── Assistant       Pixel, l'assistant vocal (Wi-Fi)
├── Tools/
│   ├── Spirit Level    niveau à bulle
│   ├── TV Remote       télécommande de télé
│   ├── PC/
│   │   ├── Keyboard        clavier Bluetooth ou USB
│   │   ├── Air Mouse       souris en bougeant le Cardputer
│   │   ├── ShortCut        raccourcis envoyés au PC
│   │   └── Gamepad         manette
│   ├── QR Code         crée un QR code
│   ├── Notepad         bloc-notes
│   ├── Calculator      calculatrice
│   └── Converter       convertisseur d'unités
├── Clock/
│   ├── Alarm           réveil
│   ├── Countdown       compte à rebours
│   ├── Stopwatch       chronomètre
│   ├── Pomodoro        travail et pauses
│   ├── World Clock     heure dans le monde (Wi-Fi)
│   ├── Days Left       jours restants avant une date
│   └── Calendar        évènements et anniversaires
├── Game/
│   ├── Dice            dés
│   ├── PassBomb        bombe à mèche secrète
│   ├── Marble Maze     labyrinthe à bille
│   ├── Tightrope       rester debout sur la corde
│   ├── Brick Breaker   casse-briques
│   ├── Echo            suite de couleurs ou de lettres à répéter
│   ├── Vocalize        chanter des notes, note sur 20
│   ├── Reflex Duel     réflexes à deux joueurs
│   └── Word Rain       taper les mots qui tombent
├── System/
│   ├── Language        langue de zab-os
│   ├── Wallpaper       fond d'écran du menu
│   ├── Wi-Fi Setup     choisir le réseau
│   ├── Wi-Fi Transfer  échanger des fichiers par le Wi-Fi (Wi-Fi)
│   ├── USB Drive       la carte SD vue comme une clé USB
│   └── Charge          recharge de la batterie
└── Service/
    └── Weather         météo (Wi-Fi)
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
