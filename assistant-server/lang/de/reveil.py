import re

from .rappels import clock

ABOUT = 'Wecker: weck mich um 7 Uhr.'
ASKS = re.compile(r"\bwecke?t? mich\b|\b(?:stelle?|setze?) (?:(?:mir|den|einen|meinen) )*(?:wecker|alarm)\b|\bwecker (?:auf|um|für)\b", re.I)
IN = re.compile(r"\bin (?:\d|einer|einem|\w+ (?:minuten?|stunden?))", re.I)
WHAT_TIME = 'Um wie viel Uhr? Sag zum Beispiel: Weck mich um 7 Uhr.'
TOO_FAR = 'Der Wecker reicht nur vierundzwanzig Stunden weit. Trag es lieber in den Kalender ein.'


def armed(at):
    return f'Wecker gestellt auf {clock(at)}. Lass mich auf dieser Seite: Ich höre dich nicht mehr.'
