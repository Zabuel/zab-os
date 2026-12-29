"""Liste de courses. Elle vit sur la carte du Cardputer (Notepad, « courses ») : il envoie son
contenu avec chaque question et reçoit la nouvelle version quand elle change."""
import re

from . import Result

ABOUT = 'Liste de courses : ajoute du lait à la liste.'
LIST = r"(la |ma )?liste( de courses| des courses)?\b"
ADD = re.compile(r"\b(?:ajoute[rz]?|rajoute[rz]?|mets|note[rz]?)\b(?:[- ]moi)?\s+(.+?)\s+(?:à|a|sur|dans)\s+" + LIST, re.I)
REMOVE = re.compile(r"\b(?:enlève[rz]?|retire[rz]?|supprime[rz]?|raye[rz]?|barre[rz]?)\b\s+(.+?)\s+(?:de|sur|dans)\s+" + LIST, re.I)
CLEAR = re.compile(r"\b(vide[rz]?|efface[rz]?)\b.{0,10}\bliste\b", re.I)
READ = re.compile(r"(qu'?est[- ]ce qu|quoi|lis|lire|donne|montre|rappelle|redis).{0,40}\b(ma liste|liste (de|des) courses|"
                  r"la liste)\b", re.I)
ARTICLE = re.compile(r"^(du |de la |de l'|de l’|des |de |d'|le |la |les |l'|l’|un |une )", re.I)


def items(text):
    return [ARTICLE.sub('', part.strip()).strip(' .!?') for part in re.split(r',| et (?!demi)| puis ', text) if part.strip()]


def handle(question, state):
    text = question.replace('’', "'")
    add, remove = ADD.search(text), REMOVE.search(text)
    if not (add or remove or CLEAR.search(text) or READ.search(text)):
        return None
    current = state.get('courses')
    if current is None:
        return Result("Je n'arrive pas à lire ta liste : elle est peut-être trop longue.", 'triste')
    lines = [line.strip() for line in current.splitlines() if line.strip()]
    if add:
        new = items(add[1])
        lines += [item for item in new if item.lower() not in (line.lower() for line in lines)]
        return Result(f"C'est ajouté : {', '.join(new)}.", 'joie', courses='\n'.join(lines) + '\n')
    if remove:
        gone = [item.lower() for item in items(remove[1])]
        kept = [line for line in lines if not any(item in line.lower() for item in gone)]
        if len(kept) == len(lines):
            return Result("Je ne trouve pas ça sur la liste.", 'pensif')
        return Result("C'est rayé.", 'joie', courses='\n'.join(kept) + '\n')
    if CLEAR.search(text):
        return Result('La liste est vide.', 'neutre', courses='\n')
    if not lines:
        return Result('Ta liste de courses est vide.', 'neutre')
    return Result('Sur ta liste : ' + ', '.join(lines) + '.', 'joie')
