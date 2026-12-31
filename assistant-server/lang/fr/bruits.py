import re

ABOUT = 'Bruits : un rot ou un pet.'
# La transcription écrit souvent ces mots d'une syllabe autrement (« raw », « paix ») :
# admis seulement après « fais un »
ORDER = r"\b(fais|faire|fait|lâche[rz]?)\b\W+(moi\W+)?(un|une|le)\W+((gros|petit|beau)\W+)?"
ASKS = {'pet': re.compile(r"\b(pète[s]?|péter|pets?|proute?s?|farts?)\b|" + ORDER + r"(pets?|paix|pais|pett?e?|pêt)\b", re.I),
        'rot': re.compile(r"\b(rote[s]?|roter|rots?|rototos?|burps?)\b|" + ORDER + r"(rots?|raw|row|rô|ro|rôt|rau|rhô|roh|renvoi)\b", re.I)}
WRITTEN = {'pet': '*pet*', 'rot': '*rot*'}
