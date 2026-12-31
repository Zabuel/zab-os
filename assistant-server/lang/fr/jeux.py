import random
import re

ABOUT = 'Jeux : chifoumi, devine le nombre, boule magique, dé.'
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


def choice(text):
    """pierre, feuille ou ciseaux : le coup entendu, ou None."""
    return 'pierre' if 'pierre' in text else 'feuille' if re.search('feuille|papier', text) else \
        'ciseaux' if 'ciseau' in text else None


# Comment se dit chaque coup
CHOICES = {'pierre': 'pierre', 'feuille': 'feuille', 'ciseaux': 'ciseaux'}
RPS = re.compile(r'chifoumi|chi[- ]fou[- ]mi|pierres?\W+(papiers?|feuilles?)\W+(et )?ciseaux?', re.I)
GUESS = re.compile(r'devine[rz]? (le|un) (nombre|chiffre)|jeu du nombre', re.I)
COIN = re.compile(r'pile ou face', re.I)
DIE = re.compile(r'\b(lance[rz]?|jette[rz]?|tire[rz]?)\b.{0,12}\b(un dé|un de|un des|le dé|les dés)\b', re.I)
MAGIC = re.compile(r'boule magique|\best[- ]ce que (je|j\'|on) (devrais|devrait|dois|doit|vais|va)\b', re.I)
BARE_MAGIC = re.compile(r'boule magique\W*$', re.I)
QUIT = re.compile(r'\b(stop|arrête|abandonne|fin du jeu|j\'en ai assez)\b', re.I)
SIDES = ['Pile', 'Face']
HINTS = {'chifoumi': 'pierre feuille ciseaux', 'nombre': 'un nombre'}
GO_RPS = 'Allez ! Pierre, feuille ou ciseaux ? À toi !'
GO_GUESS = "J'ai choisi un nombre entre 1 et 100. Devine !"
ASK_MAGIC = 'Pose ta question à la boule magique, commence par « est-ce que je devrais ».'
NOT_A_NUMBER = 'Je n\'ai pas compris. Dis-moi un nombre.'


def tie(mine):
    return f'Moi aussi, {mine} ! Égalité.'


def i_win(mine):
    return f'{mine.capitalize()} ! J\'ai gagné, bien fait !'


def you_win(mine):
    return f'{mine.capitalize()}... Tu as gagné. Je boude.'


def coin(side):
    return f'Et c\'est... {side} !'


def die(value):
    return f'Le dé roule... et c\'est un {value} !'


def stopped(secret):
    """« secret » : le nombre à deviner, ou None pour un autre jeu."""
    hint = f' Le nombre était {secret}.' if secret is not None else ''
    return f'D\'accord, on arrête.{hint}'


def found(guess, tries):
    return f'Bravo ! C\'était bien {guess}, trouvé en {tries} essai{"s" if tries > 1 else ""} !'


def miss(guess, bigger, hint):
    return f'{guess} ? C\'est plus {"grand" if bigger else "petit"}.{hint}'


BURNING = [' Tu brûles !', ' Oh, tu brûles !']
WARMER = [' Tu chauffes !', ' Ça se réchauffe !']
COLDER = [' Tu refroidis !', ' Brr, tu t\'éloignes !']
SAME_DISTANCE = ' Toujours à la même distance !'
