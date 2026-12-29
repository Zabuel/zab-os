"""Réveil à la voix : ouvre l'application Alarm déjà armée."""
import re
from datetime import datetime, timedelta

from . import Result, agenda, rappels

ABOUT = 'Réveil : réveille-moi à 7 heures.'
ASKS = re.compile(r"\br[ée]veille[rz]?[- ]moi\b|\b(?:mets|met|mais|règle|programme)[rsz]?(?:[- ]moi)? (?:un |le |l'|une |mon )?"
                  r"(?:réveil|alarme)\b", re.I)


def handle(question, state):
    text = question.replace('’', "'")
    if not ASKS.search(text):
        return None
    text = agenda.digits(text)
    found = rappels.WHEN.search(text)
    now = datetime.now()
    at = found and rappels.moment(found, now)
    if not at:
        if re.search(r'\bdans\b', text, re.I):
            return None  # « dans 20 minutes » reste un minuteur
        return Result('À quelle heure ? Dis par exemple : réveille-moi à 7 heures.', 'pensif')
    said = agenda.DATE.search(text)
    if said and said[7] is None:  # « lundi », « le 3 mars » ; « demain » est déjà compris avec l'heure
        day = agenda.when(said, now.date())
        if not day:
            return Result("Cette date n'existe pas.", 'pensif')
        at = datetime.combine(day, at.time())
    elif said and said[7].lower().startswith('après'):
        at = datetime.combine(now.date() + timedelta(days=2), at.time())
    if (at - now).total_seconds() > 24 * 3600:
        return Result("Le réveil ne va pas au-delà de vingt-quatre heures. Note-le plutôt dans le calendrier.", 'pensif')
    return Result(f"Réveil réglé à {rappels.clock(at)}. Laisse-moi sur cette page : je ne t'entends plus.", 'joie',
                  order=f'app=Alarm;{at.hour * 60 + at.minute}')
