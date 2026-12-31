"""Compliment ou clash, pour rire."""
import random

import lang

from . import Result


def handle(question, state):
    words = lang.of(__name__)
    text = question.lower()
    if words.COMPLIMENT.search(text):
        return Result(random.choice(words.NICE), 'joie', play='clin')
    if words.CLASH.search(text):
        return Result(random.choice(words.MEAN), 'joie', play='rire')
