"""Rot et pet à la demande : un son tout fait (dossier sounds) et la tête qui va avec."""
import re
from pathlib import Path

from . import Result

ABOUT = 'Bruits : un rot ou un pet.'
SOUNDS = Path(__file__).resolve().parent.parent / 'sounds'
# La transcription écrit souvent ces mots d'une syllabe autrement (« raw », « paix ») :
# admis seulement après « fais un »
ORDER = r"\b(fais|faire|fait|lâche[rz]?)\b\W+(moi\W+)?(un|une|le)\W+((gros|petit|beau)\W+)?"
ASKS = {'pet': re.compile(r"\b(pète[s]?|péter|pets?|proute?s?|farts?)\b|" + ORDER + r"(pets?|paix|pais|pett?e?|pêt)\b", re.I),
        'rot': re.compile(r"\b(rote[s]?|roter|rots?|rototos?|burps?)\b|" + ORDER + r"(rots?|raw|row|rô|ro|rôt|rau|rhô|roh|renvoi)\b", re.I)}

def noise(name):
    # « = » : la tête est jouée pendant le son, et non après
    return Result(f'*{name}*', 'joie', play=f'={name}', sound=str(SOUNDS / f'{name}.wav'))


def handle(question, state):
    for name, asks in ASKS.items():
        if asks.search(question):
            return noise(name)
