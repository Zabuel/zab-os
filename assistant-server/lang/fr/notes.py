import re

ABOUT = 'Notes : note que la réunion est jeudi.'
ASKS = re.compile(r"^\W*(?:(?:ok|pixel|tu peux|peux[- ]tu)\W+)*(?:prends?(?:[- ]en)? (?:une )?notes?|ajoute(?:[- ]moi)? une note|"
                  r"note[rsz]?(?:[- ]moi)?(?: bien)?)\b(?:\s+(?:que|qu'|ceci|ça|de))?[\s,:.]*(.+)$", re.I)


READ = re.compile(r"\b(?:lis|lit|lire|relis|redis|donne|rappelle)[sz]?(?:[- ]moi)?\s+(?:mes|les) (?:dernières )?notes\b", re.I)
NONE = "Tu n'as aucune note."
HERE, SAVED = 'Voici tes notes.', "C'est noté."


def dated(line):
    """« 12/03 10:00 : pain » -> « Le 12/03, pain »"""
    return re.sub(r'^(\d\d/\d\d) \d\d:\d\d : ', r'Le \1, ', line)


def latest(lines):
    return 'Voici tes dernières notes. ' + ' '.join(lines)
