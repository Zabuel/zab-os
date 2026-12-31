"""« Comment fonctionne l'application ... ? » : ce qu'elle fait, les fichiers qu'elle lit sur la carte SD et
comment les personnaliser. Une fiche par application du menu, plus les histoires, dans lang/<langue>/fiches.py.
Les façons de nommer une application sont celles d'applis.py."""
import re

import lang

from . import Result, applis

PRIORITY = 2  # avant les skills qui reconnaîtraient « histoires », « minuteur » ou « courses » dans la question


def names(words):
    """(nom au menu, façons de le dire) : celles qui ouvrent l'application, puis celles propres aux fiches."""
    for name, said, _ in lang.of(applis.__name__).APPS:
        yield name, said
    yield from words.MORE


def find(what, words):
    """L'application nommée à la fin de « what » (ou None)."""
    best = None
    for name, said in names(words):
        written = '[ -]?'.join(map(re.escape, re.split(r'[ -]', name.lower())))
        for found in re.finditer(rf'{words.BEFORE}(?:{said}|{written}){words.AFTER}', what):
            # Un mot courant (« voiture », « niveau ») ne désigne l'application que si on le précise
            if words.GENERIC.fullmatch(found.group().strip()) and not words.APP.search(what):
                continue
            if best is None or len(found.group()) > best[0]:
                best = len(found.group()), name  # le nom le plus long l'emporte (« web radio » sur « radio »)
    return best and best[1]


def handle(question, state):
    words = lang.of(__name__)
    asked = words.ASKS.search(question.lower().replace('’', "'").strip())
    if not asked:
        return None
    name = find(next(part for part in asked.groups() if part).strip(), words)
    if name:
        return Result(words.CARDS[name], 'joie')
