"""Les sons de l'application Relax, pour s'endormir ou se détendre, avec une durée."""
import re
import time

import lang

from . import Result, minuteur

listed = 0.0


def play(said, question):
    words = lang.of(__name__)
    seconds = minuteur.seconds(question)
    minutes = max(1, round(seconds / 60)) if seconds else 30
    index, _, name = next(s for s in words.SOUNDS if re.fullmatch(s[1], said, re.I))
    return Result(words.putting(name, minuteur.spell(minutes * 60)), 'joie', order=f'app=Relax;{index};{minutes}')


def handle(question, state):
    global listed
    words = lang.of(__name__)
    text = question.replace('’', "'")
    if words.LIST.search(text):
        listed = time.time()
        return Result(words.which(', '.join(name for _, _, name in words.SOUNDS)), 'joie', follow=True)
    found = words.PLAY.search(text)
    if found:
        return play(found[1], text)


def answer(question, state):
    """Le choix après la liste : « la pluie »."""
    found = time.time() - listed <= 40 and lang.of(__name__).ALONE.search(question.replace('’', "'"))
    if found:
        return play(found[1], question)
