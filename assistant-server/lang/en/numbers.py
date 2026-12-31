"""Les nombres en toutes lettres, partagés par plusieurs modules."""
import re

UNITS = ['zero', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve',
         'thirteen', 'fourteen', 'fifteen', 'sixteen', 'seventeen', 'eighteen', 'nineteen']
TENS = {20: 'twenty', 30: 'thirty', 40: 'forty', 50: 'fifty', 60: 'sixty', 70: 'seventy', 80: 'eighty', 90: 'ninety'}
ORDINALS = ['first', 'second', 'third', 'fourth', 'fifth', 'sixth', 'seventh', 'eighth', 'ninth', 'tenth', 'eleventh',
            'twelfth', 'thirteenth', 'fourteenth', 'fifteenth', 'sixteenth', 'seventeenth', 'eighteenth', 'nineteenth',
            'twentieth']


def spelled(n):
    if n < 20:
        return UNITS[n]
    if n == 100:
        return 'one hundred'
    return TENS[n - n % 10] + (f' {UNITS[n % 10]}' if n % 10 else '')


def ordinal(n):
    """« 3 » -> « 3rd »."""
    return f"{n}{'th' if 10 < n % 100 < 14 else {1: 'st', 2: 'nd', 3: 'rd'}.get(n % 10, 'th')}"


def ordinal_word(n):
    if n <= 20:
        return ORDINALS[n - 1]
    if n == 30:
        return 'thirtieth'
    return f'{TENS[n - n % 10]} {ORDINALS[n % 10 - 1]}'


NAMES = {spelled(n): n for n in range(101)} | {'a hundred': 100}


def number(text):
    """Le nombre (0 à 100) dit dans la phrase, ou None."""
    digits = re.search(r'\b\d{1,3}\b', text)
    if digits:
        return int(digits[0])
    words = ' ' + re.sub(r'\W+', ' ', text.lower()) + ' '
    for name in sorted(NAMES, key=len, reverse=True):  # « twenty one » avant « one »
        if f' {name} ' in words:
            return NAMES[name]


def to_digits(text, before):
    """Écrit en chiffres les nombres suivis de « before » : « twenty minutes » -> « 20 minutes »."""
    names = '|'.join(name.replace(' ', '[- ]') for name in sorted(NAMES, key=len, reverse=True) if name != 'zero')
    return re.sub(rf'\b({names})\b(?=[- ](?:{before})\b)', lambda m: str(NAMES[m[1].lower().replace('-', ' ')]),
                  text, flags=re.I)
