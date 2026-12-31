import re

ABOUT = 'Notizen: notiere, dass das Treffen am Donnerstag ist.'
ASKS = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel|kannst du|bitte)\W+)*(?:mach(?: dir)? eine notiz|notiere?(?: dir)?|schreibe? (?:dir )?auf|"
                  r"neue notiz)\b(?:[\s,]*(?:dass|das|folgendes))?[\s,:.]*(.+)$", re.I)
READ = re.compile(r"\b(?:lies|lese|zeig|sag)(?: mir)?(?: bitte)?\s+(?:meine|die) (?:letzten )?notizen\b", re.I)
NONE = 'Du hast keine Notizen.'
HERE, SAVED = 'Hier sind deine Notizen.', 'Notiert.'
MONTHS = ['Januar', 'Februar', 'März', 'April', 'Mai', 'Juni', 'Juli', 'August', 'September', 'Oktober', 'November', 'Dezember']


def dated(line):
    found = re.match(r'(\d\d)/(\d\d) \d\d:\d\d : (.*)', line)
    if not found or not 1 <= int(found[2]) <= 12:
        return line
    return f'Am {int(found[1])}. {MONTHS[int(found[2]) - 1]}, {found[3]}'


def latest(lines):
    return 'Hier sind deine letzten Notizen. ' + ' '.join(lines)
