import re

ASKS = re.compile(
    r"\b(que|qu'est[- ]ce que|dis[- ]moi ce que|sais[- ]tu ce que) (sais|peux)[- ]tu faire\W*(pour moi)?\W*$|"
    r"\bce que tu (sais|peux) faire\W*(pour moi)?\W*$|\btu (sais|peux) faire quoi\b|\bà quoi (tu sers|sers[- ]tu)\b|"
    r"\b(tes|quelles sont les|liste (moi )?(les|tes)) (possibilités|capacités|fonctions|fonctionnalités|compétences|"
    r"talents|skills?)\b(?!\s+(de\b|d'))", re.I)
# Ce que le serveur sait faire en dehors de ce dossier
TOOLS = {'meteo': 'La météo.', 'wikipedia': 'Wikipédia.',
         'recherche_web': 'La recherche : cherche sur internet.', 'actualites': 'Les actualités.'}
INTRO = ['Voici ce que je sais faire.', 'Discuter avec toi et répondre à tes questions, et te donner la date et l\'heure.']
