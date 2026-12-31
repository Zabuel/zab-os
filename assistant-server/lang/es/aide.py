import re

ASKS = re.compile(r"\bqu[eé] (?:sabes|puedes) hacer\W*(?:por m[ií])?\W*$|\bpara qu[eé] sirves\b|"
                  r"\b(?:tus|lista de tus) (?:habilidades|funciones|capacidades|talentos)\b", re.I)
TOOLS = {'meteo': 'El tiempo.', 'wikipedia': 'Wikipedia.', 'recherche_web': 'Búsqueda: busca en internet.',
         'actualites': 'Las noticias.'}
INTRO = ['Esto es lo que sé hacer.', 'Charlar contigo, responder a tus preguntas y decirte la fecha y la hora.']
