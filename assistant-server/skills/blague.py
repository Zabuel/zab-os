"""Blagues écrites à l'avance : le petit modèle en invente de mauvaises."""
import re
from datetime import date

from . import Result

ABOUT = "La blague : demande-moi la blague du jour, ou une autre."
ASKS = re.compile(r'\bblague\b|fais[- ]moi rire', re.I)
JOKES = [
    "Pourquoi les plongeurs plongent-ils toujours en arrière ? Parce que sinon ils tombent dans le bateau.",
    "Que dit une imprimante dans l'eau ? J'ai papier.",
    "Pourquoi les robots ne sont-ils jamais fatigués ? Parce qu'ils ont des nerfs d'acier.",
    "Quel est le comble pour un électricien ? De ne pas être au courant.",
    "Que fait une fraise sur un cheval ? Tagada, tagada.",
    "Pourquoi les poissons détestent-ils l'ordinateur ? À cause du net.",
    "Qu'est-ce qu'un canif ? Un petit fien.",
    "Quel est le comble pour un jardinier ? Raconter des salades.",
    "Deux puces sortent du cinéma. L'une dit à l'autre : on rentre à pied ou on prend un chien ?",
    "Pourquoi les vaches ferment-elles les yeux pendant la traite ? Pour faire du lait concentré.",
    "Que dit le zéro au huit ? Joli ton nouveau ceinturon !",
    "Quel est l'animal le plus connecté ? Le porc USB.",
    "Comment appelle-t-on un chat tombé dans un pot de peinture le jour de Noël ? Un chat-peint de Noël.",
    "Pourquoi le livre de maths est-il triste ? Il a trop de problèmes.",
    "Qu'est-ce qui est jaune et qui attend ? Jonathan.",
    "Un développeur va se coucher. Il pose un verre d'eau au cas où il aurait soif, et un verre vide au cas où non.",
    "Que dit un escargot sur le dos d'une tortue ? Youhou, ça va vite !",
    "Quel est le comble pour un sourd ? D'entendre parler de lui.",
    "Pourquoi les fantômes sont-ils de mauvais menteurs ? Parce qu'on voit à travers eux.",
    "Comment appelle-t-on un boomerang qui ne revient pas ? Un bâton.",
]
told = 0


def handle(question, state):
    global told
    if not ASKS.search(question):
        return None
    joke = JOKES[(date.today().toordinal() + told) % len(JOKES)]  # la première est celle du jour
    told += 1
    return Result(joke, 'joie', play='rire')
