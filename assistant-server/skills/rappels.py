"""Rappels à heure fixe. Gardés sur le PC ; le Cardputer vient les chercher (/say « due »)."""
from datetime import datetime

import lang
import memory

from . import Result


def find(text, now, alarm=False):
    return lang.of(__name__).find(text, now, alarm)


def handle(question, state):
    say = lang.of(__name__)
    if not say.ASKS.search(question):
        return None
    pending = memory.load('reminders', [])
    lower = question.lower()
    if say.NAMED.search(lower) and say.CANCEL.search(lower):
        memory.save('reminders', [])
        return Result(say.CANCELLED, 'neutre')
    if say.LIST.search(lower):
        if not pending:
            return Result(say.NONE, 'neutre')
        return Result(say.listed((datetime.fromisoformat(r['at']), r['task']) for r in pending), 'joie')
    question = say.digits(question)  # « seven » -> « 7 » : les places trouvées valent pour cette phrase
    found = find(question, datetime.now())
    if not found:
        return None
    at = found.at
    task = say.task(question[:found.start] + ' ' + question[found.end:])
    memory.save('reminders', sorted(pending + [{'at': at.isoformat(), 'task': task}], key=lambda r: r['at']))
    return Result(say.noted(task, at, at.date() > datetime.now().date()), 'joie')


def due(state):
    pending = memory.load('reminders', [])
    if pending and datetime.fromisoformat(pending[0]['at']) <= datetime.now():
        memory.save('reminders', pending[1:])
        return Result(lang.of(__name__).now_due(pending[0]['task']), 'surprise', play='surprise')
