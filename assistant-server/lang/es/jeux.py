import re

from .numbers import number  # noqa: F401  (lo lee la skill)

ABOUT = 'Juegos: piedra papel o tijera, adivina el número, bola mágica, dado.'
BALL = ['Los astros lo tienen claro: ¡sí, mil veces sí!', 'Mmm... veo... veo... rotundamente no.',
        'La niebla se disipa... ¡adelante!', 'Mi bola dice que no, y tiene muy mal genio.', 'Está escrito en las estrellas: sí.',
        'Muy mala idea, hazle caso a mi sabiduría.', 'La respuesta está borrosa... pregunta después de merendar.',
        'Sin la menor duda. ¡Venga!', 'Los espíritus dudan... pero más bien sí.', '¡Uy, eso sí que no!']


def choice(text):
    return 'pierre' if re.search(r'\bpiedra\b', text) else 'feuille' if re.search(r'\bpapel\b', text) else \
        'ciseaux' if 'tijera' in text else None


CHOICES = {'pierre': 'piedra', 'feuille': 'papel', 'ciseaux': 'tijera'}
RPS = re.compile(r"\bpiedra\W+papel\W+(?:o |y )?tijeras?\b", re.I)
GUESS = re.compile(r"\badivina(?:r)? (?:el|un) n[uú]mero\b|\bjuego del n[uú]mero\b", re.I)
COIN = re.compile(r"\bcara o (?:cruz|sello)\b|\blanza una moneda\b", re.I)
DIE = re.compile(r"\b(?:tira|lanza|echa)\b.{0,12}\b(?:un dado|el dado|los dados)\b", re.I)
MAGIC = re.compile(r"\bbola m[aá]gica\b|^\W*(?:(?:vale|oye|pixel)\W+)*(?:deber[ií]a(?:mos)?)\b", re.I)
BARE_MAGIC = re.compile(r"\bbola m[aá]gica\W*$", re.I)
QUIT = re.compile(r"\b(stop|d[eé]jalo|me rindo|fin del juego|basta)\b|^\W*para\b", re.I)
SIDES = ['Cara', 'Cruz']
HINTS = {'chifoumi': 'piedra papel tijera', 'nombre': 'un número'}
GO_RPS = '¡Vamos! ¿Piedra, papel o tijera? ¡Te toca!'
GO_GUESS = 'He pensado un número entre 1 y 100. ¡Adivina!'
ASK_MAGIC = 'Hazle tu pregunta a la bola mágica, empezando por «debería».'
NOT_A_NUMBER = 'No lo he entendido. Dime un número.'


def tie(mine):
    return f'¡Yo también, {mine}! Empate.'


def i_win(mine):
    return f'¡{mine.capitalize()}! ¡He ganado, toma ya!'


def you_win(mine):
    return f'{mine.capitalize()}... Has ganado. Me enfurruño.'


def coin(side):
    return f'Y ha salido... ¡{side.lower()}!'


def die(value):
    return f'El dado rueda... ¡y es un {value}!'


def stopped(secret):
    hint = f' El número era {secret}.' if secret is not None else ''
    return f'Vale, lo dejamos.{hint}'


def found(guess, tries):
    return f'¡Muy bien! Era el {guess}, acertado en {tries} intento{"s" if tries > 1 else ""}.'


def miss(guess, bigger, hint):
    return f'¿{guess}? Es {"más alto" if bigger else "más bajo"}.{hint}'


BURNING = [' ¡Te quemas!', ' ¡Uy, que te quemas!']
WARMER = [' ¡Caliente!', ' ¡Más caliente!']
COLDER = [' ¡Frío!', ' Brr, te alejas.']
SAME_DISTANCE = ' ¡Sigues a la misma distancia!'
