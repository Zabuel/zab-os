import re

ABOUT = 'Aventure : raconte-moi une aventure dont je suis le héros (de pirates, dans l\'espace).'
THEMES = ('une forêt magique', 'un vaisseau spatial', 'un château de pirates', 'un temple oublié dans la jungle',
          'un village sous la neige où les animaux parlent', 'une cité au fond de la mer')
ASKS = re.compile(r"\b(?:aventure (?:dont|où) (?:tu es|je suis|on est) le h[eé]ros|"
                  r"(?:raconte|lance|commence|joue|fais|démarre)\w*(?:[- ](?:moi|nous))? (?:à )?(?:une |l')aventure)\b"
                  r"(?:\W+(?P<theme>(?:de|dans|sur|avec|chez|au|aux|en)\b[^.!?]{2,60}))?", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*(?:stop|stoppe|arrête|arrêtez|on arrête|quitte|fin|terminé)"
                  r"(?:\W+(?:l'aventure|l'histoire|la partie|le jeu|pixel|merci|là))*\W*$", re.I)
RULES = ("Tu es Pixel et tu mènes, à la voix, une aventure dont l'auditeur est le héros. Thème : {theme}. "
         "Parle en français simple, au présent, tutoie le héros. Chaque réponse : 3 phrases courtes au maximum pour la "
         "scène, puis exactement deux choix, sous la forme « Tu peux ... ou ... . Que fais-tu ? ». Décide dès le début "
         "d'un but clair (un trésor, quelqu'un à sauver) et d'un ou deux personnages, et garde-les jusqu'à la fin. "
         "Respecte tout ce qui s'est passé : les lieux, les noms, les objets. Le héros n'a que les objets du sac : s'il "
         "en cite un autre, dis qu'il ne l'a pas. Si sa réponse sort de l'histoire ou est impossible, dis-le en une "
         "phrase et reprends la scène. Pas de liste, pas de titre, pas d'émoticône. L'aventure dure {turns} tours : au "
         "dernier, raconte la fin en 4 phrases, sans proposer de choix, et termine par « Fin. » Après ta réponse, ajoute "
         "toujours une dernière ligne « SAC : » suivie des objets que le héros porte vraiment, ou « SAC : rien ».")
MOVE = re.compile(r"^\W*(?:(?:ok|alors|bon|euh)\W+)*(?:je\b|j'|on\b|(?:le |la )?(?:premi[eè]re?|deuxi[eè]me|second[e]?)\b|"
                  r"(?:le |la )?choix\b)", re.I)
BAG = re.compile(r'\**\bSAC\s*:\s*(.*)', re.I | re.S)
NOTHING = 'rien'
STOPPED = "D'accord, on arrête l'aventure là."


def theme(said):
    return f'une histoire {said}'


def rules(theme, turns):
    return RULES.format(theme=theme, turns=turns)


def opening(turns):
    return f"Commence l'aventure. (tour 1 sur {turns})"


def step(move, turn, turns, bag):
    note = 'dernier tour : raconte la fin' if turn >= turns else f"tour {turn} sur {turns}"
    return f"{move} ({note} ; sac du héros : {bag})"
