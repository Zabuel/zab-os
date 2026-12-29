"""Respiration guidée : une minute, au rythme suivi par le visage (firmware/src/faceacts.h, « respire »)."""
import re

from . import Result

ABOUT = 'Respiration guidée : exercice de respiration.'
ASKS = re.compile(r"\b(?:exercice|séance) de respiration\b|\brespiration guidée\b|\bcohérence cardiaque\b|"
                  r"\b(?:aide[- ]moi à|fais[- ]moi) (?:respirer|me calmer)\b", re.I)
INTRO, CYCLE, CYCLES = 4, 10, 6  # secondes ; les mêmes que dans faceacts.h


def timeline():
    """(seconde, mots) à placer dans un seul son."""
    pairs = [(0, 'On respire ensemble. Suis mon visage.')]
    for cycle in range(CYCLES):
        start = INTRO + cycle * CYCLE
        for offset, word in enumerate(['Inspire', 'deux', 'trois', 'quatre', 'cinq',
                                       'Expire', 'deux', 'trois', 'quatre', 'cinq']):
            pairs.append((start + offset, word))
    return pairs + [(INTRO + CYCLES * CYCLE, 'Bravo. Respire normalement.')]


def handle(question, state):
    if ASKS.search(question.replace('’', "'")):
        return Result('On respire ensemble.', 'neutre', play='=respire', paced=timeline())
