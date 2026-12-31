"""Volume et luminosité du Cardputer, à la voix."""
import re

import lang

from . import Result


def handle(question, state):
    words = lang.of(__name__)
    text = question.lower().replace('’', "'")
    for pattern, order in words.RULES:
        found = re.search(pattern, text)
        if found:
            if '=' not in order:
                order = f'{order}={min(int(found[1]), 100)}'
            return Result(words.DONE, 'joie', order=order)
