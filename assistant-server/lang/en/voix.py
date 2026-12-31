import re

ABOUT = 'Voice: talk like a robot, speak faster, or normal voice.'
SAID = {'normale': "I'm back with my usual voice.", 'robot': 'Beep beep. Robot mode on.',
        'geant': "Ho ho ho! Now I'm very big.", 'ogre': "Grrr... I'm an ogre, and I'm hungry.",
        'souris': "Hee hee! I'm tiny now.", 'lutin': "Hop! Now I'm an elf.",
        'helium': 'Oh! I swallowed a helium balloon.', 'fantome': "Boooo... I'm a ghost."}
WORDS = {'robot': r'robot', 'geant': r'giant|monster', 'ogre': r'ogre', 'souris': r'mouse', 'lutin': r'elf|goblin|smurf',
         'helium': r'helium', 'fantome': r'ghost'}
FASTER = re.compile(r"\b(?:speak|talk)\b.{0,20}\b(?:faster|quicker|more quickly|less slowly)\b", re.I)
SLOWER = re.compile(r"\b(?:speak|talk)\b.{0,20}\b(?:slower|more slowly|less quickly|less fast)\b", re.I)
USUAL = re.compile(r"\b(?:normal|usual) speed\b", re.I)
NORMAL = re.compile(r"\b(?:(?:normal|usual|default|own|real|old|pixel'?s?) voice|(?:speak|talk) normally)\b", re.I)
ORDER = re.compile(r"\b(speak|talk|voice|sound)\b", re.I)
KEEP = re.compile(r"\bkeep\b.{0,15}\bvoice\b", re.I)
CHOOSE = (r'\b(?:like|as)\b.{{0,20}}\b(?:{words})\b|\b(?:{words})(?:\'s)? voice\b|'
          r'\bvoice\b.{{0,20}}\b(?:{words})\b')
KEPT = "Noted, I'll keep this voice until you ask for the normal one."
SAME, FASTER_NOW, SLOWER_NOW, LIMIT = ("I'm speaking at my usual speed.", "There, I'm speaking faster.",
                                       "Okay, I'll speak more slowly.", "I can't go any further.")
