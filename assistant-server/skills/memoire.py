"""Mémoire des objets : « retiens que la voiture est au niveau 2 », puis « où est la voiture ? ».
Gardée sur le PC (state.json)."""
import re
import unicodedata

import memory

from . import Result

ABOUT = 'Mémoire : retiens que la voiture est au niveau 2.'
PRIORITY = 1
KEEP = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*(?:retiens|retient|retenez|souviens[- ]toi|rappelle[- ]toi|mémorise)"
                  r"(?:\s+bien)?\s+(?:que |qu'|: ?)\s*(.+)$", re.I)
WHERE = re.compile(r"\b(?:où (?:est|sont|se trouvent?|ai[- ]je (?:mis|rangé|garé|laissé|posé)|j'ai (?:mis|rangé|garé|laissé|posé)|"
                   r"est[- ]ce que j'ai (?:mis|rangé|garé|laissé|posé))|(?:c'est )?quel(?:le)? (?:est|était))\s+(.+)", re.I)
ALL = re.compile(r"qu'?est[- ]ce que tu (?:as retenu|retiens)|qu'as[- ]tu retenu|\bce que tu as retenu", re.I)
FORGET = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*oublie\s+(.+)$", re.I)
SMALL = {'le', 'la', 'les', 'l', 'mon', 'ma', 'mes', 'un', 'une', 'des', 'du', 'de', 'd', 'je', 'j', 'que', 'est', 'sont',
         'il', 'elle', 'donc', 'deja', 'ou', 'en', 'au', 'aux', 'ai', 'as'}
VERB = re.compile(r"\b(est|sont|se trouvent?)\b", re.I)


def words(text):
    plain = ''.join(c for c in unicodedata.normalize('NFD', text.lower()) if not unicodedata.combining(c))
    return {w for w in re.findall(r'[a-z0-9]+', plain) if w not in SMALL}


def subject(fact):
    found = VERB.search(fact)
    return words(fact[:found.start()]) if found else None


def about(facts, asked):
    wanted = words(asked)
    return [f for f in facts if wanted and wanted <= words(f)]


def handle(question, state):
    text = question.replace('’', "'").strip()
    facts = memory.load('facts', [])
    kept = KEEP.search(text)
    if kept:
        fact = kept[1].strip(' .!?')
        new = subject(fact)
        facts = [f for f in facts if f != fact and not (new and subject(f) == new)]
        memory.save('facts', (facts + [fact])[-50:])
        return Result("D'accord, je m'en souviendrai.", 'joie')
    if ALL.search(text):
        if not facts:
            return Result("Je n'ai rien retenu pour l'instant.", 'neutre')
        return Result("J'ai retenu : " + ' ; '.join(facts[-8:]) + '.', 'joie')
    forget = FORGET.search(text)
    if forget and facts:
        if re.fullmatch(r'tout( ce que .*)?\W*', forget[1], re.I):
            memory.save('facts', [])
            return Result("C'est fait, j'ai tout oublié.", 'neutre')
        gone = about(facts, forget[1])
        if gone:
            memory.save('facts', [f for f in facts if f not in gone])
            return Result("C'est oublié.", 'neutre')
    asked = WHERE.search(text)
    if asked:
        found = about(facts, asked[1])
        if found:  # sinon le modèle répond : « où est la tour Eiffel ? »
            return Result(f"Tu m'as dit : {found[-1]}.", 'joie')
