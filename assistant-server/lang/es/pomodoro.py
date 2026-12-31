import re

ABOUT = 'Pomodoro: inicia un pomodoro.'
YES = re.compile(r"\b(s[ií]|vale|claro|sigo|seguimos|venga|vamos|ok|de acuerdo)\b", re.I)
NO = re.compile(r"\b(no|basta|stop|terminado)\b|^\W*para\b", re.I)
SCOLD = ['¡Eh! La pausa ha terminado hace rato. ¿Seguimos?', 'Te veo remolonear... ¡A trabajar! ¿Seguimos?',
         '¿Hola? Tu trabajo no se va a hacer solo. ¿Seguimos?']
NAMED = re.compile(r"pomodoro", re.I)
STOPS = re.compile(r"^\W*(?:(?:vale|oye|pixel)\W+)*para\b|\b(det[eé]n|cancela|termina\b|quita)", re.I)
LEFT = re.compile(r"\b(cu[aá]nto|queda|falta)\b", re.I)
STOPPED, NONE, IDLE = 'Vale, pomodoro detenido.', 'No hay ningún pomodoro en marcha.', 'No hay ningún pomodoro en curso.'
START = '¡Allá vamos: 25 minutos de trabajo! Concéntrate.'
AGAIN = 'Muy bien, 25 minutos. ¡A trabajar!'
BREAK_OVER = 'La pausa ha terminado. ¿Seguimos?'
GIVE_UP = 'Bueno, como no contestas, detengo el pomodoro.'


def left(minutes, working):
    return f"Quedan {minutes} minutos de {'trabajo' if working else 'pausa'}."


def rest(done, minutes):
    return f'¡Muy bien! Pomodoro número {done}. Pausa de {minutes} minutos.'
