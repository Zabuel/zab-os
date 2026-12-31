import re
from datetime import timedelta

from lang import Moment

from .times import CLOCK, digits, read, spell

ABOUT = 'Reminders: remind me at 7 p.m.'
ASKS = re.compile(r"\bremind me\b|\breminders?\b", re.I)
WHEN = re.compile(rf"(?P<before>\b(?:tomorrow(?: morning| evening| night)?|tonight)\s+)?{CLOCK}"
                  rf"(?P<after>\s+tomorrow(?: morning| evening| night)?)?", re.I)


def find(text, now, alarm=False):
    """Le Moment dit dans la phrase (déjà passée par digits), ou None. Sans « a.m./p.m. », un rappel prend la
    prochaine fois que la pendule marque cette heure ; un réveil garde l'heure telle quelle."""
    found = WHEN.search(text)
    clock_time = found and read(found, text)
    if not clock_time:
        return None
    hour, minutes, exact = clock_time
    said = f"{found['before'] or ''} {found['after'] or ''}".lower()
    at = now.replace(hour=hour, minute=minutes, second=0, microsecond=0)
    if 'tomorrow' in said:
        evening = re.search('evening|night', said)
        if hour < 12 and (evening or not exact and not alarm and hour <= 6):
            at += timedelta(hours=12)
        at += timedelta(days=1)
    else:
        if not exact and not alarm and at <= now < at + timedelta(hours=12):
            at += timedelta(hours=12)
        if at <= now:
            at += timedelta(days=1)
    return Moment(*found.span(), at)


def clock(at):
    return spell(at.hour, at.minute)


NAMED = re.compile(r"\breminders?\b", re.I)
CANCEL = re.compile(r"\b(cancel|delete|remove|clear|erase)\b", re.I)
LIST = re.compile(r"\b(what|which|list|show|read|tell)\b.{0,20}\breminders\b|^\W*my reminders\W*$", re.I)
CANCELLED, NONE = 'Okay, no more reminders.', 'You have no reminders.'


def task(text):
    text = re.sub(r"^.*?\b(remind me|(?:set|add) (?:a )?reminder)\b", '', text, flags=re.I)
    text = re.sub(r"^\W*(to |that |about |for )", '', text.strip(), flags=re.I)
    return ' '.join(text.split()).strip(' .!?,') or 'your reminder'


def listed(entries):
    return 'Your reminders: ' + ' ; '.join(f'at {clock(at)}, {task}' for at, task in entries) + '.'


def noted(task, at, tomorrow):
    return f"Got it: {task}, at {clock(at)}{' tomorrow' if tomorrow else ''}."


def now_due(task):
    return f'Time for your reminder: {task}!'
