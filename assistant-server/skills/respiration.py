"""Respiration guidée : une minute, au rythme suivi par le visage (firmware/src/faceacts.h, « respire »)."""
import lang

from . import Result

INTRO, CYCLE, CYCLES = 4, 10, 6  # secondes ; les mêmes que dans faceacts.h


def timeline():
    """(seconde, mots) à placer dans un seul son."""
    words = lang.of(__name__)
    pairs = [(0, words.START)]
    for cycle in range(CYCLES):
        start = INTRO + cycle * CYCLE
        for offset, word in enumerate(words.BEATS):
            pairs.append((start + offset, word))
    return pairs + [(INTRO + CYCLES * CYCLE, words.END)]


def handle(question, state):
    words = lang.of(__name__)
    if words.ASKS.search(question.replace('’', "'")):
        return Result(words.ANNOUNCE, 'neutre', play='=respire', paced=timeline())
