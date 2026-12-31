"""Aventure dont tu es le héros : le modèle raconte, on répond à voix haute, il invente la suite.
Le serveur garde toute la partie et s'en charge avant les autres skills (server.py)."""
import random
import re
import time

import lang

TURNS = 7
IDLE = 300  # secondes sans réponse avant d'oublier la partie
game = None  # {'messages', 'turn', 'bag', 'last'}


def active():
    global game
    if game and time.time() - game['last'] > IDLE:
        game = None
    return game


def playing():
    return bool(active())


def expects(question):
    """Pendant une partie, une réponse se dit sans « Pixel ». Pas n'importe quelle phrase : une conversation
    à côté ne doit pas jouer à sa place."""
    say = lang.of(__name__)
    text = question.replace('’', "'")
    return bool(active() and (say.MOVE.search(text) or say.STOP.search(text)))


def stops(text):
    return lang.of(__name__).STOP.search(lang.normalize(text))


def stop():
    global game
    game = None


def start(question):
    """Ouvre une partie si on en demande une. Renvoie False sinon."""
    global game
    say = lang.of(__name__)
    found = say.ASKS.search(lang.normalize(question).replace('’', "'"))
    if not found:
        return False
    theme = say.theme(found['theme']) if found['theme'] else random.choice(say.THEMES)
    game = {'messages': [{'role': 'system', 'content': say.rules(theme, TURNS)},
                         {'role': 'user', 'content': say.opening(TURNS)}],
            'turn': 1, 'bag': say.NOTHING, 'last': time.time()}
    return True


def answer_with(move):
    game['turn'] += 1
    game['messages'].append({'role': 'user', 'content': lang.of(__name__).step(move, game['turn'], TURNS, game['bag'])})
    game['last'] = time.time()


def tell(text):
    """Range la réponse du modèle. Renvoie ce qu'il faut dire, et si la partie est finie."""
    say = lang.of(__name__)
    found = say.BAG.search(text)
    if found:
        game['bag'] = ' '.join(found[1].split()).strip(' .*') or say.NOTHING
    game['messages'].append({'role': 'assistant', 'content': text})
    game['last'] = time.time()
    over = game['turn'] >= TURNS
    if over:
        stop()
    return say.BAG.sub('', text).strip(), over
