"""Ce que l'assistant peut consulter : météo, Wikipédia et recherche web. Lecture seule."""
import json
import ssl
import sysconfig
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

from ddgs import DDGS

import lang

WEB = True  # recherche et actualités ; réglé par le serveur
AGENT = {'User-Agent': 'CardputerAssistant/1.0'}
# Le magasin de Windows garde parfois un certificat périmé : liste à jour, vérification conservée
BUNDLE = Path(sysconfig.get_paths()['purelib']) / 'pip' / '_vendor' / 'certifi' / 'cacert.pem'
SECURE = ssl.create_default_context(cafile=str(BUNDLE) if BUNDLE.exists() else None)


class Failure(str):
    """Une consultation qui n'a rien donné : le texte reste lisible par le modèle."""


def fetch(url, data=None, headers={}):
    request = urllib.request.Request(url, data, {**AGENT, **headers})
    with urllib.request.urlopen(request, timeout=10, context=SECURE) as answer:
        return json.load(answer)


def meteo(ville):
    say = lang.of(__name__)
    places = fetch('https://geocoding-api.open-meteo.com/v1/search?' +
                   urllib.parse.urlencode({'name': ville, 'count': 1, 'language': say.GEOCODING})).get('results')
    if not places:
        return Failure(say.unknown_city(ville))
    place = places[0]
    data = fetch('https://api.open-meteo.com/v1/forecast?' + urllib.parse.urlencode({
        'latitude': place['latitude'], 'longitude': place['longitude'], 'timezone': 'auto', 'forecast_days': 4,
        'current': 'temperature_2m,weather_code,wind_speed_10m',
        'daily': 'weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max'}))
    now, days = data['current'], data['daily']
    lines = [say.current(place['name'], now['temperature_2m'], sky(now['weather_code']), now['wind_speed_10m'])]
    for i, name in enumerate(say.DAYS):
        lines.append(say.day(name, days['time'][i], sky(days['weather_code'][i]), days['temperature_2m_min'][i],
                             days['temperature_2m_max'][i], days['precipitation_probability_max'][i]))
    return '\n'.join(lines)


def sky(code):
    say = lang.of(__name__)
    return next((name for limit, name in say.SKIES if code <= limit), say.STORM)


def wikipedia(sujet):
    data = fetch(f'https://{lang.of(__name__).WIKIPEDIA}.wikipedia.org/w/api.php?' + urllib.parse.urlencode({
        'action': 'query', 'format': 'json', 'generator': 'search', 'gsrsearch': sujet, 'gsrlimit': 2,
        'prop': 'extracts', 'exintro': 1, 'explaintext': 1, 'exlimit': 2}))
    pages = sorted(data.get('query', {}).get('pages', {}).values(), key=lambda p: p['index'])
    return '\n\n'.join(f"{p['title']} : {p.get('extract', '')[:900]}" for p in pages) or lang.of(__name__).NOTHING


def search(method, query, **options):
    """DuckDuckGo et consorts répondent parfois « rien » à tort : trois essais."""
    for attempt in range(3):
        try:
            return getattr(DDGS(timeout=6), method)(query, region=lang.of(__name__).REGION, **options)
        except Exception:
            if attempt == 2:
                raise
            time.sleep(0.5)


def recherche_web(question):
    found = search('text', question, max_results=4)
    return '\n\n'.join(f"{r['title']} : {r['body'][:600]}" for r in found) or lang.of(__name__).NOTHING


def actualites(sujet):
    found = search('news', sujet, timelimit='w', max_results=5)
    return '\n\n'.join(f"{r.get('date', '')[:10]} {r['title']} : {r['body'][:400]}" for r in found) or lang.of(__name__).NOTHING


def describe(function, argument):
    text = lang.of(__name__).DESCRIPTIONS[function.__name__]
    return {'type': 'function', 'function': {'name': function.__name__, 'description': text, 'parameters': {
        'type': 'object', 'required': [argument], 'properties': {argument: {'type': 'string'}}}}}


def available():
    found = {meteo: describe(meteo, 'ville'), wikipedia: describe(wikipedia, 'sujet')}
    if WEB:
        found[recherche_web] = describe(recherche_web, 'question')
        found[actualites] = describe(actualites, 'sujet')
    return {f.__name__: (f, text) for f, text in found.items()}


def call(name, arguments):
    """Le résultat, ou l'erreur en clair pour que le modèle le dise."""
    say = lang.of(__name__)
    entry = available().get(name)
    if not entry:
        return Failure(say.UNKNOWN_TOOL)
    try:
        return entry[0](**arguments)
    except urllib.error.HTTPError as error:
        return Failure(say.failed_http(error.code))
    except Exception as error:
        return Failure(say.failed(type(error).__name__))
