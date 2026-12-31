GEOCODING = 'de'
WIKIPEDIA = 'de'
REGION = 'de-de'
NOTHING = 'Nichts gefunden.'
UNKNOWN_TOOL = 'Unbekanntes Werkzeug.'
DESCRIPTIONS = {
    'meteo': 'Aktuelles Wetter und Vorhersage für eine Stadt.',
    'wikipedia': 'Lexikon: Personen, Orte, Begriffe, Geschichte.',
    'recherche_web': 'Websuche: neue Fakten, Preise, Ergebnisse, alles, was sich geändert haben kann.',
    'actualites': 'Nachrichten der Woche zu einem Thema.',
}
DAYS = ['heute', 'morgen', 'übermorgen', 'in drei Tagen']
STORM = 'Gewitter'
SKIES = [(0, 'klarer Himmel'), (2, 'leicht bewölkt'), (3, 'bedeckt'), (48, 'Nebel'),
         (57, 'Nieselregen'), (67, 'Regen'), (77, 'Schnee'), (82, 'Schauer'), (86, 'Schneeschauer')]


def unknown_city(city):
    return f'Unbekannte Stadt: {city}'


def current(place, temperature, sky, wind):
    return f'{place}, jetzt: {temperature} °C, {sky}, Wind {wind} km/h'


def day(name, date, sky, low, high, rain):
    return f'{name} ({date}): {sky}, {low} bis {high} °C, Regenwahrscheinlichkeit {rain} %'


def failed_http(code):
    return f'Die Abfrage ist fehlgeschlagen (Fehler {code}).'


def failed(kind):
    return f'Die Abfrage ist fehlgeschlagen ({kind}).'
