"""Liste de courses. Elle vit sur la carte du Cardputer (Notepad, « courses ») : il envoie son
contenu avec chaque question et reçoit la nouvelle version quand elle change."""
import lang

from . import Result


def items(text):
    words = lang.of(__name__)
    return [words.ARTICLE.sub('', part.strip()).strip(' .!?') for part in words.SPLIT.split(text) if part.strip()]


def adds(text):
    """La phrase ajoute-t-elle quelque chose à la liste ?"""
    return lang.of(__name__).ADD.search(text)


def handle(question, state):
    words = lang.of(__name__)
    text = question.replace('’', "'")
    add, remove = words.ADD.search(text), words.REMOVE.search(text)
    if not (add or remove or words.CLEAR.search(text) or words.READ.search(text)):
        return None
    current = state.get('courses')
    if current is None:
        return Result(words.UNREADABLE, 'triste')
    lines = [line.strip() for line in current.splitlines() if line.strip()]
    if add:
        new = items(add[1])
        lines += [item for item in new if item.lower() not in (line.lower() for line in lines)]
        return Result(words.added(new), 'joie', courses='\n'.join(lines) + '\n')
    if remove:
        gone = [item.lower() for item in items(remove[1])]
        kept = [line for line in lines if not any(item in line.lower() for item in gone)]
        if len(kept) == len(lines):
            return Result(words.NOT_FOUND, 'pensif')
        return Result(words.REMOVED, 'joie', courses='\n'.join(kept) + '\n')
    if words.CLEAR.search(text):
        return Result(words.CLEARED, 'neutre', courses='\n')
    if not lines:
        return Result(words.EMPTY, 'neutre')
    return Result(words.listed(lines), 'joie')
