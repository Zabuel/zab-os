"""Banc d'essai des skills, sans micro, sans modèle et sans internet : horloge figée, hasard fixé,
mémoire dans un fichier temporaire, consultations remplacées par des réponses toutes faites."""
import datetime as real
import json
import random
import sys
import tempfile
import time
from dataclasses import asdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

import memory  # noqa: E402

memory.PATH = Path(tempfile.mkdtemp()) / 'state.json'  # jamais le vrai state.json

import tools  # noqa: E402

CALLS = []


def fake_call(name, arguments):
    CALLS.append([name, arguments])
    return tools.Failure('Ville inconnue : x') if arguments.get('ville') == 'Zzzz' else f'[{name}]'


tools.call = fake_call
tools.available = lambda: {name: (None, {}) for name in ('meteo', 'wikipedia', 'recherche_web', 'actualites')}

import skills  # noqa: E402

NOW = real.datetime(2026, 3, 11, 10, 0)  # un mercredi
clock = [1_000_000.0]
time.time = lambda: clock[0]


class Date(real.date):
    @classmethod
    def today(cls):
        return cls(NOW.year, NOW.month, NOW.day)


class DateTime(real.datetime):
    @classmethod
    def now(cls, tz=None):
        value = cls(NOW.year, NOW.month, NOW.day, NOW.hour, NOW.minute)
        return value.astimezone(tz) if tz else value


def freeze():
    for name, module in list(sys.modules.items()):
        if name.split('.')[0] in ('skills', 'lang'):
            if getattr(module, 'datetime', None) is real.datetime:
                module.datetime = DateTime
            if getattr(module, 'date', None) is real.date:
                module.date = Date


CHANNELS = {'tf1': ('TF1', []), 'france2': ('France 2', []), 'arte': ('Arte', [])}
for index, (_, shows) in enumerate(CHANNELS.values()):
    for hour in (9, 21, 23):
        start = real.datetime(2026, 3, 11, hour, 0).astimezone()
        shows.append((start, start + real.timedelta(hours=2), f'Emission {index} {hour}'))

for skill in skills.ALL:
    if skill.__name__.endswith('television'):
        skill.guide = lambda: CHANNELS
    if skill.__name__.endswith('histoire'):
        skill.FOLDER = ROOT / 'tests' / 'aucune'


def reset():
    """Remet tout à zéro entre deux conversations."""
    memory.PATH.write_text('{}', encoding='utf-8')
    CALLS.clear()
    clock[0] += 10_000
    for skill in skills.ALL:
        name = skill.__name__.split('.')[-1]
        for attribute, value in {'jeux': (('game', ''),), 'pomodoro': (('phase', ''), ('done', 0)), 'aventure': (('game', None),),
                                 'interprete': (('mode', None),), 'blague': (('told', 0),), 'histoire': (('last', None),)}.get(name, ()):
            setattr(skill, attribute, value)


def shown(result):
    if result is None:
        return None
    found = asdict(result)
    if not found['plain']:
        del found['plain']  # la référence date d'avant ce champ
    return found


CALENDAR = ('1;2026-03-12;14:30;0;Dentiste\n2;2026-04-03;;1;Anniversaire de Marie\n'
            '3;2026-03-20;09:00;0;Réunion école\n4;2026-05-02;;0;Brocante')


def state(**extra):
    return {'timer': 0, 'courses': 'Pain\nLait\n', 'city': 'Lyon', 'calendar': skills.agenda.parse(CALENDAR), **extra}
