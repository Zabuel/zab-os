"""Voix rigolotes. Le choix est gardé (state.json) jusqu'à ce qu'on redemande la voix normale."""
import re

import memory

from . import Result

ABOUT = 'Voix : parle comme un robot, ou voix normale.'
# nom -> hauteur (None : la voix habituelle), effet, confirmation
VOICES = {'normale': (None, '', 'Me revoilà avec ma voix habituelle.'),
          'robot': (1.0, 'robot', 'Bip bip. Mode robot activé.'),
          'geant': (0.72, '', 'Ho ho ho ! Me voilà devenu très grand.'),
          'souris': (1.85, '', 'Hi hi ! Je suis toute petite maintenant.'),
          'fantome': (0.95, 'fantome', 'Houuu... Je suis un fantôme.')}
WORDS = {'robot': r'robot', 'geant': r'géant|ogre|monstre', 'souris': r'souris|lutin|schtroumpf|hélium',
         'fantome': r'fantôme'}
NORMAL = re.compile(r"\b(voix (normale|habituelle|d'avant|par défaut|de base)|parle normalement|redeviens normale?|"
                    r"(reprends?|remets?|retrouve) (ta|ma) (vraie )?voix)\b", re.I)
ORDER = re.compile(r"\b(parle[rz]?|voix|prends|fais|reprends?|remets?|retrouve|redeviens)\b", re.I)


def current():
    name = memory.load('voice', 'normale')
    return VOICES.get(name, VOICES['normale'])


def choose(name):
    memory.save('voice', name)  # la confirmation est déjà dite avec la nouvelle voix
    return Result(VOICES[name][2], 'joie')


def handle(question, state):
    text = question.lower().replace('’', "'")
    if re.search(r'\bgarde\b.{0,15}\bvoix\b', text):
        return Result("C'est noté, je garde cette voix jusqu'à ce que tu demandes la normale.", 'joie')
    if not ORDER.search(text):
        return None
    for name, words in WORDS.items():
        if re.search(rf'\b(comme|voix)\b.{{0,20}}\b({words})', text):
            return choose(name)
    if NORMAL.search(text):
        return choose('normale')
