GEOCODING = 'es'
WIKIPEDIA = 'es'
REGION = 'es-es'
NOTHING = 'No se ha encontrado nada.'
UNKNOWN_TOOL = 'Herramienta desconocida.'
DESCRIPTIONS = {
    'meteo': 'Tiempo actual y previsión de una ciudad.',
    'wikipedia': 'Enciclopedia: personas, lugares, conceptos, historia.',
    'recherche_web': 'Búsqueda en internet: hechos recientes, precios, resultados, todo lo que puede haber cambiado.',
    'actualites': 'Noticias de la semana sobre un tema.',
}
DAYS = ['hoy', 'mañana', 'pasado mañana', 'dentro de tres días']
STORM = 'tormenta'
SKIES = [(0, 'cielo despejado'), (2, 'poco nublado'), (3, 'cubierto'), (48, 'niebla'),
         (57, 'llovizna'), (67, 'lluvia'), (77, 'nieve'), (82, 'chubascos'), (86, 'chubascos de nieve')]


def unknown_city(city):
    return f'Ciudad desconocida: {city}'


def current(place, temperature, sky, wind):
    return f'{place}, ahora: {temperature} °C, {sky}, viento {wind} km/h'


def day(name, date, sky, low, high, rain):
    return f'{name} ({date}): {sky}, de {low} a {high} °C, probabilidad de lluvia {rain} %'


def failed_http(code):
    return f'La consulta ha fallado (error {code}).'


def failed(kind):
    return f'La consulta ha fallado ({kind}).'
