"""Zahlen in Worten."""
import re

UNITS = ['null', 'eins', 'zwei', 'drei', 'vier', 'fünf', 'sechs', 'sieben', 'acht', 'neun', 'zehn', 'elf', 'zwölf',
         'dreizehn', 'vierzehn', 'fünfzehn', 'sechzehn', 'siebzehn', 'achtzehn', 'neunzehn']
TENS = {20: 'zwanzig', 30: 'dreißig', 40: 'vierzig', 50: 'fünfzig', 60: 'sechzig', 70: 'siebzig', 80: 'achtzig', 90: 'neunzig'}


def spelled(n):
    if n < 20:
        return UNITS[n]
    if n == 100:
        return 'hundert'
    unit = n % 10
    return ('ein' if unit == 1 else UNITS[unit]) + 'und' + TENS[n - unit] if unit else TENS[n]


NAMES = {spelled(n): n for n in range(101)} | {'ein': 1, 'eine': 1, 'einer': 1, 'einem': 1, 'einen': 1, 'zwo': 2,
                                              'einhundert': 100}
ARTICLES = ('ein', 'eine', 'einer', 'einem', 'einen')


def number(text):
    digits = re.search(r'\b\d{1,3}\b', text)
    if digits:
        return int(digits[0])
    for word in re.findall(r'\w+', text.lower()):
        if word in NAMES and word not in ARTICLES:
            return NAMES[word]


def to_digits(text, before):
    """« zwanzig Minuten » -> « 20 Minuten »."""
    names = '|'.join(sorted((n for n in NAMES if n != 'null'), key=len, reverse=True))
    return re.sub(rf'\b({names})\b(?=\s+(?:{before})\b)', lambda m: str(NAMES[m[1].lower()]), text, flags=re.I)
