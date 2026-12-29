"""Le visage fait son numéro à la demande. Les noms sont ceux de firmware/src/faceacts.h."""
import re

from . import Result

ABOUT = ("Les animations : demande-moi un clin d'œil, une danse, d'être triste, "
         "ou de montrer toutes mes animations.")
ALL = ['joie', 'surprise', 'triste', 'pensif', 'fache', 'dodo', 'clin', 'danse', 'rire', 'regarde', 'grimace', 'tournis', 'baille']
SAYS = {'joie': 'Youpi !', 'surprise': 'Oh !', 'triste': 'Snif...', 'pensif': 'Hmm, voyons voir.',
        'fache': 'Grrr !', 'dodo': 'Bonne nuit.', 'clin': 'Et voilà !', 'danse': "C'est parti, je danse !",
        'rire': 'Ha ha ha !', 'regarde': 'Je jette un œil.', 'grimace': 'Blblbl !', 'tournis': 'Oh là, ça tourne !', 'baille': 'Ouaaaah...', 'tout': 'Regarde tout ce que je sais faire !'}
WORDS = {'joie': r'joie|joyeux|heureux|content|sourire|souris', 'surprise': r'surpris\w*|étonn\w*',
         'triste': r'triste\w*|pleure\w*', 'pensif': r'pensif|réfléchi\w*', 'fache': r'fâch\w*|colère|énerv\w*',
         'dodo': r'dodo|dors|dormir|sommeil|endor\w*', 'clin': r"clin d'? ?(œil|oeil|yeux)|cligne\w*",
         'danse': r'dans(e|es|er)', 'grimace': r'une grimace', 'tournis': r'tournis', 'baille': r'bâill\w*|baill\w*', 'rire': r'rire|rigol\w*|ris\b|mort de rire',
         'regarde': r'regarde(r)? (autour|partout|à gauche)',
         'tout': r'animations?|émotions|grimaces?|expressions'}
# Un ordre, pas une confidence : « je suis triste » ne fait rien
ORDER = (r"\b(fais|faire|montre[rz]?|joue[rz]?|sois|mime[rz]?)\b|"
         r"\b(peux[- ]tu|tu peux) (nous |me |te )?(danser|rire|rigoler|dormir|sourire|cligner|pleurer)\b")
ALONE = r'^\W*(danse|rigole|ris|dors|souris|réfléchis|cligne|pleure|endors-toi)\b'


def show(name):
    return Result(SAYS[name], 'joie' if name not in ('triste', 'pensif') else name, play=','.join(ALL) if name == 'tout' else name)


def handle(question, state):
    text = question.lower().replace('’', "'")
    if not (re.search(ORDER, text) or re.search(ALONE, text)):
        return None
    for name, words in WORDS.items():
        if re.search(rf'\b({words})\b', text):
            return show(name)


TOOL = {'type': 'function', 'function': {
    'name': 'animation',
    'description': "Fait jouer une animation au visage de l'assistant, quand on le lui demande.",
    'parameters': {'type': 'object', 'required': ['nom'], 'properties': {
        'nom': {'type': 'string', 'enum': ALL + ['tout']}}}}}


def run(arguments, state):
    name = arguments.get('nom')
    return show(name if name in SAYS else 'tout')
