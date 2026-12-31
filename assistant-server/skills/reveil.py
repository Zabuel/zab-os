"""Réveil à la voix : ouvre l'application Alarm déjà armée."""
from datetime import datetime, timedelta

import lang

from . import Result, agenda, rappels


def handle(question, state):
    say = lang.of(__name__)
    dates = lang.of(agenda.__name__)
    text = question.replace('’', "'")
    if not say.ASKS.search(text):
        return None
    text = dates.digits(text)
    now = datetime.now()
    found = rappels.find(text, now, alarm=True)
    if not found:
        if say.IN.search(text):
            return None
        return Result(say.WHAT_TIME, 'pensif')
    at = found.at
    said = dates.find_date(text)
    if said and said.offset is None:  # « lundi », « le 3 mars » ; « demain » est déjà compris avec l'heure
        day = agenda.when(said, now.date())
        if not day:
            return Result(dates.NO_SUCH_DATE, 'pensif')
        at = datetime.combine(day, at.time())
    elif said and said.offset == 2:
        at = datetime.combine(now.date() + timedelta(days=2), at.time())
    if (at - now).total_seconds() > 24 * 3600:
        return Result(say.TOO_FAR, 'pensif')
    return Result(say.armed(at), 'joie', order=f'app=Alarm;{at.hour * 60 + at.minute}')
