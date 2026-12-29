"""Rappels à heure fixe. Gardés sur le PC ; le Cardputer vient les chercher (/say « due »)."""
import re
from datetime import datetime, timedelta

import memory

from . import Result

ABOUT = 'Rappels : rappelle-moi à 19 heures.'
ASKS = re.compile(r"\b(rappelle[rz]?|rappeler|préviens|prévenir)\b|\brappels?\b", re.I)
WHEN = re.compile(r"\b(demain\s+)?(?:à|a)\s+(midi|minuit|\d{1,2}\s*(?:h(?:eures?)?|:)\s*(\d{1,2}|et demie|et quart)?)"
                  r"(\s+et demie|\s+et quart)?(\s+du (?:matin|soir))?(\s+demain)?", re.I)


def moment(found, now):
    text = found[2].lower()
    minutes = 0
    if text in ('midi', 'minuit'):
        hour = 12 if text == 'midi' else 0
    else:
        hour = int(re.match(r'\d+', text)[0])
        if found[3] and found[3].isdigit():
            minutes = int(found[3])
    tail = f'{text} {found[4] or ""}'.lower()
    minutes = 30 if 'demie' in tail else 15 if 'quart' in tail else minutes
    if found[5] and 'soir' in found[5].lower() and hour < 12:
        hour += 12
    if hour > 23 or minutes > 59:
        return None
    at = now.replace(hour=hour, minute=minutes, second=0, microsecond=0)
    if found[1] or found[6]:
        return at + timedelta(days=1)
    return at if at > now else at + timedelta(days=1)


def clock(at):
    return f'{at.hour} heures' + (f' {at.minute:02d}' if at.minute else '')


def handle(question, state):
    if not ASKS.search(question):
        return None
    pending = memory.load('reminders', [])
    lower = question.lower()
    if re.search(r'\brappels?\b', lower) and re.search(r'\b(annule|supprime|efface|enlève)', lower):
        memory.save('reminders', [])
        return Result("D'accord, plus aucun rappel.", 'neutre')
    if re.search(r'\b(quels?|mes|liste)\b.{0,20}\brappels\b', lower):
        if not pending:
            return Result("Tu n'as aucun rappel.", 'neutre')
        said = [f"à {clock(datetime.fromisoformat(r['at']))}, {r['task']}" for r in pending]
        return Result('Tes rappels : ' + ' ; '.join(said) + '.', 'joie')
    found = WHEN.search(question)
    at = found and moment(found, datetime.now())
    if not at:
        return None
    task = question[:found.start()] + ' ' + question[found.end():]
    task = re.sub(r"^.*?\b(rappelle[rz]?|rappeler|préviens|prévenir)\b([- ]moi)?", '', task, flags=re.I)
    task = re.sub(r"^\W*(de |d'|d’|que |qu')", '', task.strip(), flags=re.I).strip(' .!?,') or 'ton rappel'
    memory.save('reminders', sorted(pending + [{'at': at.isoformat(), 'task': task}], key=lambda r: r['at']))
    day = ' demain' if at.date() > datetime.now().date() else ''
    return Result(f"C'est noté : {task}, à {clock(at)}{day}.", 'joie')


def due(state):
    pending = memory.load('reminders', [])
    if pending and datetime.fromisoformat(pending[0]['at']) <= datetime.now():
        memory.save('reminders', pending[1:])
        return Result(f"C'est l'heure du rappel : {pending[0]['task']} !", 'surprise', play='surprise')
