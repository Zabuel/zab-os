"""Ouvrir une application de zab-os. Les noms sont ceux du menu (firmware/src/main.cpp).
En la quittant avec Esc, on revient dans l'assistant."""
import re

import lang

from . import Result

# « lance les dés » joue et « lance un pomodoro » le démarre : pour l'application, « ouvre » ou « l'appli »
STRICT = {'Dice', 'Pomodoro'}


def handle(question, state):
    words = lang.of(__name__)
    text = question.lower().replace('’', "'")
    for name, said, answer in words.APPS:
        written = '[ -]?'.join(map(re.escape, re.split(r'[ -]', name.lower())))
        found = words.command(text, f'{said}|{written}')
        if not found:
            continue
        shows, puts, app = found
        if not app and (puts and name not in ('Web Radio', 'Music Player') or name in STRICT and not shows):
            return None
        return Result(words.opening(answer), 'joie', order=f'app={name}')
