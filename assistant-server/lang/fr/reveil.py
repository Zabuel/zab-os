import re

from .rappels import clock

ABOUT = 'Réveil : réveille-moi à 7 heures.'
ASKS = re.compile(r"\br[ée]veille[rz]?[- ]moi\b|\b(?:mets|met|mais|règle|programme)[rsz]?(?:[- ]moi)? (?:un |le |l'|une |mon )?"
                  r"(?:réveil|alarme)\b", re.I)
# « dans 20 minutes » reste un minuteur
IN = re.compile(r'\bdans\b', re.I)
WHAT_TIME = 'À quelle heure ? Dis par exemple : réveille-moi à 7 heures.'
TOO_FAR = "Le réveil ne va pas au-delà de vingt-quatre heures. Note-le plutôt dans le calendrier."


def armed(at):
    return f"Réveil réglé à {clock(at)}. Laisse-moi sur cette page : je ne t'entends plus."
