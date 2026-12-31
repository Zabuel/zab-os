import re

ASKS = re.compile(r"\bwas (?:kannst du(?: alles)?(?: für mich)?(?: tun| machen)?)\W*$|\bwas kannst du alles\b|"
                  r"\b(?:deine|liste deiner) (?:fähigkeiten|funktionen|talente)\b", re.I)
TOOLS = {'meteo': 'Das Wetter.', 'wikipedia': 'Wikipedia.', 'recherche_web': 'Suche: ich schaue im Internet nach.',
         'actualites': 'Die Nachrichten.'}
INTRO = ['Das kann ich.', 'Mit dir plaudern, deine Fragen beantworten und dir Datum und Uhrzeit sagen.']
