import re
from datetime import timedelta

from lang import Moment

from .times import CLOCK, at as at_time, digits, read

ABOUT = 'Recordatorios: recuérdame a las 7 de la tarde.'
ASKS = re.compile(r"\brecu[eé]rdame\b|\brecordatorios?\b|\bav[ií]same\b", re.I)
WHEN = re.compile(rf"(?P<before>(?<!de la )(?<!por la )\b(?:mañana(?: por la (?:mañana|tarde|noche))?|esta (?:tarde|noche))\s+)?"
                  rf"{CLOCK}(?P<after>\s+mañana)?", re.I)


def find(text, now, alarm=False):
    found = WHEN.search(text)
    clock_time = found and read(found, text)
    if not clock_time:
        return None
    hour, minutes, exact = clock_time
    said = f"{found['before'] or ''}|{found['after'] or ''}".lower()
    at = now.replace(hour=hour, minute=minutes, second=0, microsecond=0)
    if re.search(r'(?:^|\|)\s*mañana', said):
        later = re.search('tarde|noche', said)
        if hour < 12 and (later or not exact and not alarm and hour <= 6):
            at += timedelta(hours=12)
        at += timedelta(days=1)
    else:
        if not exact and not alarm and at <= now < at + timedelta(hours=12):
            at += timedelta(hours=12)
        if at <= now:
            at += timedelta(days=1)
    return Moment(*found.span(), at)


def clock(at):
    return at_time(at.hour, at.minute)


NAMED = re.compile(r"\brecordatorios?\b", re.I)
CANCEL = re.compile(r"\b(cancela|borra|elimina|quita|anula)", re.I)
LIST = re.compile(r"\b(qu[eé]|cu[aá]les|lista|l[eé]eme|dime)\b.{0,20}\brecordatorios\b|^\W*mis recordatorios\W*$", re.I)
CANCELLED, NONE = 'Vale, ningún recordatorio más.', 'No tienes ningún recordatorio.'


def task(text):
    text = re.sub(r"^.*?\b(recu[eé]rdame|av[ií]same|(?:pon|crea) un recordatorio)\b", '', text, flags=re.I)
    text = re.sub(r"^\W*(que |de que |de )", '', text.strip(), flags=re.I)
    return ' '.join(text.split()).strip(' .!?¿¡,') or 'tu recordatorio'


def listed(entries):
    return 'Tus recordatorios: ' + ' ; '.join(f'{clock(at)}, {task}' for at, task in entries) + '.'


def noted(task, at, tomorrow):
    return f"Anotado: {task}, {'mañana ' if tomorrow else ''}{clock(at)}."


def now_due(task):
    return f'¡Es la hora de tu recordatorio: {task}!'
