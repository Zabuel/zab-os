import re

ABOUT = "Animations : un clin d'œil, une danse."
SAYS = {'joie': 'Youpi !', 'surprise': 'Oh !', 'triste': 'Snif...', 'pensif': 'Hmm, voyons voir.',
        'fache': 'Grrr !', 'dodo': 'Bonne nuit.', 'clin': 'Et voilà !', 'danse': "C'est parti, je danse !",
        'rire': 'Ha ha ha !', 'regarde': 'Je jette un œil.', 'grimace': 'Blblbl !', 'tournis': 'Oh là, ça tourne !', 'baille': 'Ouaaaah...', 'tout': 'Regarde tout ce que je sais faire !'}
WORDS = {'joie': r'joie|joyeux|heureux|content|sourire|souris', 'surprise': r'surpris\w*|étonn\w*',
         'triste': r'triste\w*|pleure\w*', 'pensif': r'pensif|réfléchi\w*', 'fache': r'fâch\w*|colère|énerv\w*',
         'clin': r"clin d'? ?(œil|oeil|yeux)|cligne\w*",
         'danse': r'dans(e|es|er)', 'grimace': r'une grimace', 'tournis': r'tournis', 'baille': r'bâill\w*|baill\w*', 'rire': r'rire|rigol\w*|ris\b|mort de rire',
         'regarde': r'regarde(r)? (autour|partout|à gauche)',
         'tout': r'animations?|émotions|grimaces?|expressions'}
# Un ordre, pas une confidence : « je suis triste » ne fait rien
ORDER = (r"\b(fais|faire|montre[rz]?|joue[rz]?|sois|mime[rz]?)\b|"
         r"\b(peux[- ]tu|tu peux) (nous |me |te )?(danser|rire|rigoler|sourire|cligner|pleurer)\b")
ALONE = r'^\W*(danse|rigole|ris|souris|réfléchis|cligne|pleure)\b'

# Un ordre de dormir, pas « je vais dormir » : la phrase doit commencer par lui
SLEEP = re.compile(r"^\W*(?:(?:ok|allez|maintenant|bon|pixel|tu peux|tu vas|peux[- ]tu)\W+)*"
                   r"(?:endors[- ]toi|va (?:dormir|te coucher|faire dodo)|aller (?:dormir|te coucher)|"
                   r"(?:fais|faire) (?:un )?dodo|au dodo|dormir|mets[- ]toi en (?:veille|sommeil))\b|"
                   r"^\W*(?:(?:ok|allez|maintenant|bon|pixel)\W+)*(?:dors|dort|d'or|bonne nuit)"
                   r"(?:\W+(?:maintenant|bien|pixel|un peu|s'il te pla[iî]t))*\W*$")
# Une voix, pas une grimace
VOICE = re.compile(r'\b(voix|parle)\b', re.I)
GOOD_NIGHT = 'Bonne nuit...'
TOOL = "Fait jouer une animation au visage de l'assistant, quand on le lui demande."
