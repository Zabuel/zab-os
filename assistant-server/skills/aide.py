"""« Que sais-tu faire ? » : la liste des capacités, chacune avec son commentaire (ABOUT, dans lang/)."""
import lang
import tools

from . import Result


def describe():
    from . import ALL  # rempli une fois toutes les skills chargées
    words = lang.of(__name__)
    about = [getattr(lang.of(skill.__name__), 'ABOUT', None) for skill in ALL if skill.__name__ != __name__]
    about += [words.TOOLS[name] for name in tools.available() if name in words.TOOLS]
    return ' '.join(words.INTRO + [text for text in about if text])


def handle(question, state):
    if lang.of(__name__).ASKS.search(question.replace('’', "'").strip()):
        return Result(describe(), 'joie')
