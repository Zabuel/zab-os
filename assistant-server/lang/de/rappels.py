import re
from datetime import timedelta

from lang import Moment

from .times import CLOCK, at as at_time, digits, read

ABOUT = 'Erinnerungen: erinnere mich um 19 Uhr.'
ASKS = re.compile(r"\berinner\w*\b", re.I)
WHEN = re.compile(rf"(?P<before>\b(?:morgen(?: früh| vormittag| nachmittag| abend)?|heute (?:abend|nachmittag|nacht))\s+)?"
                  rf"{CLOCK}(?P<later>\s+morgen\b(?: früh| abend)?)?", re.I)


def find(text, now, alarm=False):
    found = WHEN.search(text)
    clock_time = found and read(found, text)
    if not clock_time:
        return None
    hour, minutes, exact = clock_time
    said = f"{found['before'] or ''} {found['later'] or ''}".lower()
    if re.search('heute (?:abend|nachmittag|nacht)', said) and hour < 12 and not ('nacht' in said and hour < 6):
        hour, exact = hour + 12, True
    if 'heute nacht' in said and hour < 6:
        exact = True
    at = now.replace(hour=hour, minute=minutes, second=0, microsecond=0)
    if re.search(r'\bmorgen\b', said) and 'heute' not in said:
        later = re.search('abend|nachmittag', said)
        if hour < 12 and (later or not exact and not alarm and 'früh' not in said and hour <= 6):
            at += timedelta(hours=12)
        at += timedelta(days=1)
    else:
        if not exact and not alarm and at <= now < at + timedelta(hours=12):
            at += timedelta(hours=12)
        if at <= now:
            at += timedelta(days=1)
    return Moment(*found.span(), at)


def clock(at):
    return f'{at.hour} Uhr' + (f' {at.minute}' if at.minute else '')


NAMED = re.compile(r"\berinnerung(en)?\b", re.I)
CANCEL = re.compile(r"\b(lösch\w*|entfern\w*|streich\w*|abbrechen)", re.I)
LIST = re.compile(r"\b(welche|was|liste|lies|zeig|sag)\b.{0,20}\berinnerungen\b|^\W*meine erinnerungen\W*$", re.I)
CANCELLED, NONE = 'Okay, keine Erinnerungen mehr.', 'Du hast keine Erinnerungen.'


def task(text):
    text = re.sub(r"^.*?\berinner\w*\b(?: mich)?(?: bitte)?", '', text, flags=re.I)
    text = re.sub(r"^\W*(daran|dass)\b[\s,]*", '', text.strip(), flags=re.I)
    return ' '.join(text.split()).strip(' .!?,') or 'deine Erinnerung'


def listed(entries):
    return 'Deine Erinnerungen: ' + ' ; '.join(f'um {clock(at)}, {task}' for at, task in entries) + '.'


def noted(task, at, tomorrow):
    return f"Notiert: {task}, {'morgen ' if tomorrow else ''}um {clock(at)}."


def now_due(task):
    return f'Zeit für deine Erinnerung: {task}!'
