"""Réglages de l'installation : config.json (écrit par setup.py), sinon ces valeurs."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
FILE = ROOT / 'config.json'
DEFAULTS = {
    'model': 'gemma4:e4b',             # modèle Ollama (il doit savoir utiliser des outils)
    'whisper': 'large-v3-turbo',       # reconnaissance vocale
    'device': 'cuda',                  # 'cuda' (carte NVIDIA) ou 'cpu'
    'voice': 'fr_FR-siwis-medium',     # voix Piper
    'pitch': 1.32,                     # hauteur de la voix, 1 = voix d'origine
    'city': '',                        # ville par défaut pour la météo
    'web': True,                       # recherche web et actualités (DuckDuckGo)
}


def load():
    saved = json.loads(FILE.read_text(encoding='utf-8')) if FILE.exists() else {}
    return {**DEFAULTS, **saved}
