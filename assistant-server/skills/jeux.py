"""Pierre feuille ciseaux, devine le nombre, boule magique, dé et pile ou face."""
import random
import re
import time

from . import Result

ABOUT = 'Jeux : chifoumi, devine le nombre, boule magique, dé.'
PATIENCE = 120  # secondes avant qu'une partie soit oubliée
game, secret, tries, seen, gap = '', 0, 0, 0.0, None

BEATS = {'pierre': 'ciseaux', 'feuille': 'pierre', 'ciseaux': 'feuille'}
BALL = ["Les astres sont formels : oui, mille fois oui !", "Hmm... je vois... je vois... absolument pas.",
        "Les brumes se dissipent... fonce !", "Ma boule dit non, et elle a mauvais caractère.",
        "C'est écrit dans les étoiles : oui.", "Très mauvaise idée, crois-en ma sagesse.",
        "La réponse est floue... redemande après le goûter.", "Sans le moindre doute. Vas-y !",
        "Les esprits hésitent... mais plutôt oui.", "Oh là là, surtout pas !"]
UNITS = ['zéro', 'un', 'deux', 'trois', 'quatre', 'cinq', 'six', 'sept', 'huit', 'neuf', 'dix', 'onze', 'douze',
         'treize', 'quatorze', 'quinze', 'seize', 'dix sept', 'dix huit', 'dix neuf']
TENS = {20: 'vingt', 30: 'trente', 40: 'quarante', 50: 'cinquante', 60: 'soixante', 80: 'quatre vingt'}


def spelled(n):
    if n < 20:
        return UNITS[n]
    if n == 100:
        return 'cent'
    base = 60 if 60 <= n < 80 else 80 if n >= 80 else n // 10 * 10
    rest = n - base
    link = ' et ' if rest in (1, 11) and base < 80 else ' '
    return TENS[base] + (link + UNITS[rest] if rest else '')


NAMES = {spelled(n): n for n in range(101)} | {'quatre vingts': 80, 'une': 1}


def number(text):
    digits = re.search(r'\b\d{1,3}\b', text)
    if digits:
        return int(digits[0])
    words = ' ' + re.sub(r'\W+', ' ', text.lower()) + ' '
    for name in sorted(NAMES, key=len, reverse=True):  # « vingt et un » avant « un »
        if f' {name} ' in words:
            return NAMES[name]


def keep(name):
    global game, seen
    game, seen = name, time.time()


def throw(mine, yours):
    keep('')
    if mine == yours:
        return Result(f'Moi aussi, {mine} ! Égalité.', 'surprise', play='suspense|surprise')
    if BEATS[mine] == yours:
        return Result(f'{mine.capitalize()} ! J\'ai gagné, bien fait !', 'joie', play='suspense|rire')
    return Result(f'{mine.capitalize()}... Tu as gagné. Je boude.', 'triste', play='suspense|fache')


def choice(text):
    return 'pierre' if 'pierre' in text else 'feuille' if re.search('feuille|papier', text) else \
        'ciseaux' if 'ciseau' in text else None


def playing():
    return bool(game) and time.time() - seen <= PATIENCE


def expects(question):
    """Une réponse courte à la partie en cours est acceptée même sans « Hey Pixel »."""
    if not playing() or len(question.split()) > 5:
        return False
    return (number(question) if game == 'nombre' else choice(question.lower())) is not None


def hint():
    """Les mots attendus, pour aider la transcription d'une réponse d'un seul mot."""
    if not playing():
        return None
    if game == 'chifoumi':
        return 'pierre feuille ciseaux'
    return 'un nombre'


def warmth(distance):
    """Chaud ou froid, par rapport à la proposition précédente."""
    if distance <= 3:
        return random.choice([' Tu brûles !', ' Oh, tu brûles !'])
    if gap is None:
        return ''
    if distance < gap:
        return random.choice([' Tu chauffes !', ' Ça se réchauffe !'])
    if distance > gap:
        return random.choice([' Tu refroidis !', ' Brr, tu t\'éloignes !'])
    return ' Toujours à la même distance !'


def handle(question, state):
    global secret, tries, gap
    text = question.lower().replace('’', "'")
    if re.search(r'chifoumi|chi[- ]fou[- ]mi|pierres?\W+(papiers?|feuilles?)\W+(et )?ciseaux?', text):
        keep('chifoumi')
        return Result('Allez ! Pierre, feuille ou ciseaux ? À toi !', 'joie', follow=True)
    if re.search(r'devine[rz]? (le|un) (nombre|chiffre)|jeu du nombre', text):
        keep('nombre')
        secret, tries, gap = random.randint(1, 100), 0, None
        return Result("J'ai choisi un nombre entre 1 et 100. Devine !", 'joie', follow=True)
    if re.search(r'pile ou face', text):
        side = random.choice(['Pile', 'Face'])
        return Result(f'Et c\'est... {side} !', 'surprise', play='suspense|joie')
    if re.search(r'\b(lance[rz]?|jette[rz]?|tire[rz]?)\b.{0,12}\b(un dé|un de|un des|le dé|les dés)\b', text):
        return Result(f'Le dé roule... et c\'est un {random.randint(1, 6)} !', 'surprise', play='suspense|joie')
    if re.search(r'boule magique|\best[- ]ce que (je|j\'|on) (devrais|devrait|dois|doit|vais|va)\b', text):
        if re.search(r'boule magique\W*$', text):
            return Result('Pose ta question à la boule magique, commence par « est-ce que je devrais ».', 'joie',
                          follow=True)
        return Result(random.choice(BALL), 'surprise', play='suspense|clin')


def answer(question, state):
    global tries, gap
    if not playing():
        return None
    text = question.lower()
    if re.search(r'\b(stop|arrête|abandonne|fin du jeu|j\'en ai assez)\b', text):
        hint = f' Le nombre était {secret}.' if game == 'nombre' else ''
        keep('')
        return Result(f'D\'accord, on arrête.{hint}', 'neutre')
    if game == 'chifoumi':
        yours = choice(text)
        return yours and throw(random.choice(list(BEATS)), yours)
    guess = number(text)
    if guess is None:
        if len(text.split()) > 4:  # une vraie question : le modèle répond
            return None
        keep('nombre')
        return Result('Je n\'ai pas compris. Dis-moi un nombre.', 'pensif', follow=True)
    tries += 1
    if guess == secret:
        keep('')
        return Result(f'Bravo ! C\'était bien {guess}, trouvé en {tries} essai{"s" if tries > 1 else ""} !', 'joie',
                      play='grimace')
    keep('nombre')
    distance = abs(secret - guess)
    hint, gap = warmth(distance), distance
    return Result(f'{guess} ? C\'est plus {"grand" if secret > guess else "petit"}.{hint}', 'neutre', follow=True)
