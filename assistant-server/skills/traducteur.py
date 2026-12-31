"""Traductions : le modèle traduit, la voix de la langue en cours lit la prononciation."""
import lang

from . import Result


def handle(question, state):
    words = lang.of(__name__)
    for asks in words.ASKS:
        found = asks.search(question)
        if found:
            said, language = found[1].strip(' «»"'), found[2].lower()
            return Result('', think=words.think(said, language), plain=True)
