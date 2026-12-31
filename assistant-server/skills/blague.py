"""Blagues écrites à l'avance : le petit modèle en invente de mauvaises."""
from datetime import date

import lang

from . import Result

told = 0


def handle(question, state):
    global told
    words = lang.of(__name__)
    if not words.ASKS.search(question):
        return None
    joke = words.JOKES[(date.today().toordinal() + told) % len(words.JOKES)]  # la première est celle du jour
    told += 1
    return Result(joke, 'joie', play='rire')
