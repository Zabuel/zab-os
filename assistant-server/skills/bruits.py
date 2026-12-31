"""Rot et pet à la demande : un son tout fait (dossier sounds) et la tête qui va avec."""
from pathlib import Path

import lang

from . import Result

SOUNDS = Path(__file__).resolve().parent.parent / 'sounds'


def noise(name):
    # « = » : la tête est jouée pendant le son, et non après
    return Result(lang.of(__name__).WRITTEN[name], 'joie', play=f'={name}', sound=str(SOUNDS / f'{name}.wav'))


def handle(question, state):
    for name, asks in lang.of(__name__).ASKS.items():
        if asks.search(question):
            return noise(name)
