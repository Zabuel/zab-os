"""Voix rigolotes et vitesse de diction, demandées à la voix ou choisies dans l'écran « Options » du Cardputer.
Les deux sont gardées ici (state.json) : l'écran et la voix restent d'accord."""
import re

import memory

from . import Result

ABOUT = 'Voix : parle comme un robot, parle plus vite, ou voix normale.'
# nom -> hauteur (None : la voix habituelle), effet, confirmation
VOICES = {'normale': (None, '', 'Me revoilà avec ma voix habituelle.'),
          'robot': (1.0, 'robot', 'Bip bip. Mode robot activé.'),
          'geant': (0.72, '', 'Ho ho ho ! Me voilà devenu très grand.'),
          'ogre': (0.6, '', 'Grrr... Je suis un ogre, et j’ai faim.'),
          'souris': (1.85, '', 'Hi hi ! Je suis toute petite maintenant.'),
          'lutin': (1.55, '', 'Hop là ! Me voilà en lutin.'),
          'helium': (2.15, '', 'Oh ! J’ai avalé un ballon d’hélium.'),
          'fantome': (0.95, 'fantome', 'Houuu... Je suis un fantôme.')}
WORDS = {'robot': r'robot', 'geant': r'géant|monstre', 'ogre': r'ogre', 'souris': r'souris',
         'lutin': r'lutin|schtroumpf', 'helium': r'hélium', 'fantome': r'fantôme'}
SPEEDS = (0.75, 0.87, 1.0, 1.15, 1.3)  # très lente à très rapide
FASTER = re.compile(r"\bparle[rsz]?\b.{0,20}\b(?:plus vite|plus rapidement|moins lentement)\b", re.I)
SLOWER = re.compile(r"\bparle[rsz]?\b.{0,20}\b(?:plus lentement|moins vite|moins rapidement)\b", re.I)
USUAL = re.compile(r"\b(?:vitesse (?:normale|habituelle)|parle[rsz]? à (?:une )?vitesse normale)\b", re.I)
SAMPLE = "Bonjour, je suis Pixel. Voilà comment je parle maintenant." 
NORMAL = re.compile(r"\b(voix (normale|habituelle|d'avant|par défaut|de base)|parle normalement|redeviens normale?|"
                    r"voix (de )?pixel|(reprends?|remets?|retrouve) (ta|ma) (vraie )?voix)\b", re.I)
ORDER = re.compile(r"\b(parle[rz]?|voix|prends|fais|reprends?|remets?|retrouve|redeviens)\b", re.I)


def current():
    name = memory.load('voice', 'normale')
    return VOICES.get(name, VOICES['normale'])


def level():
    """La vitesse choisie, de 1 à 5."""
    found = memory.load('speed', 3)
    return found if found in range(1, len(SPEEDS) + 1) else 3


def speed():
    return SPEEDS[level() - 1]


def options(request):
    """« options », « options voix=robot » ou « options vitesse=4 » : applique et dit où on en est."""
    name, _, value = request.partition(' ')[2].partition('=')
    if name == 'voix' and value in VOICES:
        memory.save('voice', value)
    elif name == 'vitesse' and value in ('1', '2', '3', '4', '5'):
        memory.save('speed', int(value))
    chosen = memory.load('voice', 'normale')
    return f"voix={chosen if chosen in VOICES else 'normale'};vitesse={level()}"


def pace(wanted):
    wanted = max(1, min(len(SPEEDS), wanted))
    said = 'Je parle à ma vitesse habituelle.' if wanted == 3 else 'Voilà, je parle plus vite.' if wanted > level() \
        else 'D’accord, je parle plus lentement.' if wanted < level() else 'Je ne peux pas aller plus loin.'
    memory.save('speed', wanted)
    return Result(said, 'joie')


def choose(name):
    memory.save('voice', name)  # la confirmation est déjà dite avec la nouvelle voix
    return Result(VOICES[name][2], 'joie')


def handle(question, state):
    text = question.lower().replace('’', "'")
    if re.search(r'\bgarde\b.{0,15}\bvoix\b', text):
        return Result("C'est noté, je garde cette voix jusqu'à ce que tu demandes la normale.", 'joie')
    if FASTER.search(text):
        return pace(level() + 1)
    if SLOWER.search(text):
        return pace(level() - 1)
    if USUAL.search(text):
        return pace(3)
    if not ORDER.search(text):
        return None
    for name, words in WORDS.items():
        if re.search(rf'\b(comme|voix)\b.{{0,20}}\b({words})', text):
            return choose(name)
    if NORMAL.search(text):
        return choose('normale')
