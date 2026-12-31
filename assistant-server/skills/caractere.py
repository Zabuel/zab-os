"""Le caractère de Pixel, demandé à la voix ou choisi dans l'écran « Options » du Cardputer.

Il règle le ton des réponses rédigées par le modèle et, si aucune voix n'est choisie, la hauteur de la voix.
Les réponses toutes faites (minuteur, jeux, blagues) restent les mêmes."""
import re

import lang
import memory

from . import Result

# nom -> hauteur de la voix (None : la voix habituelle)
CHARACTERS = {'normal': None, 'grognon': 0.95, 'coach': 1.2, 'pirate': 0.85, 'majordome': 1.05, 'dragueur': 1.12,
              'grossier': 1.15, 'technique': 1.22}


def current():
    found = memory.load('character', 'normal')
    return found if found in CHARACTERS else 'normal'


def choose(name):
    memory.save('character', name)  # la confirmation est déjà dite avec la nouvelle voix
    return Result(lang.of(__name__).SAID[name], 'joie')


def trait():
    """(adjectifs, consignes) pour la consigne du modèle."""
    words = lang.of(__name__)
    mood, style = words.TRAITS[current()]
    return mood, style + words.FACTS if style else ''


def sample():
    """La phrase d'essai de l'écran Options, ou None pour le caractère normal."""
    return lang.of(__name__).SAMPLES.get(current())


def handle(question, state):
    words = lang.of(__name__)
    text = question.lower().replace('’', "'")
    for name, said in words.WORDS.items():
        if re.search(words.CHOOSE.format(words=said), text):
            return choose(name)
