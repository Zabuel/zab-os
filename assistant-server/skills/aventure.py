"""Aventure dont tu es le héros : le modèle raconte, on répond à voix haute, il invente la suite.
Le serveur garde toute la partie et s'en charge avant les autres skills (server.py)."""
import random
import re
import time

ABOUT = 'Aventure : raconte-moi une aventure dont je suis le héros (de pirates, dans l\'espace).'
TURNS = 7
IDLE = 300  # secondes sans réponse avant d'oublier la partie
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
game = None  # {'messages', 'turn', 'bag', 'last'}


def active():
    global game
    if game and time.time() - game['last'] > IDLE:
        game = None
    return game


def playing():
    return bool(active())


def expects(question):
    """Pendant une partie, une réponse se dit sans « Pixel ». Pas n'importe quelle phrase : une conversation
    à côté ne doit pas jouer à sa place."""
    text = question.replace('’', "'")
    return bool(active() and (MOVE.search(text) or STOP.search(text)))


def stop():
    global game
    game = None


def start(question):
    """Ouvre une partie si on en demande une. Renvoie False sinon."""
    global game
    found = ASKS.search(question.replace('’', "'"))
    if not found:
        return False
    theme = f"une histoire {found['theme']}" if found['theme'] else random.choice(THEMES)
    game = {'messages': [{'role': 'system', 'content': RULES.format(theme=theme, turns=TURNS)},
                         {'role': 'user', 'content': f"Commence l'aventure. (tour 1 sur {TURNS})"}],
            'turn': 1, 'bag': 'rien', 'last': time.time()}
    return True


def answer_with(move):
    game['turn'] += 1
    note = 'dernier tour : raconte la fin' if game['turn'] >= TURNS else f"tour {game['turn']} sur {TURNS}"
    game['messages'].append({'role': 'user', 'content': f"{move} ({note} ; sac du héros : {game['bag']})"})
    game['last'] = time.time()


def tell(text):
    """Range la réponse du modèle. Renvoie ce qu'il faut dire, et si la partie est finie."""
    found = BAG.search(text)
    if found:
        game['bag'] = ' '.join(found[1].split()).strip(' .*') or 'rien'
    game['messages'].append({'role': 'assistant', 'content': text})
    game['last'] = time.time()
    over = game['turn'] >= TURNS
    if over:
        stop()
    return BAG.sub('', text).strip(), over
