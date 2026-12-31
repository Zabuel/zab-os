"""Mémoire des objets : « retiens que la voiture est au niveau 2 », puis « où est la voiture ? ».
Gardée sur le PC (state.json)."""
import re
import unicodedata

import lang
import memory

from . import Result

PRIORITY = 1


def words(text):
    own = getattr(lang.of(__name__), 'tokens', None)
    if own:
        return own(text)
    plain = ''.join(c for c in unicodedata.normalize('NFD', text.lower()) if not unicodedata.combining(c))
    small = lang.of(__name__).SMALL
    return {w for w in re.findall(r'[a-z0-9]+', plain) if w not in small}


def subject(fact):
    found = lang.of(__name__).VERB.search(fact)
    return words(fact[:found.start()]) if found else None


def about(facts, asked):
    wanted = words(asked)
    return [f for f in facts if wanted and wanted <= words(f)]


def handle(question, state):
    said = lang.of(__name__)
    text = question.replace('’', "'").strip()
    facts = memory.load('facts', [])
    kept = said.KEEP.search(text)
    if kept:
        fact = kept[1].strip(' .!?')
        new = subject(fact)
        facts = [f for f in facts if f != fact and not (new and subject(f) == new)]
        memory.save('facts', (facts + [fact])[-50:])
        return Result(said.KEPT, 'joie')
    if said.ALL.search(text):
        if not facts:
            return Result(said.NOTHING, 'neutre')
        return Result(said.recall(facts[-8:]), 'joie')
    forget = said.FORGET.search(text)
    if forget and facts:
        if said.EVERYTHING.fullmatch(forget[1]):
            memory.save('facts', [])
            return Result(said.ALL_GONE, 'neutre')
        gone = about(facts, forget[1])
        if gone:
            memory.save('facts', [f for f in facts if f not in gone])
            return Result(said.GONE, 'neutre')
    asked = said.WHERE.search(text)
    if asked:
        found = about(facts, asked[1])
        if found:  # sinon le modèle répond : « où est la tour Eiffel ? »
            return Result(said.told(found[-1]), 'joie')
