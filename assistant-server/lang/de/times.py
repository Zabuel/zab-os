"""Uhrzeiten auf Deutsch. « halb acht » ist 7:30."""
import re

from .numbers import ARTICLES, NAMES

CLOCK = (r"(?:\b(?:um|auf|für)\s+|(?<![\d:.])(?=\d{1,2}\s*uhr\b))"
         r"(?:(?P<offset>\d{1,2})\s+(?P<dir>nach|vor)\s+)?(?:(?P<part>halb|viertel nach|viertel vor|dreiviertel)\s+)?"
         r"(?P<hour>mittag|mitternacht|\d{1,2})(?![\d/])"
         r"(?!\.\s*(?:\d|januar|februar|märz|april|mai|juni|juli|august|september|oktober|november|dezember))"
         r"(?:[:.](?P<minutes>[0-5]\d))?"
         r"(?!\s*(?:minuten?|stunden?|sekunden?|tagen?|prozent)\b)(?:\s*uhr\b(?:\s+(?P<after>[0-5]\d)\b)?)?"
         r"(?P<tail>\s+(?:morgens|früh|vormittags|mittags|nachmittags|abends|nachts))?")
HOURS = '|'.join(sorted((n for n, v in NAMES.items() if 1 <= v <= 24 and n not in ARTICLES), key=len, reverse=True))  # « für ein Tag »


def digits(text):
    """« um halb acht » -> « um halb 8 », « um zehn nach acht » -> « um 10 nach 8 »."""
    text = re.sub(r"\b((?:um|auf|für) )(fünf|zehn|zwanzig|fünfundzwanzig)(?= (?:nach|vor) )",
                  lambda m: f'{m[1]}{NAMES[m[2].lower()]}', text, flags=re.I)
    names = '|'.join(sorted((n for n, v in NAMES.items() if 1 <= v <= 24 and n != 'eine'), key=len, reverse=True))
    text = re.sub(rf"\b({names})(?= uhr\b)", lambda m: str(NAMES[m[1].lower()]), text, flags=re.I)
    text = re.sub(rf"\b((?:um|auf|für) (?:\d+ (?:nach|vor) )?(?:(?:halb|viertel nach|viertel vor|dreiviertel) )?)({HOURS})\b"
                  r"(?!\s+(?:minuten?|stunden?|sekunden?|tagen?)\b)", lambda m: f'{m[1]}{NAMES[m[2].lower()]}', text, flags=re.I)
    return re.sub(r"\b(uhr) (fünfzehn|dreißig|fünfundvierzig)\b", lambda m: f'{m[1]} {NAMES[m[2].lower()]}', text, flags=re.I)


def read(found, sentence=''):
    """(Stunden, Minuten, genau) auf 24 Stunden, oder None."""
    text = found['hour'].lower()
    exact = True
    part = (found['part'] or '').lower()
    if not text.isdigit():
        hour, minutes = (0 if text == 'mitternacht' else 12), 0
    else:
        hour, minutes = int(text), int(found['minutes'] or found['after'] or 0)
    if part in ('halb', 'viertel vor', 'dreiviertel'):
        hour, minutes = 12 if hour == 1 else (hour - 1) % 24, 30 if part == 'halb' else 45  # « halb eins » : 12:30
    elif part:
        minutes = 15
    if found['offset']:
        total = hour * 60 + minutes + int(found['offset']) * (1 if found['dir'].lower() == 'nach' else -1)
        hour, minutes = divmod(total % 1440, 60)
    if text.isdigit():
        tail = (found['tail'] or '').lower()
        night = ('nachts' in tail or re.search(r'\bheute nacht\b', sentence, re.I)) and (hour == 12 or hour < 6)
        noon = 'mittags' in tail and 'nach' not in tail and hour < 5
        later = not night and (noon or re.search('abends|nachmittags|nachts', tail)
                               or re.search(r'\bheute (?:abend|nacht)\b', sentence, re.I))
        early = re.search('morgens|früh|vormittags', tail) or re.search(r'\b(?:heute|morgen) (?:früh|vormittag)\b', sentence, re.I)
        exact = bool(later or early or night) or not 1 <= hour <= 11
        if night and hour == 12:
            hour = 0
        elif later and hour < 12:
            hour += 12
    return (hour, minutes, exact) if hour < 24 else None


def spell(hour, minutes):
    return f'{hour} Uhr' + (f' {minutes}' if minutes else '')


def at(hour, minutes):
    return f'um {spell(hour, minutes)}'
