import re
from datetime import timedelta

from lang import Moment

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


def digits(text):
    return text  # la transcription française écrit déjà les heures en chiffres


def find(text, now, alarm=False):
    """Le Moment dit dans la phrase, ou None."""
    found = WHEN.search(text)
    at = found and moment(found, now)
    return Moment(*found.span(), at) if at else None


def clock(at):
    return f'{at.hour} heures' + (f' {at.minute:02d}' if at.minute else '')

NAMED = re.compile(r'\brappels?\b', re.I)
CANCEL = re.compile(r'\b(annule|supprime|efface|enlève)', re.I)
LIST = re.compile(r'\b(quels?|mes|liste)\b.{0,20}\brappels\b', re.I)
CANCELLED, NONE = "D'accord, plus aucun rappel.", "Tu n'as aucun rappel."


def task(text):
    """Ce qu'il faut rappeler, une fois le moment retiré."""
    text = re.sub(r"^.*?\b(rappelle[rz]?|rappeler|préviens|prévenir)\b([- ]moi)?", '', text, flags=re.I)
    return re.sub(r"^\W*(de |d'|d’|que |qu')", '', text.strip(), flags=re.I).strip(' .!?,') or 'ton rappel'


def listed(entries):
    """entries : (moment, tâche)"""
    return 'Tes rappels : ' + ' ; '.join(f"à {clock(at)}, {task}" for at, task in entries) + '.'


def noted(task, at, tomorrow):
    return f"C'est noté : {task}, à {clock(at)}{' demain' if tomorrow else ''}."


def now_due(task):
    return f"C'est l'heure du rappel : {task} !"
