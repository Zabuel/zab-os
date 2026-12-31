"""« Synchronise le calendrier Google » : le Cardputer mène la suite (voir google_agenda.py)."""
import lang

from . import Result

PRIORITY = 3  # avant le calendrier, qui prendrait la phrase pour lui


def handle(question, state):
    words = lang.of(__name__)
    if not words.ASKS.search(question) or words.NOTE.search(question):
        return None
    return Result(words.GOING, 'joie', order='sync=google')


def say(request):
    """Les phrases dites pendant l'import, demandées par le Cardputer."""
    words = lang.of(__name__)
    asked = request.split()
    if len(asked) < 3 or asked[0] != 'sync':
        return None
    if asked[1] == 'error':
        return words.ERRORS.get(asked[2], words.ERRORS['internet'])
    if asked[1] == 'address':
        return words.ADDRESS
    if asked[1] == 'import' and asked[2].isdigit():
        return words.received(int(asked[2]))
    if asked[1] == 'done' and asked[2].isdigit():
        left = int(asked[3]) if len(asked) > 3 and asked[3].isdigit() else 0
        return words.done(asked[2], left)
