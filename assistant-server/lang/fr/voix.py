import re

ABOUT = 'Voix : parle comme un robot, parle plus vite, ou voix normale.'
# Ce que dit chaque voix quand on la choisit
SAID = {'normale': 'Me revoilà avec ma voix habituelle.', 'robot': 'Bip bip. Mode robot activé.',
        'geant': 'Ho ho ho ! Me voilà devenu très grand.', 'ogre': 'Grrr... Je suis un ogre, et j’ai faim.',
        'souris': 'Hi hi ! Je suis toute petite maintenant.', 'lutin': 'Hop là ! Me voilà en lutin.',
        'helium': 'Oh ! J’ai avalé un ballon d’hélium.', 'fantome': 'Houuu... Je suis un fantôme.'}
WORDS = {'robot': r'robot', 'geant': r'géant|monstre', 'ogre': r'ogre', 'souris': r'souris',
         'lutin': r'lutin|schtroumpf', 'helium': r'hélium', 'fantome': r'fantôme'}
FASTER = re.compile(r"\bparle[rsz]?\b.{0,20}\b(?:plus vite|plus rapidement|moins lentement)\b", re.I)
SLOWER = re.compile(r"\bparle[rsz]?\b.{0,20}\b(?:plus lentement|moins vite|moins rapidement)\b", re.I)
USUAL = re.compile(r"\b(?:vitesse (?:normale|habituelle)|parle[rsz]? à (?:une )?vitesse normale)\b", re.I)
NORMAL = re.compile(r"\b(voix (normale|habituelle|d'avant|par défaut|de base)|parle normalement|redeviens normale?|"
                    r"voix (de )?pixel|(reprends?|remets?|retrouve) (ta|ma) (vraie )?voix)\b", re.I)
ORDER = re.compile(r"\b(parle[rz]?|voix|prends|fais|reprends?|remets?|retrouve|redeviens)\b", re.I)
KEEP = re.compile(r'\bgarde\b.{0,15}\bvoix\b', re.I)
CHOOSE = r'\b(comme|voix)\b.{{0,20}}\b({words})'
KEPT = "C'est noté, je garde cette voix jusqu'à ce que tu demandes la normale."
SAME, FASTER_NOW, SLOWER_NOW, LIMIT = ('Je parle à ma vitesse habituelle.', 'Voilà, je parle plus vite.',
                                       'D’accord, je parle plus lentement.', 'Je ne peux pas aller plus loin.')
