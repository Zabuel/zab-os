import re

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


def which(names):
    return f'Je peux mettre : {names}. Lequel veux-tu ?'


def putting(name, duration):
    return f"Je mets {name} pour {duration}."
