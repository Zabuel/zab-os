import re

ABOUT = 'Aventura: cuéntame una aventura en la que yo sea el héroe (de piratas, en el espacio).'
THEMES = ('un bosque mágico', 'una nave espacial', 'un castillo pirata', 'un templo olvidado en la selva',
          'un pueblo nevado donde los animales hablan', 'una ciudad en el fondo del mar')
ASKS = re.compile(r"\b(?:aventura (?:en (?:la )?que (?:soy|eres|seas?|sea) el h[eé]roe)|"
                  r"(?:cu[eé]nta(?:me)?|empieza|inicia|comienza|juguemos|jugar|haz)\w*(?: a)? (?:una |la )aventura)"
                  r"(?:\W+(?P<theme>(?:de|en|con|sobre|entre|bajo)\b[^.!?]{2,60}))?", re.I)
STOP = re.compile(r"^\W*(?:(?:vale|oye|pixel)\W+)*(?:stop|para|d[eé]jalo|basta|fin|terminar|salir)"
                  r"(?:\W+(?:la aventura|la historia|el juego|pixel|gracias|ya))*\W*$", re.I)
RULES = ("Eres Pixel y diriges, de viva voz, una aventura en la que quien escucha es el héroe. Tema: {theme}. "
         "Habla un español sencillo, en presente, y tutea al héroe. Cada respuesta: como máximo 3 frases cortas para la "
         "escena y después exactamente dos opciones, así: «Puedes ... o ... . ¿Qué haces?». Decide desde el principio una "
         "meta clara (un tesoro, alguien a quien salvar) y uno o dos personajes, y mantenlos hasta el final. Respeta todo "
         "lo que ha pasado: lugares, nombres, objetos. El héroe solo tiene los objetos de la bolsa: si nombra otro, di que "
         "no lo tiene. Si su respuesta se sale de la historia o es imposible, dilo en una frase y retoma la escena. Sin "
         "listas, sin títulos, sin emoticonos. La aventura dura {turns} turnos: en el último, cuenta el final en 4 frases, "
         "sin proponer opciones, y termina con «Fin.» Después de tu respuesta, añade siempre una última línea «BOLSA:» "
         "seguida de los objetos que el héroe lleva de verdad, o «BOLSA: nada».")
MOVE = re.compile(r"^\W*(?:(?:vale|bueno|pues|entonces|eh)\W+)*(?:yo\b|me\b|voy\b|vamos\b|quiero\b|(?:la )?(?:primera|segunda)\b|"
                  r"(?:el )?(?:primero|segundo)\b|(?:la )?opci[oó]n\b|\w+o\s+(?:el|la|los|las|a|al|con|hacia|por|un|una)\b)", re.I)
BAG = re.compile(r'\**\bBOLSA\s*:\s*(.*)', re.I | re.S)
NOTHING = 'nada'
STOPPED = 'Vale, dejamos aquí la aventura.'


def theme(said):
    return f'una historia {said}'


def rules(theme, turns):
    return RULES.format(theme=theme, turns=turns)


def opening(turns):
    return f'Empieza la aventura. (turno 1 de {turns})'


def step(move, turn, turns, bag):
    note = 'último turno: cuenta el final' if turn >= turns else f'turno {turn} de {turns}'
    return f'{move} ({note}; bolsa del héroe: {bag})'
