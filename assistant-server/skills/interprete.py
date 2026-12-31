"""Interprète : tant que le mode dure, chaque phrase est traduite (français vers l'autre langue, et
retour). Le serveur s'en charge avant toute autre skill (server.py)."""
import re
import time
from pathlib import Path

import lang

from . import Result

PRIORITY = 2
VOICES = Path(__file__).resolve().parent.parent / 'models' / 'piper'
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


def stops(text):
    return lang.of(__name__).STOP.search(lang.normalize(text))


def handle(question, state):
    global mode
    say = lang.of(__name__)
    text = question.lower().replace('’', "'")
    if not say.ASKS.search(text):
        return None
    word = getattr(say, 'WORD', r'\b{n}\b')
    name = next((n for n in say.LANGUAGES if re.search(word.format(n=n), text)), None)
    if not name:
        return Result(say.WHICH, 'pensif')
    code = say.LANGUAGES[name]
    voice = voice_for(code)
    # Le japonais demande en plus un module qui lit les kanjis (pip install "piper-tts[ja]")
    if not voice or code == 'ja' and not reads_japanese():
        return Result(say.missing(name), 'triste')
    mode = {'code': code, 'name': name, 'voice': voice, 'last': time.time()}
    return Result(say.starting(name), 'joie', follow=True)
