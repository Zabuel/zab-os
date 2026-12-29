# Serveur de l'assistant

Écoute (Whisper), réflexion (Ollama) et voix (Piper) tournent sur le PC ; le Cardputer n'envoie que le son.

## Installation

Il faut Windows, Python 3.10 ou plus récent et [Ollama](https://ollama.com/download). Une carte NVIDIA
d'au moins 8 Go est conseillée ; sinon choisir `cpu`, plus lent.

```powershell
python setup.py
```

Il pose les questions, installe les bibliothèques, télécharge les modèles (plusieurs Go), crée le code
secret et le copie sur la carte SD du Cardputer. Le relancer permet de changer un réglage.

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

## Ce qui sort du réseau local

La météo (Open-Meteo), Wikipédia et, si `web` est actif, la recherche (DuckDuckGo) reçoivent la question
ou son sujet. Le son reste sur le PC, mais circule en clair entre le Cardputer et lui.
