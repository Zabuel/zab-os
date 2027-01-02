# Carte SD

Copier le dossier `zab/` à la racine de la carte (lecteur de cartes, ou `USB Drive` sur le Cardputer).

| Dossier | Contenu | Appli |
|---|---|---|
| `zab/car/` | sons d'ambiance, fabriqués par `tools/car_sounds.py` | Car Travel |
| `zab/news/` | flux RSS prêts à l'emploi (`feeds.txt`) ; il remplace la liste déjà enregistrée sur la carte | News |
| `zab/moobox/` | vache, canard et cochon, tirés de [BigSoundBank](https://bigsoundbank.com) (CC0) et raccourcis | Moo Box |
| `zab/radio/` | listes de stations | Web Radio |
| `zab/remote/` | codes de télécommande | TV Remote |
| `zab/words/` | listes de 100 mots par langue | Hangman, Mystery Word |
| `zab/soundbox/` | bruitages, fabriqués par `tools/make_sounds.py` | Sound Box |
| `zab/soundfont/` | banque de sons à ajouter soi-même ([voir ici](zab/soundfont/README.md)) | lecteur MIDI |

`zab/assistant/noserver_<langue>.wav` : ce que Pixel dit quand le serveur du PC est introuvable.

Le reste (réglages, Wi-Fi, mémos, notes, captures d'écran) est créé par zab-os à l'usage. Le code secret de l'assistant,
`zab/assistant/token.txt`, est écrit par `assistant-server/setup.py`.
