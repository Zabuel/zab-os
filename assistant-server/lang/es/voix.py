import re

ABOUT = 'Voz: habla como un robot, habla más rápido, o voz normal.'
SAID = {'normale': 'Ya estoy con mi voz de siempre.', 'robot': 'Bip, bip. Modo robot activado.',
        'geant': '¡Jo, jo, jo! Ahora soy enorme.', 'ogre': 'Grrr... Soy un ogro y tengo hambre.',
        'souris': '¡Ji, ji! Ahora soy diminuto.', 'lutin': '¡Hop! Ahora soy un duende.',
        'helium': '¡Oh! Me he tragado un globo de helio.', 'fantome': 'Uuuuh... Soy un fantasma.'}
WORDS = {'robot': r'robot', 'geant': r'gigante|monstruo', 'ogre': r'ogro', 'souris': r'rat[oó]n', 'lutin': r'duende|pitufo',
         'helium': r'helio', 'fantome': r'fantasma'}
FASTER = re.compile(r"\bhabla\w*\b.{0,20}\b(?:m[aá]s r[aá]pido|m[aá]s deprisa|menos despacio)\b", re.I)
SLOWER = re.compile(r"\bhabla\w*\b.{0,20}\b(?:m[aá]s despacio|m[aá]s lento|menos r[aá]pido|menos deprisa)\b", re.I)
USUAL = re.compile(r"\bvelocidad (?:normal|habitual)\b", re.I)
NORMAL = re.compile(r"\b(?:voz (?:normal|habitual|de siempre|de pixel)|habla normal(?:mente)?|tu voz (?:normal|de verdad))\b", re.I)
ORDER = re.compile(r"\b(habla\w*|voz|pon)\b", re.I)
KEEP = re.compile(r"\b(?:qu[eé]date con|mant[eé]n|guarda)\b.{0,15}\bvoz\b", re.I)
CHOOSE = r'\bcomo\b.{{0,20}}\b(?:{words})\b|\bvoz\b.{{0,20}}\b(?:{words})\b'
KEPT = 'Anotado, mantengo esta voz hasta que me pidas la normal.'
SAME, FASTER_NOW, SLOWER_NOW, LIMIT = ('Hablo a mi velocidad de siempre.', 'Ya está, hablo más rápido.',
                                       'Vale, hablaré más despacio.', 'No puedo ir más allá.')
