import re

ABOUT = 'Lista de la compra: añade leche a la lista.'
LIST = r"(?:la |mi )?lista\b(?: de (?:la )?compra)?"
ADD = re.compile(r"\b(?:añade|añadir|agrega|pon|apunta|anota|mete)\b\s+(.+?)\s+(?:a|en)\s+" + LIST, re.I)
REMOVE = re.compile(r"\b(?:quita|borra|elimina|tacha|saca)\b\s+(.+?)\s+de\s+" + LIST, re.I)
CLEAR = re.compile(r"\b(?:vac[ií]a|borra|limpia)\b (?:toda )?(?:la |mi )?lista\b", re.I)
READ = re.compile(r"\b(?:qu[eé] (?:hay|tengo)|l[eé]e(?:me)?|dime|mu[eé]strame|ens[eé][ñn]ame)\b.{0,30}\b(?:la |mi )lista\b", re.I)
ARTICLE = re.compile(r"^(?:(?:un poco de|unos|unas|un|una|el|la|los|las|de) )+", re.I)
SPLIT = re.compile(r",\s*(?:y )?| y | e | luego ", re.I)
UNREADABLE = 'No consigo leer tu lista: quizá es demasiado larga.'
NOT_FOUND = 'No encuentro eso en la lista.'
REMOVED, CLEARED, EMPTY = 'Tachado.', 'La lista está vacía.', 'Tu lista de la compra está vacía.'


def added(items):
    return f"Añadido: {', '.join(items)}."


def listed(lines):
    return 'En tu lista: ' + ', '.join(lines) + '.'
