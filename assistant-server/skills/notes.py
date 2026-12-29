"""Prise de note à la voix : une ligne ajoutée à la note « notes » du Notepad du Cardputer."""
import re
from datetime import datetime

from . import Result, courses

ABOUT = 'Notes : note que la réunion est jeudi.'
PRIORITY = 1  # la phrase notée peut parler de minuteur ou de rappel
ASKS = re.compile(r"^\W*(?:(?:ok|pixel|tu peux|peux[- ]tu)\W+)*(?:prends?(?:[- ]en)? (?:une )?notes?|ajoute(?:[- ]moi)? une note|"
                  r"note[rsz]?(?:[- ]moi)?(?: bien)?)\b(?:\s+(?:que|qu'|ceci|ça|de))?[\s,:.]*(.+)$", re.I)


READ = re.compile(r"\b(?:lis|lit|lire|relis|redis|donne|rappelle)[sz]?(?:[- ]moi)?\s+(?:mes|les) (?:dernières )?notes\b", re.I)


def say(request):
    """« notes » puis la fin de la note du Cardputer -> la phrase à lire."""
    head, _, body = request.partition('\n')
    if head != 'notes':
        return None
    lines = [re.sub(r'^(\d\d/\d\d) \d\d:\d\d : ', r'Le \1, ', line.strip()) for line in body.splitlines() if line.strip()]
    if not lines:
        return "Tu n'as aucune note."
    return 'Voici tes dernières notes. ' + ' '.join(line.rstrip('.!?') + '.' for line in lines[-6:])


def handle(question, state):
    text = question.replace('’', "'")
    if READ.search(text):
        return Result('Voici tes notes.', 'joie', order='read=notes')
    found = ASKS.search(text)
    if not found or courses.ADD.search(text):
        return None
    said = found[1].strip(' .!?')
    if not said:
        return None
    return Result("C'est noté.", 'joie', order=f'note={datetime.now():%d/%m %H:%M} : {said}')
