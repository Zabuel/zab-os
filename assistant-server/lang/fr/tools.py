"""Ce qui dépend de la langue dans tools.py."""
GEOCODING = 'fr'
WIKIPEDIA = 'fr'
REGION = 'fr-fr'
NOTHING = 'Rien trouvé.'
UNKNOWN_TOOL = 'Outil inconnu.'
DESCRIPTIONS = {
    'meteo': "Météo actuelle et prévisions d'une ville.",
    'wikipedia': 'Encyclopédie : personnes, lieux, notions, histoire.',
    'recherche_web': 'Recherche sur internet : faits récents, prix, résultats, tout ce qui peut avoir changé.',
    'actualites': "Nouvelles de la semaine sur un sujet.",
}
DAYS = ["aujourd'hui", 'demain', 'après-demain', 'dans trois jours']
STORM = 'orage'
SKIES = [(0, 'ciel dégagé'), (2, 'peu nuageux'), (3, 'couvert'), (48, 'brouillard'),
         (57, 'bruine'), (67, 'pluie'), (77, 'neige'), (82, 'averses'), (86, 'averses de neige')]


def unknown_city(city):
    return f'Ville inconnue : {city}'


def current(place, temperature, sky, wind):
    return f"{place}, maintenant : {temperature} °C, {sky}, vent {wind} km/h"


def day(name, date, sky, low, high, rain):
    return f"{name} ({date}) : {sky}, de {low} à {high} °C, risque de pluie {rain} %"


def failed_http(code):
    return f'La consultation a échoué (erreur {code}).'


def failed(kind):
    return f'La consultation a échoué ({kind}).'
