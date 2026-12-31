import re

from .numbers import ordinal

ABOUT = 'Notes: note that the meeting is on Thursday.'
ASKS = re.compile(r"^\W*(?:(?:ok|okay|pixel|can you|could you|please)\W+)*(?:take a note|make a note|add a note|note down|"
                  r"write down|jot down|note)\b(?:\s+(?:that|saying|of|this))?[\s,:.]*(.+)$", re.I)
READ = re.compile(r"\b(?:read|show|tell|give)(?: me)?\s+(?:my|the) (?:latest |last )?notes\b", re.I)
NONE = 'You have no notes.'
HERE, SAVED = 'Here are your notes.', 'Noted.'
MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November',
          'December']


def dated(line):
    """La carte écrit « 12/03 10:00 : texte » (jour/mois) ; dit « On March 12th, texte »."""
    found = re.match(r'(\d\d)/(\d\d) \d\d:\d\d : (.*)', line)
    if not found or not 1 <= int(found[2]) <= 12:
        return line
    return f'On {MONTHS[int(found[2]) - 1]} {ordinal(int(found[1]))}, {found[3]}'


def latest(lines):
    return 'Here are your latest notes. ' + ' '.join(lines)
