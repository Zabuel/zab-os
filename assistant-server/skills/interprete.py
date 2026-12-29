"""Interprète : tant que le mode dure, chaque phrase est traduite (français vers l'autre langue, et
retour). Le serveur s'en charge avant toute autre skill (server.py)."""
import re
import time
from pathlib import Path

from . import Result

ABOUT = "Interprète : fais l'interprète en anglais."
PRIORITY = 2
VOICES = Path(__file__).resolve().parent.parent / 'models' / 'piper'
LANGUAGES = {'anglais': 'en', 'espagnol': 'es', 'allemand': 'de', 'italien': 'it', 'portugais': 'pt',
             'néerlandais': 'nl', 'chinois': 'zh', 'japonais': 'ja'}
ASKS = re.compile(r"\b(?:fais|faire|sois|joue|active|lance|mets)(?:[- ]moi)?\b.{0,20}\binterpr[eèé]te\b|"
                  r"\bmode (?:interprète|traduction)\b|^\W*(?:(?:ok|pixel)\W+)*interpr[eèé]te\b|\bmon interprète\b", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*(?:stop|stoppe|arrête|arrêtez|arrêter|fin|terminé|c'est fini|stop it|that's all)"
                  r"(?:\W+(?:l'interprète|la traduction|pixel|merci))*\W*$|^\W*(?:ストップ|やめて|終わり)\W*$", re.I)
IDLE = 120  # secondes sans phrase avant d'abandonner le mode
mode = None  # {'code', 'name', 'voice', 'last'}


def voice_for(code):
    found = sorted(VOICES.glob(f'{code}_*.onnx'))
    return found[0] if found else None


def reads_japanese():
    """Le module qui lit les kanjis est-il là, avec tout ce qu'il lui faut ?"""
    try:
        import pyopenjtalk  # noqa: F401
    except ImportError:
        return False
    return True


def active():
    global mode
    if mode and time.time() - mode['last'] > IDLE:
        mode = None
    return mode


def stop():
    global mode
    mode = None


def handle(question, state):
    global mode
    text = question.lower().replace('’', "'")
    if not ASKS.search(text):
        return None
    name = next((n for n in LANGUAGES if re.search(rf'\b{n}\b', text)), None)
    if not name:
        return Result('Dis-moi la langue, par exemple : interprète anglais.', 'pensif')
    voice = voice_for(LANGUAGES[name])
    # Le japonais demande en plus un module qui lit les kanjis (pip install "piper-tts[ja]")
    if not voice or name == 'japonais' and not reads_japanese():
        return Result(f"Je n'ai pas encore la voix pour parler {name} : sur le PC, relance install point bat avec l'option langues {name}.", 'triste')
    mode = {'code': LANGUAGES[name], 'name': name, 'voice': voice, 'last': time.time()}
    return Result(f"D'accord, je traduis entre le français et l'{name}." if name[0] in 'aei' else
                  f"D'accord, je traduis entre le français et le {name}.", 'joie', follow=True)
