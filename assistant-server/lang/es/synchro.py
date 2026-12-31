import re

ABOUT = 'Google Calendar: sincroniza mi calendario de Google.'
VERB = r"\b(?:sincroniza\w*|importa|actualiza|trae)\b"
WHAT = r"\b(?:google|agenda|calendario)\b"
ASKS = re.compile(rf"{VERB}.*{WHAT}|\bsincroniza\w*\b.*\bgoogle\b", re.I)
NOTE = re.compile(r"\b(apunta|anota|recuerda|recu[eé]rdame)\b", re.I)
GOING = 'Voy a buscar tus citas en Google.'
ERRORS = {'address': 'No he recibido la dirección de tu agenda. Pégala en el PC y vuelve a pedírmelo.',
          'refused': 'Google rechaza esa dirección. Pídemelo otra vez para pegar una nueva.',
          'internet': 'No consigo leer tu calendario de Google.',
          'library': 'Falta una biblioteca en el PC: vuelve a ejecutar install punto bat.',
          'card': 'No he podido escribir el calendario en la tarjeta.',
          'pc': 'No he recibido todas las citas.'}
ADDRESS = 'He abierto una ventana en el PC: pega ahí la dirección secreta de tu agenda y guarda.'


def received(count):
    return f'He recibido {count} citas. Las guardo en tu calendario.'


def done(shown, left):
    more = f' {left} citas lejanas no han cabido.' if left else ''
    return f'Sincronizado: {shown} citas de Google se ven en la aplicación Calendario.{more}'
