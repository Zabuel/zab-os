"""Les heures dites en anglais, partagées par les rappels, le réveil et le calendrier."""
import re

from .numbers import UNITS, to_digits

# « at 7 », « at 7:30 p.m. », « for half past 6 in the evening », « at noon »
CLOCK = (r"(?:\bat|\bfor)\s+(?P<part>half past |(?:a )?quarter past |(?:a )?quarter to )?"
         r"(?P<hour>noon|midday|midnight|\d{1,2})(?![\d/])(?:[:.h ](?P<minutes>[0-5]\d))?"
         r"(?!\s*(?:minutes?|hours?|seconds?|days?)\b)(?:\s*o'?clock)?"
         r"(?:\s*(?P<half>[ap]\.?\s?m\b\.?))?(?:\s+(?P<tail>in the (?:morning|afternoon|evening)|at night|tonight))?")


HOURS = '|'.join(UNITS[1:13])
MINUTES = {'fifteen': '15', 'thirty': '30', 'forty five': '45'}


def digits(text):
    """« at seven », « half past six », « at eight thirty » -> « at 7 », « half past 6 », « at 8 30 »."""
    text = to_digits(text, r"o'?clock|a\.?m|p\.?m|in the (?:morning|afternoon|evening)")
    text = re.sub(rf"\b(at|for|past|quarter to) ({HOURS})\b(?![- ](?:and a half|hours?|minutes?|seconds?|days?|people)\b)",
                  lambda m: f'{m[1]} {UNITS.index(m[2].lower())}', text, flags=re.I)
    text = re.sub(r"\b(at|for) (1?\d|2[0-3])([0-5]\d)\b(?!:)", r"\1 \2:\3", text, flags=re.I)
    return re.sub(r"\b(\d{1,2}) (fifteen|thirty|forty[- ]five)\b",
                  lambda m: f"{m[1]} {MINUTES[m[2].lower().replace('-', ' ')]}", text, flags=re.I)


def read(found, sentence=''):
    """(heures, minutes, précisé) sur 24 heures, ou None. « précisé » : matin ou soir a été dit, ou l'heure est sur
    24 heures ; sinon c'est à l'appelant de choisir."""
    text = found['hour'].lower()
    exact = True
    if text in ('noon', 'midday', 'midnight'):
        hour, minutes = (0 if text == 'midnight' else 12), 0
    else:
        hour, minutes = int(text), int(found['minutes'] or 0)
        half = (found['half'] or '').lower().replace('.', '').replace(' ', '')
        tail = (found['tail'] or '').lower()
        later = half == 'pm' or re.search('afternoon|evening|night', tail) or re.search(r'\btonight\b', sentence, re.I)
        exact = bool(half or later or 'morning' in tail or re.search(r'\bmorning\b', sentence, re.I)) or not 1 <= hour <= 11
        if later and hour < 12:
            hour += 12
        elif half == 'am' and hour == 12:
            hour = 0
    part = (found['part'] or '').lower()
    if 'half' in part:
        minutes = 30
    elif 'past' in part:
        minutes = 15
    elif 'to' in part:
        hour, minutes = (hour - 1) % 24, 45
    return (hour, minutes, exact) if hour < 24 else None


def spell(hour, minutes):
    if (hour, minutes) in ((12, 0), (0, 0)):
        return 'noon' if hour else 'midnight'
    half = 'a.m.' if hour < 12 else 'p.m.'
    return f'{hour % 12 or 12}' + (f':{minutes:02d}' if minutes else '') + f' {half}'
