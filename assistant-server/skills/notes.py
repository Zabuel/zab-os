"""Prise de note à la voix : une ligne ajoutée à la note « notes » du Notepad du Cardputer."""
from datetime import datetime

import lang

from . import Result, courses

PRIORITY = 1  # la phrase notée peut parler de minuteur ou de rappel


def say(request):
    """« notes » puis la fin de la note du Cardputer -> la phrase à lire."""
    words = lang.of(__name__)
    head, _, body = request.partition('\n')
    if head != 'notes':
        return None
    lines = [words.dated(line.strip()) for line in body.splitlines() if line.strip()]
    if not lines:
        return words.NONE
    return words.latest(line.rstrip('.!?') + '.' for line in lines[-6:])


def handle(question, state):
    words = lang.of(__name__)
    text = question.replace('’', "'")
    if words.READ.search(text):
        return Result(words.HERE, 'joie', order='read=notes')
    found = words.ASKS.search(text)
    if not found or courses.adds(text):
        return None
    said = found[1].strip(' .!?')
    if not said:
        return None
    return Result(words.SAVED, 'joie', order=f'note={datetime.now():%d/%m %H:%M} : {said}')
