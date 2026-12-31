"""La langue de la demande en cours. Chaque langue a un dossier lang/<code>/ avec, pour chaque skill, un
module du même nom : ce qu'on reconnaît, ce qu'on répond. Les skills ne gardent que la logique.

Le Cardputer envoie sa langue avec chaque demande (en-tête X-Lang). Elle est rangée par fil d'exécution :
rien n'est lu à l'import d'un module, sinon le texte resterait dans une seule langue."""
import importlib
from contextvars import ContextVar
from dataclasses import dataclass
from pathlib import Path

current = ContextVar('lang')  # sans valeur par défaut : une lecture trop tôt se voit tout de suite


def available():
    return sorted(path.parent.name for path in Path(__file__).parent.glob('*/server.py'))


def use(code):
    current.set(code)


def code():
    return current.get()


def of(name):
    """Le module de la langue en cours qui va avec ce module (« skills.minuteur » -> lang.fr.minuteur)."""
    return importlib.import_module(f'{__name__}.{current.get()}.{name.rsplit(".", 1)[-1]}')


def normalize(question):
    """La phrase telle que les skills la lisent : certaines langues la remettent en forme (lang/<code>/server.py)."""
    return getattr(of('server'), 'normalize', str)(question)


def word_count(text):
    """Le nombre de mots, pour reconnaître une réponse courte ; le japonais n'a pas d'espaces."""
    return getattr(of('server'), 'word_count', lambda said: len(said.split()))(text)


@dataclass
class Date:
    """Une date reconnue dans la phrase (start et end : sa place). Une seule des formes est remplie."""
    start: int
    end: int
    day: int = 0        # jour du mois, avec « month » et parfois « year »
    month: int = 0
    year: int = 0
    offset: int = None  # aujourd'hui 0, demain 1, après-demain 2
    weekday: int = None  # lundi 0
    later: int = 0      # « dans n jours »


@dataclass
class Time:
    """Une heure reconnue dans la phrase, déjà sur 24 heures."""
    start: int
    end: int
    hour: int
    minutes: int


@dataclass
class Moment:
    """Le moment d'un rappel ou d'un réveil : sa place dans la phrase et la date complète."""
    start: int
    end: int
    at: object
