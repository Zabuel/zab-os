import re

from .numbers import number  # noqa: F401  (liest die Skill)

ABOUT = 'Spiele: Schere Stein Papier, Zahlenraten, magische Kugel, Würfel.'
BALL = ['Die Sterne sind sich einig: ja, tausendmal ja!', 'Hm... ich sehe... ich sehe... auf gar keinen Fall.',
        'Der Nebel lichtet sich... nur zu!', 'Meine Kugel sagt nein, und sie hat schlechte Laune.', 'Es steht in den Sternen: ja.',
        'Ganz schlechte Idee, glaub meiner Weisheit.', 'Die Antwort ist verschwommen... frag nach dem Kaffee noch mal.',
        'Ohne jeden Zweifel. Los!', 'Die Geister zögern... aber eher ja.', 'Oje, bloß nicht!']


def choice(text):
    return 'pierre' if re.search(r'\bstein\b', text) else 'feuille' if re.search(r'\bpapier\b', text) else \
        'ciseaux' if 'schere' in text else None


CHOICES = {'pierre': 'Stein', 'feuille': 'Papier', 'ciseaux': 'Schere'}
RPS = re.compile(r"\bschere\W*(?:und )?stein\W*(?:und )?papier\b|\bschnick schnack schnuck\b", re.I)
GUESS = re.compile(r"\bzahlenraten\b|\brate (?:die|eine) zahl\b|\bzahl (?:er)?raten\b", re.I)
COIN = re.compile(r"\bkopf oder zahl\b|\bwirf eine münze\b|\bmünzwurf\b", re.I)
DIE = re.compile(r"\b(?:würfle|würfel mal|würfeln)\b|\bwirf\b.{0,12}\bwürfel\b", re.I)
MAGIC = re.compile(r"\bmagische[n]? kugel\b|^\W*(?:(?:ok|okay|hey|pixel)\W+)*(?:soll(?:te)?(?:n)? (?:ich|wir))\b", re.I)
BARE_MAGIC = re.compile(r"\bmagische[n]? kugel\W*$", re.I)
QUIT = re.compile(r"\b(stopp?|aufhören|hör auf|ich gebe auf|spiel beenden|genug)\b", re.I)
SIDES = ['Kopf', 'Zahl']
HINTS = {'chifoumi': 'Schere Stein Papier', 'nombre': 'eine Zahl'}
GO_RPS = 'Los! Schere, Stein oder Papier? Du bist dran!'
GO_GUESS = 'Ich habe mir eine Zahl zwischen 1 und 100 ausgedacht. Rate!'
ASK_MAGIC = 'Stell der magischen Kugel deine Frage und beginne mit »soll ich«.'
NOT_A_NUMBER = 'Das habe ich nicht verstanden. Sag mir eine Zahl.'


def tie(mine):
    return f'Ich auch, {mine}! Unentschieden.'


def i_win(mine):
    return f'{mine}! Ich habe gewonnen, ätsch!'


def you_win(mine):
    return f'{mine}... Du hast gewonnen. Ich schmolle.'


def coin(side):
    return f'Und es ist... {side}!'


def die(value):
    return f'Der Würfel rollt... und es ist eine {value}!'


def stopped(secret):
    hint = f' Die Zahl war {secret}.' if secret is not None else ''
    return f'Okay, wir hören auf.{hint}'


def found(guess, tries):
    return f'Bravo! Es war die {guess}, gefunden in {tries} {"Versuchen" if tries > 1 else "Versuch"}!'


def miss(guess, bigger, hint):
    return f'{guess}? Sie ist {"größer" if bigger else "kleiner"}.{hint}'


BURNING = [' Ganz heiß!', ' Oh, du verbrennst dich!']
WARMER = [' Wärmer!', ' Es wird warm!']
COLDER = [' Kälter!', ' Brr, du entfernst dich!']
SAME_DISTANCE = ' Immer noch gleich weit weg!'
