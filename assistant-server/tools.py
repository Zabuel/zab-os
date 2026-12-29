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

WEB = True  # recherche et actualités ; réglé par le serveur
AGENT = {'User-Agent': 'CardputerAssistant/1.0'}
# Le magasin de Windows garde parfois un certificat périmé : liste à jour, vérification conservée
BUNDLE = Path(sysconfig.get_paths()['purelib']) / 'pip' / '_vendor' / 'certifi' / 'cacert.pem'
SECURE = ssl.create_default_context(cafile=str(BUNDLE) if BUNDLE.exists() else None)


def fetch(url, data=None, headers={}):
    request = urllib.request.Request(url, data, {**AGENT, **headers})
    with urllib.request.urlopen(request, timeout=10, context=SECURE) as answer:
        return json.load(answer)


def meteo(ville):
    places = fetch('https://geocoding-api.open-meteo.com/v1/search?' +
                   urllib.parse.urlencode({'name': ville, 'count': 1, 'language': 'fr'})).get('results')
    if not places:
        return f'Ville inconnue : {ville}'
    place = places[0]
    data = fetch('https://api.open-meteo.com/v1/forecast?' + urllib.parse.urlencode({
        'latitude': place['latitude'], 'longitude': place['longitude'], 'timezone': 'auto', 'forecast_days': 4,
        'current': 'temperature_2m,weather_code,wind_speed_10m',
        'daily': 'weather_code,temperature_2m_min,temperature_2m_max,precipitation_probability_max'}))
    now, days = data['current'], data['daily']
    lines = [f"{place['name']}, maintenant : {now['temperature_2m']} °C, {sky(now['weather_code'])}, "
             f"vent {now['wind_speed_10m']} km/h"]
    for i, name in enumerate(["aujourd'hui", 'demain', 'après-demain', 'dans trois jours']):
        lines.append(f"{name} ({days['time'][i]}) : {sky(days['weather_code'][i])}, de "
                     f"{days['temperature_2m_min'][i]} à {days['temperature_2m_max'][i]} °C, "
                     f"risque de pluie {days['precipitation_probability_max'][i]} %")
    return '\n'.join(lines)


def sky(code):
    for limit, name in ((0, 'ciel dégagé'), (2, 'peu nuageux'), (3, 'couvert'), (48, 'brouillard'),
                        (57, 'bruine'), (67, 'pluie'), (77, 'neige'), (82, 'averses'), (86, 'averses de neige')):
        if code <= limit:
            return name
    return 'orage'


def wikipedia(sujet):
    data = fetch('https://fr.wikipedia.org/w/api.php?' + urllib.parse.urlencode({
        'action': 'query', 'format': 'json', 'generator': 'search', 'gsrsearch': sujet, 'gsrlimit': 2,
        'prop': 'extracts', 'exintro': 1, 'explaintext': 1, 'exlimit': 2}))
    pages = sorted(data.get('query', {}).get('pages', {}).values(), key=lambda p: p['index'])
    return '\n\n'.join(f"{p['title']} : {p.get('extract', '')[:900]}" for p in pages) or 'Rien trouvé.'


def search(method, query, **options):
    """DuckDuckGo et consorts répondent parfois « rien » à tort : trois essais."""
    for attempt in range(3):
        try:
            return getattr(DDGS(timeout=6), method)(query, region='fr-fr', **options)
        except Exception:
            if attempt == 2:
                raise
            time.sleep(0.5)


def recherche_web(question):
    found = search('text', question, max_results=4)
    return '\n\n'.join(f"{r['title']} : {r['body'][:600]}" for r in found) or 'Rien trouvé.'


def actualites(sujet):
    found = search('news', sujet, timelimit='w', max_results=5)
    return '\n\n'.join(f"{r.get('date', '')[:10]} {r['title']} : {r['body'][:400]}" for r in found) or 'Rien trouvé.'


def describe(function, text, argument):
    return {'type': 'function', 'function': {'name': function.__name__, 'description': text, 'parameters': {
        'type': 'object', 'required': [argument], 'properties': {argument: {'type': 'string'}}}}}


def available():
    found = {meteo: describe(meteo, "Météo actuelle et prévisions d'une ville.", 'ville'),
             wikipedia: describe(wikipedia, 'Encyclopédie : personnes, lieux, notions, histoire.', 'sujet')}
    if WEB:
        found[recherche_web] = describe(recherche_web, 'Recherche sur internet : faits récents, prix, résultats, '
                                        'tout ce qui peut avoir changé.', 'question')
        found[actualites] = describe(actualites, "Nouvelles de la semaine sur un sujet.", 'sujet')
    return {f.__name__: (f, text) for f, text in found.items()}


def call(name, arguments):
    """Le résultat, ou l'erreur en clair pour que le modèle le dise."""
    entry = available().get(name)
    if not entry:
        return 'Outil inconnu.'
    try:
        return entry[0](**arguments)
    except urllib.error.HTTPError as error:
        return f'La consultation a échoué (erreur {error.code}).'
    except Exception as error:
        return f'La consultation a échoué ({type(error).__name__}).'
