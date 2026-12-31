import re

ABOUT = 'Notas: anota que la reunión es el jueves.'
ASKS = re.compile(r"^\W*(?:(?:vale|oye|pixel|puedes|por favor)\W+)*(?:toma(?: una)? nota|haz una nota|añade una nota|"
                  r"an[oó]ta(?:lo)?|apunta)\b(?:\s+(?:que|de que|esto|de))?[\s,:.]*(.+)$", re.I)
READ = re.compile(r"\b(?:l[eé]e(?:me)?|dime|mu[eé]strame)\s+(?:mis|las) (?:[uú]ltimas )?notas\b", re.I)
NONE = 'No tienes ninguna nota.'
HERE, SAVED = 'Aquí tienes tus notas.', 'Anotado.'
MONTHS = ['enero', 'febrero', 'marzo', 'abril', 'mayo', 'junio', 'julio', 'agosto', 'septiembre', 'octubre', 'noviembre',
          'diciembre']


def dated(line):
    found = re.match(r'(\d\d)/(\d\d) \d\d:\d\d : (.*)', line)
    if not found or not 1 <= int(found[2]) <= 12:
        return line
    return f'El {int(found[1])} de {MONTHS[int(found[2]) - 1]}, {found[3]}'


def latest(lines):
    return 'Estas son tus últimas notas. ' + ' '.join(lines)
