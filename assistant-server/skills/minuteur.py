"""Minuteur avec rappels. Le Cardputer décompte lui-même : le PC peut s'éteindre ensuite."""
import re

import lang

from . import Result

LONGEST = 12 * 3600
MARKS = (600, 300, 60)  # rappels quand il reste 10, 5 et 1 minutes


def seconds(text):
    return lang.of(__name__).seconds(text)


def spell(total):
    return lang.of(__name__).spell(total)


def start(total):
    words = lang.of(__name__)
    total = min(int(total), LONGEST)
    if total < 5:
        return Result(words.UNKNOWN, 'pensif')
    marks = [m for m in MARKS if m <= total * 0.8] + [0]
    return Result(words.started(spell(total)), 'joie', f"{total};{','.join(map(str, marks))}")


def remaining(state):
    words = lang.of(__name__)
    left = state.get('timer', 0)
    return Result(words.remaining(spell(left))) if left else Result(words.NONE, 'neutre')


def stop(state):
    words = lang.of(__name__)
    if not state.get('timer'):
        return Result(words.NONE, 'neutre')
    return Result(words.CANCELLED, 'neutre', '0;')


def handle(question, state):
    words = lang.of(__name__)
    if words.AT_A_TIME.search(question):
        return None
    asks = words.ASKS.search(question)
    if asks and words.STOP.search(question):
        return stop(state)
    duration = seconds(question)
    if asks and duration:
        return start(duration)
    if words.LEFT.search(question) and (asks or state.get('timer') and words.UNNAMED_LEFT.search(question)):
        return remaining(state)


def tool():
    words = lang.of(__name__)
    return {'type': 'function', 'function': {
        'name': 'minuteur', 'description': words.TOOL,
        'parameters': {'type': 'object', 'required': ['action'], 'properties': {
            'action': {'type': 'string', 'enum': ['lancer', 'restant', 'annuler']},
            'minutes': {'type': 'number', 'description': words.MINUTES}}}}}


def run(arguments, state):
    action = arguments.get('action')
    if action == 'annuler':
        return stop(state)
    if action == 'restant':
        return remaining(state)
    return start(float(arguments.get('minutes') or 0) * 60)


def say(request):
    """« total:restant » -> la phrase du rappel."""
    found = re.fullmatch(r'(\d{1,5}):(\d{1,5})', request)
    if not found:
        return None
    return lang.of(__name__).reminder(int(found[2]), int(found[1]))
