"""Une histoire tirée au hasard du dossier stories/ (un fichier texte par histoire, le titre en première ligne) ;
s'il est vide, le modèle en invente une courte. Celle du soir se termine par le sommeil."""
import random
import re
from pathlib import Path

from . import Result, jeux

ABOUT = 'Histoires : raconte-moi une histoire du soir.'
PRIORITY = 1
FOLDER = Path(__file__).resolve().parent.parent / 'stories'
last = None  # pas deux fois de suite la même
ASKS = re.compile(r"\braconte[rz]?(?:[- ](?:moi|nous))? (?:une|l')\s*(?:petite |courte |jolie )?histoire\b(?! de (?:france|la |l'))|"
                  r"\bhistoire du soir\b|\bhistoire pour (?:dormir|m'endormir)\b", re.I)
NIGHT = re.compile(r"\b(du soir|pour (?:dormir|m'endormir|s'endormir)|avant de dormir)\b", re.I)


def pick():
    """(titre, texte) d'une histoire du dossier, ou None."""
    global last
    found = sorted(FOLDER.glob('*.txt'))
    if len(found) > 1 and last in found:
        found.remove(last)
    random.shuffle(found)
    for path in found:
        title, _, text = path.read_text(encoding='utf-8-sig', errors='replace').strip().partition('\n')
        if text.strip():
            last = path
            # La voix a besoin d'une ponctuation à la fin de chaque ligne
            lines = (line.strip() for line in text.split('\n'))
            return title.strip(), ' '.join(line if line[-1] in '.!?…:;,»"' else f'{line}.' for line in lines if line)


def handle(question, state):
    text = question.replace('’', "'")
    if not ASKS.search(text):
        return None
    night = bool(NIGHT.search(text))
    if night:
        jeux.keep('')
    told = pick()
    if told:
        title, story = told
        return Result(f'{title.rstrip(".")}. {story}' + (' Bonne nuit.' if night else ''),
                      'neutre' if night else 'joie', play='sommeil' if night else '')
    think = (f'Demande : « {question} ». Raconte une histoire originale et douce, en six à huit phrases courtes, '
             "sans titre." + (" C'est l'histoire du soir : termine au calme, puis souhaite bonne nuit, sans question."
                              if night else ''))
    return Result('', 'neutre' if night else 'joie', think=think, length=500, play='sommeil' if night else '')
