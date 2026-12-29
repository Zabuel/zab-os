"""Les sons de l'application Relax, pour s'endormir ou se détendre, avec une durée."""
import re
import time

from . import Result, minuteur

ABOUT = 'Ambiances : mets la pluie pendant 20 minutes.'
# (numéro dans firmware/src/relax.cpp, façons de le dire, ce qu'on répond)
SOUNDS = [(0, r'bruit blanc', 'le bruit blanc'), (1, r'bruit rose', 'le bruit rose'),
          (2, r'bruit (?:brun|marron)', 'le bruit brun'), (3, r'pluie', 'la pluie'), (4, r'orage|tonnerre', "l'orage"),
          (5, r'vagues|océan|mer', 'les vagues'), (6, r'vent', 'le vent'),
          (7, r'feu(?: de camp| de bois| de cheminée)?|cheminée', 'le feu de camp'), (8, r'ventilateur', 'le ventilateur')]
ANY = '|'.join(f'(?:{said})' for _, said, _ in SOUNDS)
PLAY = re.compile(rf"^\W*(?:(?:ok|pixel|peux[- ]tu|tu peux)\W+)*(?:mets|met|mais|lance[rsz]?|joue[rsz]?|fais|allume[rsz]?)"
                  rf"(?:[- ]moi)?\s+(?:(?:le |la |les |un |une |du |de la |des |de l'|l')\s*)?"
                  rf"(?:(?:bruit|son|sons) (?:de |du |de la |des |d')(?:la |l')?)?({ANY})\b", re.I)
LIST = re.compile(r"\b(?:qu'?est[- ]ce (?:que tu (?:peux|sais)|qu'on peut) mettre|que (?:peux[- ]tu|peut[- ]on) mettre|"
                  r"tu peux mettre quoi|quoi)\b.*\b(?:dormir|détendre|relaxer|ambiance)\b|\bquels (?:sons|bruits|ambiances)\b", re.I)
ALONE = re.compile(rf"^\W*(?:(?:le |la |les |l')\s*)?({ANY})\W*$", re.I)
listed = 0.0


def play(said, question):
    seconds = minuteur.seconds(question)
    minutes = max(1, round(seconds / 60)) if seconds else 30
    index, _, name = next(s for s in SOUNDS if re.fullmatch(s[1], said, re.I))
    return Result(f"Je mets {name} pour {minuteur.spell(minutes * 60)}.", 'joie', order=f'app=Relax;{index};{minutes}')


def handle(question, state):
    global listed
    text = question.replace('’', "'")
    if LIST.search(text):
        listed = time.time()
        names = ', '.join(name for _, _, name in SOUNDS)
        return Result(f'Je peux mettre : {names}. Lequel veux-tu ?', 'joie', follow=True)
    found = PLAY.search(text)
    if found:
        return play(found[1], text)


def answer(question, state):
    """Le choix après la liste : « la pluie »."""
    found = time.time() - listed <= 40 and ALONE.search(question.replace('’', "'"))
    if found:
        return play(found[1], question)
