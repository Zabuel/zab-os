"""Las horas dichas en español."""
import re

from .numbers import NAMES, to_digits

CLOCK = (r"(?:\b(?:a|para)\s+(?:las?\s+)?)(?P<hour>mediod[ií]a|medianoche|\d{1,2})(?![\d/])(?:[:.h](?P<minutes>[0-5]\d))?"
         r"(?!\s*(?:minutos?|horas?|segundos?|d[ií]as?)\b)(?:\s+horas?\b)?"
         r"(?P<part>\s+y\s+media|\s+y\s+cuarto|\s+menos\s+cuarto|\s+(?:y|menos)\s+[1-5]?\d\b(?!\s*(?:minutos|horas?)\b))?"
         r"(?:\s*(?P<half>[ap]\.?\s?m\b\.?))?(?P<tail>\s+de\s+la\s+(?:mañana|tarde|noche|madrugada))?")
HOURS = '|'.join(sorted((name for name, value in NAMES.items() if 1 <= value <= 24), key=len, reverse=True))


def digits(text):
    """« a las siete y media » -> « a las 7 y media »."""
    text = to_digits(text, r"de la (?:mañana|tarde|noche)")
    text = re.sub(rf"\b((?:a|para) las? )({HOURS})\b", lambda m: f'{m[1]}{NAMES[m[2].lower()]}', text, flags=re.I)
    minutes = '|'.join(sorted((n for n, v in NAMES.items() if 2 <= v <= 59), key=len, reverse=True))
    return re.sub(rf"\b((?:a|para) las? \d{{1,2}} (?:y|menos) )({minutes})\b", lambda m: f'{m[1]}{NAMES[m[2].lower()]}',
                  text, flags=re.I)


def read(found, sentence=''):
    """(horas, minutos, precisado) sobre 24 horas, o None."""
    text = found['hour'].lower()
    exact = True
    if not text.isdigit():
        hour, minutes = (0 if text == 'medianoche' else 12), 0
    else:
        hour, minutes = int(text), int(found['minutes'] or 0)
        half = (found['half'] or '').lower().replace('.', '').replace(' ', '')
        tail = (found['tail'] or '').lower()
        night = 'noche' in tail and (hour == 12 or hour < 6)  # « las 2 de la noche » : après minuit
        later = not night and (half == 'pm' or re.search('tarde|noche', tail)
                               or re.search(r'\besta (?:tarde|noche)\b', sentence, re.I))
        early = half == 'am' or 'mañana' in tail or 'madrugada' in tail or re.search(r'\bpor la mañana\b', sentence, re.I)
        exact = bool(later or early or night) or not 1 <= hour <= 11
        if later and hour < 12:
            hour += 12
        elif (early or night) and hour == 12:
            hour = 0
    part = (found['part'] or '').lower()
    if 'media' in part:
        minutes = 30
    elif part:
        count = 15 if 'cuarto' in part else int(part.split()[-1])
        hour, minutes = ((hour - 1) % 24, 60 - count) if 'menos' in part else (hour, count)
    return (hour, minutes, exact) if hour < 24 else None


def spell(hour, minutes):
    """« las 7 de la tarde », « la 1:30 de la noche », « mediodía »."""
    if (hour, minutes) in ((12, 0), (0, 0)):
        return 'mediodía' if hour else 'medianoche'
    short = hour % 12 or 12
    part = 'de la madrugada' if 1 <= hour < 6 else 'de la mañana' if 6 <= hour < 12 else 'de la tarde' if 12 <= hour < 21 else 'de la noche'
    return f"{'la' if short == 1 else 'las'} {short}" + (f':{minutes:02d}' if minutes else '') + f' {part}'


def at(hour, minutes):
    return f'a {spell(hour, minutes)}'
