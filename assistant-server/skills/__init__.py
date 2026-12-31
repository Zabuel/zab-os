"""Les « skills » : un fichier par capacité dans ce dossier, chargé au démarrage.

Un module peut définir :
  handle(question, etat) -> Result ou None   demandes claires, traitées sans le modèle
  answer(question, etat) -> Result ou None   suite d'un échange en cours (jeu, question posée)
  tool(), run(arguments, etat) -> Result      outil proposé au modèle pour les autres tournures
  say(demande) -> texte ou None               phrase à prononcer plus tard (minuteur)
  due(etat) -> Result ou None                 ce que l'assistant doit dire de lui-même
Les mots reconnus et les phrases sont dans lang/<langue>/<même nom>.py (ABOUT y est le commentaire dit quand
on demande « que sais-tu faire ? »).
`etat` est ce que le Cardputer dit de lui : {'timer': secondes restantes, 0 si aucun}.
"""
import importlib
import pkgutil
from dataclasses import dataclass

import lang


@dataclass
class Result:
    reply: str              # ce que l'assistant dit
    emotion: str = 'joie'
    timer: str = ''         # ordre au Cardputer : « total;rappel,rappel,0 », « 0; » pour annuler
    play: str = ''          # numéros du visage : « après » ou « avant|après » la réponse
    follow: bool = False    # une réponse est attendue : écoutée sans « Pixel »
    think: str = ''         # consigne pour le modèle, qui rédige alors la réponse
    sound: str = ''         # fichier WAV joué à la place de la voix
    courses: str = ''       # nouvelle liste de courses, à écrire sur la carte
    order: str = ''         # autre ordre : « app=Nom », « volume=+15 », « brightness=50 », « note=texte »
    length: int = 0         # réponse rédigée plus longue que d'habitude (jetons)
    tail: str = ''          # ajouté après la réponse rédigée
    paced: tuple = ()       # (seconde, mots) : un son au rythme imposé, à la place de la voix
    plain: bool = False     # réponse rédigée sans le caractère choisi (traductions)


ALL = [importlib.import_module(f'{__name__}.{found.name}') for found in pkgutil.iter_modules(__path__)]
ALL.sort(key=lambda skill: -getattr(skill, 'PRIORITY', 0))  # les phrases libres (« note que ») d'abord


def handle(question, state):
    question = lang.normalize(question)
    for step in ('handle', 'answer'):  # un ordre clair passe avant la suite d'un jeu
        for skill in ALL:
            result = getattr(skill, step)(question, state) if hasattr(skill, step) else None
            if result:
                return result


def due():
    for skill in ALL:
        result = skill.due({}) if hasattr(skill, 'due') else None
        if result:
            return result


def city(state):
    from . import briefing
    return briefing.city(state)


def voice():
    """(hauteur ou None, effet) de la voix choisie."""
    from . import voix
    return voix.current()


def speed():
    from . import voix
    return voix.speed()


def expects(question):
    """Une skill attend-elle cette réponse, même sans « Pixel » ?"""
    question = lang.normalize(question)
    return any(skill.expects(question) for skill in ALL if hasattr(skill, 'expects'))


def hint():
    for skill in ALL:
        words = skill.hint() if hasattr(skill, 'hint') else None
        if words:
            return words


def waiting():
    return any(skill.playing() for skill in ALL if hasattr(skill, 'playing'))


def tools():
    return {skill.tool()['function']['name']: skill for skill in ALL if hasattr(skill, 'tool')}


def say(request):
    for skill in ALL:
        text = skill.say(request) if hasattr(skill, 'say') else None
        if text:
            return text
