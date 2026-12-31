"""Briefing du matin : météo, rappels du jour et actualités, sur une seule demande."""
import time
from datetime import datetime

import lang
import memory
import settings
import tools

from . import Result, agenda

PRIORITY = 1
asked = 0.0  # quand la ville a été demandée


def city(state):
    """Celle de l'appli Météo du Cardputer, sinon celle qu'on lui a dite, sinon config.json."""
    return state.get('city') or memory.load('city', '') or settings.load()['city']


def answer(question, state):
    """La réponse à « dans quelle ville es-tu ? »."""
    global asked
    if time.time() - asked > 60:
        return None
    say = lang.of(__name__)
    said = say.CITY_LEAD.sub('', question.replace('’', "'")).strip(' .!?,')
    if not said or lang.word_count(said) > 4 or isinstance(tools.call('meteo', {'ville': said}), tools.Failure):
        return None
    asked = 0.0
    memory.save('city', said)
    return Result(say.noted(said), 'joie')


def handle(question, state):
    global asked
    say = lang.of(__name__)
    if not say.ASKS.search(question):
        return None
    now = datetime.now()
    where = city(state)
    weather = tools.call('meteo', {'ville': where}) if where else None
    today = [(datetime.fromisoformat(r['at']), r['task']) for r in memory.load('reminders', [])
             if datetime.fromisoformat(r['at']).date() == now.date()]
    news = tools.call('actualites', {'sujet': say.NEWS}) if 'actualites' in tools.available() else None
    think = say.think(now, weather, today, news)
    # Le calendrier n'est pas confié au modèle, qui l'oubliait : la phrase est ajoutée telle quelle
    events = state.get('calendar')
    tail = agenda.upcoming(events, now.date()) if events is not None else say.NO_CALENDAR
    if where:
        return Result('', 'joie', think=think, length=450, tail=tail)
    asked = time.time()
    return Result('', 'joie', think=think, length=450, tail=f'{tail} {say.QUESTION}'.strip(), follow=True)
