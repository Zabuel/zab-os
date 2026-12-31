import re

from .rappels import clock

ABOUT = 'Despertador: despiértame a las 7.'
ASKS = re.compile(r"\bdespi[eé]rtame\b|\b(?:pon(?:me)?|programa) (?:una |la |mi |un |el )?(?:alarma|despertador)\b|"
                  r"\b(?:alarma|despertador) (?:a|para) las?\b", re.I)
IN = re.compile(r"\b(?:en|dentro de) (?:\d|un|una|media|\w+ (?:minutos?|horas?))", re.I)
WHAT_TIME = '¿A qué hora? Di por ejemplo: despiértame a las 7.'
TOO_FAR = 'La alarma no pasa de veinticuatro horas. Mejor apúntalo en el calendario.'


def armed(at):
    return f'Alarma puesta {clock(at)}. Déjame en esta página: ya no te oigo.'
