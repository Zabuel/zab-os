import re

ABOUT = 'Cálculos y conversiones: el 15 por ciento de 80.'
NUMBER = r'\d+(?:\.\d+)?'
OPERATORS = {'+': '+', 'más': '+', 'mas': '+', '-': '-', 'menos': '-', 'x': '*', '×': '*', '*': '*', 'por': '*',
             'multiplicado por': '*', '/': '/', '÷': '/', 'entre': '/', 'dividido por': '/', 'dividido entre': '/'}
OPERATOR = r'(?:multiplicado por|dividido por|dividido entre|m[aá]s|menos|entre|por(?! ?ciento)|[-+x×*/÷])'
SUM = re.compile(rf"^\W*(?:(?:vale|oye|pixel)\W+)*(?:(?:cu[aá]nto (?:es|son)|calcula|cu[aá]nto da)\W+)?"
                 rf"({NUMBER}(?:\s*{OPERATOR}\s*{NUMBER})+)\s*(?:igual|=)?\W*$")
PERCENT = re.compile(rf"({NUMBER})\s*(?:%|por ?ciento)\s*de\s*({NUMBER})")
UNITS = {r'kil[oó]metros?|km': ('length', 1000, 'kilómetros'), r'metros?': ('length', 1, 'metros'),
         r'cent[ií]metros?|cm': ('length', 0.01, 'centímetros'), r'millas?': ('length', 1609.344, 'millas'),
         r'pies?': ('length', 0.3048, 'pies'), r'pulgadas?': ('length', 0.0254, 'pulgadas'),
         r'kilos?|kilogramos?|kg': ('mass', 1, 'kilos'), r'gramos?': ('mass', 0.001, 'gramos'),
         r'libras?': ('mass', 0.45359237, 'libras'), r'onzas?': ('mass', 0.0283495, 'onzas'),
         r'litros?': ('volume', 1, 'litros'), r'centilitros?|cl': ('volume', 0.01, 'centilitros'),
         r'mililitros?|ml': ('volume', 0.001, 'mililitros'), r'galones|gal[oó]n': ('volume', 3.785411784, 'galones'),
         r'(?:grados? )?(?:celsius|cent[ií]grados)': ('heat', 'c', 'grados centígrados'),
         r'(?:grados? )?fahrenheit': ('heat', 'f', 'grados Fahrenheit')}
UNIT = '|'.join(f'(?:{name})' for name in UNITS)
CONVERT = re.compile(rf"({NUMBER})\s*({UNIT})\b\s*(?:en|a|son cu[aá]nt[oa]s)\s*({UNIT})\b")
REVERSED = re.compile(rf"cu[aá]nt[oa]s ({UNIT})\b\s*(?:son|hay en|en)\s*({NUMBER})\s*({UNIT})\b")


def normalize(question):
    """La coma separa los decimales, el punto los millares."""
    text = question.lower().replace('’', "'")
    text = re.sub(r'(?<=\d)[.\s\u202f](?=\d{3}\b)', '', text)
    return re.sub(r'(?<=\d)\s*(?:,|coma)\s*(?=\d)', '.', text)


def number(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return ('menos ' + text[1:] if text.startswith('-') else text).replace('.', ',')


def equals(value):
    return f'Son {value}.'


def converted(value, name):
    return f'Son unos {value} {name}.'


INCOMPARABLE = 'Esas dos unidades no se pueden comparar.'
BY_ZERO = '¡No se puede dividir entre cero!'
