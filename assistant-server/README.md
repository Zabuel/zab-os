# Serveur de l'assistant

Écoute (Whisper), réflexion (Ollama) et voix (Piper) tournent sur le PC ; le Cardputer n'envoie que le son.

## Installation

Il faut Windows. Une carte NVIDIA d'au moins 8 Go est conseillée ; sinon tout tourne sur le processeur,
plus lentement.

Double-cliquer sur **`install.bat`**, avec la carte SD du Cardputer branchée. Sans rien demander, il :

- installe Python et Ollama s'ils manquent (avec `winget`) ;
- installe les bibliothèques et télécharge la voix, la reconnaissance vocale et le modèle (plusieurs Go) ;
- choisit la carte NVIDIA si elle répond, sinon le processeur ;
- crée le code secret et le copie sur la carte SD ;
- ouvre le port 8737 du pare-feu sur le réseau privé (Windows demande une autorisation) ;
- crée le raccourci du bureau, puis fait un essai complet et affiche ce qui manque.

Il se relance sans risque : ce qui est déjà là est gardé. Options :

```powershell
.\install.bat --langues anglais,japonais
.\install.bat --check
.\install.bat --questions
```

`--langues` ajoute des voix à l'interprète (anglais, espagnol, allemand, italien, portugais, néerlandais,
japonais, ou `toutes`) ; `--check` dit ce qui est prêt sans rien changer ; `--questions` permet de choisir les
réglages. Si la carte n'est pas trouvée, ajouter `--carte E` (sa lettre).

Puis `start.bat`. PC et Cardputer doivent être sur le même réseau ; Windows peut demander d'autoriser
Python sur le réseau privé. Le port est le 8737 (UDP et TCP).

## Réglages (`config.json`)

| Clé | Rôle |
|---|---|
| `model` | modèle Ollama, qui doit savoir utiliser des outils |
| `whisper`, `device` | reconnaissance vocale ; `cuda` ou `cpu` |
| `voice`, `pitch` | voix Piper et hauteur (1 = voix d'origine) |
| `city` | ville par défaut pour la météo |
| `web` | recherche web et actualités |

Redémarrer le serveur après un changement.

## Skills

Chaque fichier de `skills/` est une capacité, chargée au démarrage : voir `skills/__init__.py` pour ce
qu'il peut définir, et `skills/minuteur.py` comme exemple.

## Google Agenda

Dire « Pixel, synchronise le calendrier Google ». La première fois, le PC ouvre une fenêtre : elle explique où trouver
l'« Adresse secrète au format iCal » dans Google Agenda ; la coller et cliquer sur « Enregistrer », dans les deux
minutes (sinon, redemander). Une ligne par agenda.

La lecture se fait dans un seul sens, de Google vers le Cardputer. L'adresse donne accès à tout l'agenda : elle
est gardée chiffrée dans `google_key.txt` (chiffrement de Windows, lisible seulement par ce compte sur ce PC),
ignorée par git. Pour en changer, supprimer ce fichier. Pour la révoquer, la réinitialiser dans Google Agenda.

## Histoires

« Raconte-moi une histoire » en tire une au hasard du dossier `stories/` : un fichier texte par histoire, le titre
en première ligne. Dossier vide : le modèle en invente une courte. On peut y déposer ses propres textes.

`.venv\\Scripts\\python.exe stories_fetch.py` le remplit avec les contes d'iletaitunehistoire.com. Le site autorise
une seule copie, sur un seul ordinateur, pour l'usage privé : `stories/` est ignoré par git.

## Ce qui sort du réseau local

La météo (Open-Meteo), Wikipédia et, si `web` est actif, la recherche (DuckDuckGo) reçoivent la question
ou son sujet. Le programme télé est un guide téléchargé sur xmltvfr.fr au plus deux fois par jour, sans rien envoyer de la question. La synchronisation lit l'agenda chez Google ; les rendez-vous passent ensuite en clair du PC au Cardputer. Le son reste sur le PC, mais circule en clair entre le Cardputer et lui.
