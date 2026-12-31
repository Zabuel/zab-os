import re

ABOUT = 'Stimme: sprich wie ein Roboter, sprich schneller, oder normale Stimme.'
SAID = {'normale': 'Da bin ich wieder mit meiner normalen Stimme.', 'robot': 'Piep, piep. Robotermodus an.',
        'geant': 'Ho, ho, ho! Jetzt bin ich riesig.', 'ogre': 'Grrr... Ich bin ein Oger und habe Hunger.',
        'souris': 'Hi, hi! Jetzt bin ich winzig.', 'lutin': 'Hopp! Jetzt bin ich ein Kobold.',
        'helium': 'Oh! Ich habe einen Heliumballon verschluckt.', 'fantome': 'Huuuh... Ich bin ein Geist.'}
WORDS = {'robot': r'roboter', 'geant': r'riese[n]?|monster', 'ogre': r'oger', 'souris': r'maus', 'lutin': r'kobold|schlumpf',
         'helium': r'helium', 'fantome': r'geist(?:es|er)?|gespenst'}
FASTER = re.compile(r"\b(?:sprich|rede)\b.{0,20}\b(?:schneller|weniger langsam)\b", re.I)
SLOWER = re.compile(r"\b(?:sprich|rede)\b.{0,20}\b(?:langsamer|weniger schnell)\b", re.I)
USUAL = re.compile(r"\bnormale[sr]? (?:tempo|geschwindigkeit)\b", re.I)
NORMAL = re.compile(r"\b(?:(?:normale|gewohnte|alte|echte) stimme|(?:sprich|rede) (?:wieder )?normal)\b", re.I)
ORDER = re.compile(r"\b(sprich|rede|stimme|klinge?)\b|stimme\b", re.I)
KEEP = re.compile(r"\bbehalte\b.{0,15}\bstimme\b", re.I)
CHOOSE = r'\b(?:wie|als)\b.{{0,20}}\b(?:{words})\b|\b(?:{words})[- ]?stimme\b|\bstimme\b.{{0,20}}\b(?:{words})\b'
KEPT = 'Notiert, ich behalte diese Stimme, bis du die normale verlangst.'
SAME, FASTER_NOW, SLOWER_NOW, LIMIT = ('Ich spreche in meinem normalen Tempo.', 'Bitte, ich spreche schneller.',
                                       'Okay, ich spreche langsamer.', 'Weiter geht es nicht.')
