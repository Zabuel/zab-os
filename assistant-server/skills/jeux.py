"""Pierre feuille ciseaux, devine le nombre, boule magique, dé et pile ou face."""
import random
import time

import lang

from . import Result

PATIENCE = 120  # secondes avant qu'une partie soit oubliée
game, secret, tries, seen, gap = '', 0, 0, 0.0, None

# Les coups du chifoumi (noms internes ; comment ils se disent : lang/)
BEATS = {'pierre': 'ciseaux', 'feuille': 'pierre', 'ciseaux': 'feuille'}


def keep(name):
    global game, seen
    game, seen = name, time.time()


def throw(mine, yours):
    words = lang.of(__name__)
    keep('')
    said = words.CHOICES[mine]
    if mine == yours:
        return Result(words.tie(said), 'surprise', play='suspense|surprise')
    if BEATS[mine] == yours:
        return Result(words.i_win(said), 'joie', play='suspense|rire')
    return Result(words.you_win(said), 'triste', play='suspense|fache')


def playing():
    return bool(game) and time.time() - seen <= PATIENCE


def expects(question):
    """Une réponse courte à la partie en cours est acceptée même sans « Pixel »."""
    words = lang.of(__name__)
    if not playing() or lang.word_count(question) > 5:
        return False
    return (words.number(question) if game == 'nombre' else words.choice(question.lower())) is not None


def hint():
    """Les mots attendus, pour aider la transcription d'une réponse d'un seul mot."""
    return lang.of(__name__).HINTS[game] if playing() else None


def warmth(distance):
    """Chaud ou froid, par rapport à la proposition précédente."""
    words = lang.of(__name__)
    if distance <= 3:
        return random.choice(words.BURNING)
    if gap is None:
        return ''
    if distance < gap:
        return random.choice(words.WARMER)
    if distance > gap:
        return random.choice(words.COLDER)
    return words.SAME_DISTANCE


def handle(question, state):
    global secret, tries, gap
    words = lang.of(__name__)
    text = question.lower().replace('’', "'")
    if words.RPS.search(text):
        keep('chifoumi')
        return Result(words.GO_RPS, 'joie', follow=True)
    if words.GUESS.search(text):
        keep('nombre')
        secret, tries, gap = random.randint(1, 100), 0, None
        return Result(words.GO_GUESS, 'joie', follow=True)
    if words.COIN.search(text):
        side = random.choice(words.SIDES)
        return Result(words.coin(side), 'surprise', play='suspense|joie')
    if words.DIE.search(text):
        return Result(words.die(random.randint(1, 6)), 'surprise', play='suspense|joie')
    if words.MAGIC.search(text):
        if words.BARE_MAGIC.search(text):
            return Result(words.ASK_MAGIC, 'joie', follow=True)
        return Result(random.choice(words.BALL), 'surprise', play='suspense|clin')


def answer(question, state):
    global tries, gap
    words = lang.of(__name__)
    if not playing():
        return None
    text = question.lower()
    if words.QUIT.search(text):
        reply = words.stopped(secret if game == 'nombre' else None)
        keep('')
        return Result(reply, 'neutre')
    if game == 'chifoumi':
        yours = words.choice(text)
        return yours and throw(random.choice(list(BEATS)), yours)
    guess = words.number(text)
    if guess is None:
        if lang.word_count(text) > 4:  # une vraie question : le modèle répond
            return None
        keep('nombre')
        return Result(words.NOT_A_NUMBER, 'pensif', follow=True)
    tries += 1
    if guess == secret:
        keep('')
        return Result(words.found(guess, tries), 'joie', play='grimace')
    keep('nombre')
    distance = abs(secret - guess)
    said, gap = warmth(distance), distance
    return Result(words.miss(guess, secret > guess, said), 'neutre', follow=True)
