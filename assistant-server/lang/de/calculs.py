import re

ABOUT = 'Rechnen und Umrechnen: 15 Prozent von 80.'
NUMBER = r'\d+(?:\.\d+)?'
OPERATORS = {'+': '+', 'plus': '+', '-': '-', 'minus': '-', 'x': '*', '×': '*', '*': '*', 'mal': '*', 'multipliziert mit': '*',
             '/': '/', '÷': '/', 'durch': '/', 'geteilt durch': '/'}
OPERATOR = r'(?:multipliziert mit|geteilt durch|plus|minus|mal|durch|[-+x×*/÷])'
SUM = re.compile(rf"^\W*(?:(?:ok|okay|hey|pixel)\W+)*(?:(?:was (?:ist|sind|ergibt)|wie ?viel (?:ist|sind|ergibt)|rechne|berechne)\W+)?"
                 rf"({NUMBER}(?:\s*{OPERATOR}\s*{NUMBER})+)\s*(?:gleich|=)?\W*$")
PERCENT = re.compile(rf"({NUMBER})\s*(?:%|prozent)\s*von\s*({NUMBER})")
UNITS = {r'kilometer[n]?|km': ('length', 1000, 'Kilometer'), r'meter[n]?': ('length', 1, 'Meter'),
         r'zentimeter[n]?|cm': ('length', 0.01, 'Zentimeter'), r'meilen?': ('length', 1609.344, 'Meilen'),
         r'fuß': ('length', 0.3048, 'Fuß'), r'zoll': ('length', 0.0254, 'Zoll'),
         r'kilos?|kilogramm|kg': ('mass', 1, 'Kilo'), r'gramm': ('mass', 0.001, 'Gramm'),
         r'pfund': ('mass', 0.5, 'Pfund'), r'unzen?': ('mass', 0.0283495, 'Unzen'),
         r'liter[n]?': ('volume', 1, 'Liter'), r'zentiliter[n]?|cl': ('volume', 0.01, 'Zentiliter'),
         r'milliliter[n]?|ml': ('volume', 0.001, 'Milliliter'), r'gallonen?': ('volume', 3.785411784, 'Gallonen'),
         r'(?:grad )?celsius': ('heat', 'c', 'Grad Celsius'), r'(?:grad )?fahrenheit': ('heat', 'f', 'Grad Fahrenheit')}
UNIT = '|'.join(f'(?:{name})' for name in UNITS)
CONVERT = re.compile(rf"({NUMBER})\s*({UNIT})\b\s*(?:in|sind (?:wie ?viele?|in))\s*({UNIT})\b")
REVERSED = re.compile(rf"wie ?viele? ({UNIT})\b\s*(?:sind|hat|haben|stecken in)\s*({NUMBER})\s*({UNIT})\b")


def normalize(question):
    """Das Komma trennt die Dezimalstellen, der Punkt die Tausender."""
    text = question.lower().replace('’', "'")
    text = re.sub(r'(?<=\d)[.\s\u202f](?=\d{3}\b)', '', text)
    return re.sub(r'(?<=\d)\s*(?:,|komma)\s*(?=\d)', '.', text)


def number(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return ('minus ' + text[1:] if text.startswith('-') else text).replace('.', ',')


def equals(value):
    return f'Das ergibt {value}.'


def converted(value, name):
    return f'Das sind ungefähr {value} {name}.'


INCOMPARABLE = 'Diese beiden Einheiten kann man nicht vergleichen.'
BY_ZERO = 'Durch null kann man nicht teilen!'
