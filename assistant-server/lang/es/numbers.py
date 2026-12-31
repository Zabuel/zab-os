"""Los números en letras."""
import re

UNITS = ['cero', 'uno', 'dos', 'tres', 'cuatro', 'cinco', 'seis', 'siete', 'ocho', 'nueve', 'diez', 'once', 'doce',
         'trece', 'catorce', 'quince', 'dieciséis', 'diecisiete', 'dieciocho', 'diecinueve', 'veinte', 'veintiuno',
         'veintidós', 'veintitrés', 'veinticuatro', 'veinticinco', 'veintiséis', 'veintisiete', 'veintiocho', 'veintinueve']
TENS = {30: 'treinta', 40: 'cuarenta', 50: 'cincuenta', 60: 'sesenta', 70: 'setenta', 80: 'ochenta', 90: 'noventa'}


def spelled(n):
    if n < 30:
        return UNITS[n]
    if n == 100:
        return 'cien'
    return TENS[n - n % 10] + (f' y {UNITS[n % 10]}' if n % 10 else '')


NAMES = {spelled(n): n for n in range(101)} | {'un': 1, 'una': 1, 'veintiún': 21}


def number(text):
    digits = re.search(r'\b\d{1,3}\b', text)
    if digits:
        return int(digits[0])
    words = ' ' + re.sub(r'\W+', ' ', text.lower()) + ' '
    for name in sorted(NAMES, key=len, reverse=True):
        if f' {name} ' in words and name not in ('un', 'una'):
            return NAMES[name]


def to_digits(text, before):
    """« veinte minutos » -> « 20 minutos »."""
    names = '|'.join(sorted((n for n in NAMES if n != 'cero'), key=len, reverse=True))
    return re.sub(rf'\b({names})\b(?=\s+(?:{before})\b)', lambda m: str(NAMES[m[1].lower()]), text, flags=re.I)
