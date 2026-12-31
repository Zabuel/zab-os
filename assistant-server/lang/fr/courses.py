import re

ABOUT = 'Liste de courses : ajoute du lait à la liste.'
LIST = r"(la |ma )?liste( de courses| des courses)?\b"
ADD = re.compile(r"\b(?:ajoute[rz]?|rajoute[rz]?|mets|note[rz]?)\b(?:[- ]moi)?\s+(.+?)\s+(?:à|a|sur|dans)\s+" + LIST, re.I)
REMOVE = re.compile(r"\b(?:enlève[rz]?|retire[rz]?|supprime[rz]?|raye[rz]?|barre[rz]?)\b\s+(.+?)\s+(?:de|sur|dans)\s+" + LIST, re.I)
CLEAR = re.compile(r"\b(vide[rz]?|efface[rz]?)\b.{0,10}\bliste\b", re.I)
READ = re.compile(r"(qu'?est[- ]ce qu|quoi|lis|lire|donne|montre|rappelle|redis).{0,40}\b(ma liste|liste (de|des) courses|"
                  r"la liste)\b", re.I)
ARTICLE = re.compile(r"^(du |de la |de l'|de l’|des |de |d'|le |la |les |l'|l’|un |une )", re.I)
SPLIT = re.compile(r',| et (?!demi)| puis ')
UNREADABLE = "Je n'arrive pas à lire ta liste : elle est peut-être trop longue."
NOT_FOUND = "Je ne trouve pas ça sur la liste."
REMOVED, CLEARED, EMPTY = "C'est rayé.", 'La liste est vide.', 'Ta liste de courses est vide.'


def added(items):
    return f"C'est ajouté : {', '.join(items)}."


def listed(lines):
    return 'Sur ta liste : ' + ', '.join(lines) + '.'
