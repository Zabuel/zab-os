"""Voix rigolotes et vitesse de diction, demandées à la voix ou choisies dans l'écran « Options » du Cardputer.
Les deux sont gardées ici (state.json) : l'écran et la voix restent d'accord. Les noms des voix sont ceux que
le Cardputer connaît, quelle que soit la langue."""
import re

import lang
import memory

from . import Result, caractere

# nom -> hauteur (None : la voix habituelle), effet
VOICES = {'normale': (None, ''), 'robot': (1.0, 'robot'), 'geant': (0.72, ''), 'ogre': (0.6, ''),
          'souris': (1.85, ''), 'lutin': (1.55, ''), 'helium': (2.15, ''), 'fantome': (0.95, 'fantome')}
SPEEDS = (0.75, 0.87, 1.0, 1.15, 1.3)  # très lente à très rapide


def current():
    """(hauteur ou None, effet) : la voix choisie, sinon celle du caractère."""
    pitch, effect = VOICES.get(memory.load('voice', 'normale'), VOICES['normale'])
    if memory.load('voice', 'normale') == 'normale':
        pitch = caractere.CHARACTERS[caractere.current()]
    return pitch, effect


def level():
    """La vitesse choisie, de 1 à 5."""
    found = memory.load('speed', 3)
    return found if found in range(1, len(SPEEDS) + 1) else 3


def speed():
    return SPEEDS[level() - 1]


def options(request):
    """« options », « options voix=robot », « options vitesse=4 » ou « options caractere=pirate » : applique et dit où on en est."""
    name, _, value = request.partition(' ')[2].partition('=')
    if name == 'voix' and value in VOICES:
        memory.save('voice', value)
    elif name == 'vitesse' and value in ('1', '2', '3', '4', '5'):
        memory.save('speed', int(value))
    elif name == 'caractere' and value in caractere.CHARACTERS:
        memory.save('character', value)
    chosen = memory.load('voice', 'normale')
    return f"voix={chosen if chosen in VOICES else 'normale'};vitesse={level()};caractere={caractere.current()}"


def pace(wanted):
    words = lang.of(__name__)
    wanted = max(1, min(len(SPEEDS), wanted))
    said = words.SAME if wanted == 3 else words.FASTER_NOW if wanted > level() \
        else words.SLOWER_NOW if wanted < level() else words.LIMIT
    memory.save('speed', wanted)
    return Result(said, 'joie')


def choose(name):
    memory.save('voice', name)  # la confirmation est déjà dite avec la nouvelle voix
    return Result(lang.of(__name__).SAID[name], 'joie')


def handle(question, state):
    words = lang.of(__name__)
    text = question.lower().replace('’', "'")
    if words.KEEP.search(text):
        return Result(words.KEPT, 'joie')
    if words.FASTER.search(text):
        return pace(level() + 1)
    if words.SLOWER.search(text):
        return pace(level() - 1)
    if words.USUAL.search(text):
        return pace(3)
    if not words.ORDER.search(text):
        return None
    for name, said in words.WORDS.items():
        if re.search(words.CHOOSE.format(words=said), text):
            return choose(name)
    if words.NORMAL.search(text):
        return choose('normale')
