"""Une histoire tirée au hasard du dossier stories/ (un fichier texte par histoire, le titre en première ligne ;
stories/en/ pour l'anglais) ; s'il est vide, le modèle en invente une courte. Celle du soir se termine par le
sommeil."""
import random
from pathlib import Path

import lang

from . import Result, jeux

PRIORITY = 1
FOLDER = Path(__file__).resolve().parent.parent / 'stories'
last = None  # pas deux fois de suite la même


def pick():
    """(titre, texte) d'une histoire du dossier, ou None."""
    global last
    found = sorted((FOLDER / lang.of(__name__).FOLDER).glob('*.txt'))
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
    words = lang.of(__name__)
    text = question.replace('’', "'")
    if not words.ASKS.search(text):
        return None
    night = bool(words.NIGHT.search(text))
    if night:
        jeux.keep('')
    told = pick()
    if told:
        title, story = told
        return Result(f'{title.rstrip(".")}. {story}' + (f' {words.GOOD_NIGHT}' if night else ''),
                      'neutre' if night else 'joie', play='sommeil' if night else '')
    return Result('', 'neutre' if night else 'joie', think=words.think(question, night), length=500,
                  play='sommeil' if night else '')
