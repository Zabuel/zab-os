"""« Que sais-tu faire ? » : la liste des capacités, chacune avec son commentaire (ABOUT)."""
import re

import tools

from . import Result

ASKS = re.compile(
    r"\b(que|qu'est[- ]ce que|dis[- ]moi ce que|sais[- ]tu ce que) (sais|peux)[- ]tu faire\W*(pour moi)?\W*$|"
    r"\bce que tu (sais|peux) faire\W*(pour moi)?\W*$|\btu (sais|peux) faire quoi\b|\bà quoi (tu sers|sers[- ]tu)\b|"
    r"\b(tes|quelles sont les|liste (moi )?(les|tes)) (possibilités|capacités|fonctions|fonctionnalités|compétences|"
    r"talents|skills?)\b(?!\s+(de\b|d'))", re.I)
# Ce que le serveur sait faire en dehors de ce dossier
TOOLS = {'meteo': "La météo : le temps d'une ville, aujourd'hui ou les prochains jours.",
         'wikipedia': "Wikipédia : pour les personnes, les lieux et l'histoire.",
         'recherche_web': "La recherche sur internet : commence par « cherche sur internet » pour une réponse à jour.",
         'actualites': "Les actualités : demande-moi les nouvelles du jour ou sur un sujet."}


def describe():
    from . import ALL  # rempli une fois toutes les skills chargées
    about = [skill.ABOUT for skill in ALL if hasattr(skill, 'ABOUT')]
    about += [TOOLS[name] for name in tools.available() if name in TOOLS]
    return ' '.join(['Voici ce que je sais faire.', 'Discuter avec toi et répondre à tes questions, et te donner la date et l\'heure.']
                    + about)


def handle(question, state):
    if ASKS.search(question.replace('’', "'").strip()):
        return Result(describe(), 'joie')
