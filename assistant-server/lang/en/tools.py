"""Ce qui dépend de la langue dans tools.py."""
GEOCODING = 'en'
WIKIPEDIA = 'en'
REGION = 'us-en'
NOTHING = 'Nothing found.'
UNKNOWN_TOOL = 'Unknown tool.'
DESCRIPTIONS = {
    'meteo': 'Current weather and forecast for a city.',
    'wikipedia': 'Encyclopaedia: people, places, concepts, history.',
    'recherche_web': 'Web search: recent facts, prices, results, anything that may have changed.',
    'actualites': "This week's news on a subject.",
}
DAYS = ['today', 'tomorrow', 'the day after tomorrow', 'in three days']
STORM = 'thunderstorm'
SKIES = [(0, 'clear sky'), (2, 'partly cloudy'), (3, 'overcast'), (48, 'fog'),
         (57, 'drizzle'), (67, 'rain'), (77, 'snow'), (82, 'showers'), (86, 'snow showers')]


def unknown_city(city):
    return f'Unknown city: {city}'


def current(place, temperature, sky, wind):
    return f'{place}, now: {temperature} °C, {sky}, wind {wind} km/h'


def day(name, date, sky, low, high, rain):
    return f'{name} ({date}): {sky}, {low} to {high} °C, chance of rain {rain} %'


def failed_http(code):
    return f'The lookup failed (error {code}).'


def failed(kind):
    return f'The lookup failed ({kind}).'
