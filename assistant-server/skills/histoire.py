"""Une courte histoire ; celle du soir se termine par le sommeil."""
import re

from . import Result, jeux

ABOUT = 'Histoires : raconte-moi une histoire du soir.'
PRIORITY = 1
ASKS = re.compile(r"\braconte[rz]?(?:[- ](?:moi|nous))? (?:une|l')\s*(?:petite |courte |jolie )?histoire\b(?! de (?:france|la |l'))|"
                  r"\bhistoire du soir\b|\bhistoire pour (?:dormir|m'endormir)\b", re.I)
NIGHT = re.compile(r"\b(du soir|pour (?:dormir|m'endormir|s'endormir)|avant de dormir)\b", re.I)


def handle(question, state):
    text = question.replace('’', "'")
    if not ASKS.search(text):
        return None
    night = bool(NIGHT.search(text))
    think = (f'Demande : « {question} ». Raconte une histoire originale et douce, en six à huit phrases courtes, '
             "sans titre." + (" C'est l'histoire du soir : termine au calme, puis souhaite bonne nuit, sans question."
                              if night else ''))
    if night:
        jeux.keep('')
    return Result('', 'neutre' if night else 'joie', think=think, length=500, play='sommeil' if night else '')
