"""Le visage fait son numéro à la demande. Les noms sont ceux de firmware/src/faceacts.h."""
import re

from . import Result

ABOUT = "Animations : un clin d'œil, une danse."
ALL = ['joie', 'surprise', 'triste', 'pensif', 'fache', 'dodo', 'clin', 'danse', 'rire', 'regarde', 'grimace', 'tournis', 'baille']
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


def sleep():
    """Il dort jusqu'à ce qu'on l'appelle : le Cardputer comprend « sommeil »."""
    from . import jeux  # la partie en cours s'arrête : sa réponse ne doit pas le réveiller
    jeux.keep('')
    return Result('Bonne nuit...', 'neutre', play='sommeil')


def show(name):
    return Result(SAYS[name], 'joie' if name not in ('triste', 'pensif') else name, play=','.join(ALL) if name == 'tout' else name)


def handle(question, state):
    if re.search(r'\b(voix|parle)\b', question, re.I):  # « la voix de la souris » : c'est une voix, pas un sourire
        return None
    text = question.lower().replace('’', "'")
    if SLEEP.search(text):
        return sleep()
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
    if name == 'dodo':
        return sleep()
    return show(name if name in SAYS else 'tout')
