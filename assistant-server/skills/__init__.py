"""Les « skills » : un fichier par capacité dans ce dossier, chargé au démarrage.

Un module peut définir :
  ABOUT                                       commentaire dit quand on demande « que sais-tu faire ? »
  handle(question, etat) -> Result ou None   demandes claires, traitées sans le modèle
  answer(question, etat) -> Result ou None   suite d'un échange en cours (jeu, question posée)
  TOOL, run(arguments, etat) -> Result        outil proposé au modèle pour les autres tournures
  say(demande) -> texte ou None               phrase à prononcer plus tard (rappels)
`etat` est ce que le Cardputer dit de lui : {'timer': secondes restantes, 0 si aucun}.
"""
import importlib
import pkgutil
from dataclasses import dataclass


@dataclass
class Result:
    reply: str              # ce que l'assistant dit
    emotion: str = 'joie'
    timer: str = ''         # ordre au Cardputer : « total;rappel,rappel,0 », « 0; » pour annuler
    play: str = ''          # numéros du visage : « après » ou « avant|après » la réponse
    follow: bool = False    # une réponse est attendue : écoutée sans « Hey Pixel »
    think: str = ''         # consigne pour le modèle, qui rédige alors la réponse


ALL = [importlib.import_module(f'{__name__}.{found.name}') for found in pkgutil.iter_modules(__path__)]


def handle(question, state):
    for step in ('handle', 'answer'):  # un ordre clair passe avant la suite d'un jeu
        for skill in ALL:
            result = getattr(skill, step)(question, state) if hasattr(skill, step) else None
            if result:
                return result


def tools():
    return {skill.TOOL['function']['name']: skill for skill in ALL if hasattr(skill, 'TOOL')}


def say(request):
    for skill in ALL:
        text = skill.say(request) if hasattr(skill, 'say') else None
        if text:
            return text
