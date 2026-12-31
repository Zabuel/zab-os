"""Horoscope du jour : demande le signe, cherche sur internet, le modèle résume."""
import re
import time
from datetime import date

import lang
import tools

from . import Result

asked = 0.0  # quand le signe a été demandé


def sign_in(text):
    word = getattr(lang.of(__name__), 'WORD', r'\b{pattern}\b')
    for name, pattern in lang.of(__name__).SIGNS.items():
        if re.search(word.format(pattern=pattern), text, re.I):
            return name


def read(sign):
    global asked
    words = lang.of(__name__)
    asked = 0.0
    if 'recherche_web' not in tools.available():
        return Result(words.OFFLINE, 'triste')
    today = f'{date.today():%d/%m/%Y}'
    print(f'consultation : horoscope {sign} {today}', flush=True)
    found = tools.call('recherche_web', {'question': words.query(sign, today)})
    return Result('', think=words.think(found, sign))


def handle(question, state):
    global asked
    words = lang.of(__name__)
    if not words.ASKS.search(question):
        return None
    sign = sign_in(question)
    if sign:
        return read(sign)
    asked = time.time()
    return Result(words.WHICH, 'joie', follow=True)


def answer(question, state):
    if time.time() - asked < 90 and sign_in(question):
        return read(sign_in(question))
