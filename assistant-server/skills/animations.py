"""Le visage fait son numéro à la demande. Les noms sont ceux de firmware/src/faceacts.h."""
import re

import lang

from . import Result

ALL = ['joie', 'surprise', 'triste', 'pensif', 'fache', 'dodo', 'clin', 'danse', 'rire', 'regarde', 'grimace', 'tournis', 'baille']


def sleep():
    """Il dort jusqu'à ce qu'on l'appelle : le Cardputer comprend « sommeil »."""
    from . import jeux  # la partie en cours s'arrête : sa réponse ne doit pas le réveiller
    jeux.keep('')
    return Result(lang.of(__name__).GOOD_NIGHT, 'neutre', play='sommeil')


def show(name):
    return Result(lang.of(__name__).SAYS[name], 'joie' if name not in ('triste', 'pensif') else name,
                  play=','.join(ALL) if name == 'tout' else name)


def handle(question, state):
    words = lang.of(__name__)
    if words.VOICE.search(question):  # « la voix de la souris » : c'est une voix, pas un sourire
        return None
    text = question.lower().replace('’', "'")
    if words.SLEEP.search(text):
        return sleep()
    if not (re.search(words.ORDER, text) or re.search(words.ALONE, text)):
        return None
    word = getattr(words, 'WORD', r'\b({said})\b')
    for name, said in words.WORDS.items():
        if re.search(word.format(said=said), text):
            return show(name)


def tool():
    return {'type': 'function', 'function': {
        'name': 'animation', 'description': lang.of(__name__).TOOL,
        'parameters': {'type': 'object', 'required': ['nom'], 'properties': {
            'nom': {'type': 'string', 'enum': ALL + ['tout']}}}}}


def run(arguments, state):
    name = arguments.get('nom')
    if name == 'dodo':
        return sleep()
    return show(name if name in lang.of(__name__).SAYS else 'tout')
