import re

ABOUT = 'Fuentes de noticias: lee mis noticias.'
READ = re.compile(r"\bl[eé]e(?:me)? mis (?:noticias|fuentes|titulares)\b", re.I)
GOING = 'Vale, leo tus fuentes.'
HEADLINES = 'Estos son los últimos titulares.'
NOTHING = 'No hay titulares que leer.'
