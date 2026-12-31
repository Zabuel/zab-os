import re

from .numbers import to_digits

ABOUT = 'Temporizador: pon un temporizador de diez minutos.'
ASKS = re.compile(r"\b(temporizador|cuenta atr[aá]s|cron[oó]metro)\b|\b(?:av[ií]same|recu[eé]rdame|despi[eé]rtame|d[ií]me(?:lo)?) "
                  r"(?:en|dentro de)\b", re.I)
LEFT = re.compile(r"\b(cu[aá]nto (?:tiempo )?(?:queda|falta)|quedan?|restan?)\b", re.I)
STOP = re.compile(r"\b(cancela\w*|anula\w*|det[eé]n\w*|quita\w*|borra\w*|apaga\w*)\b|^\W*(?:(?:vale|oye|pixel)\W+)*(?:para|parar)\b", re.I)


def seconds(text):
    text = text.lower()
    text = re.sub(r'\b(?:un )?cuarto de hora\b', '15 minutos', text)
    text = re.sub(r'\bmedia hora\b', '30 minutos', text)
    text = to_digits(text, r'horas?|minutos?|segundos?')
    text = re.sub(r'(\d+) (horas?|minutos?) y medi[oa]', lambda m: f"{m[1]} {m[2]} 30 "
                  f"{'minutos' if m[2].startswith('h') else 'segundos'}", text)
    text = re.sub(r'(\d+) horas? y cuarto\b', r'\1 horas 15 minutos', text)
    total = 0
    for value, unit, rest in re.findall(r'(\d+)\s*(horas?\b|h(?![a-zé])|minutos?\b|min(?![a-zé])|segundos?\b|seg(?![a-zé]))'
                                        r'(?:\s*(?:y )?(\d+)\b(?!\s*[hms]))?', text):
        scale = 3600 if unit.startswith('h') else 60 if unit.startswith('min') else 1
        total += int(value) * scale + (int(rest) * scale // 60 if rest else 0)
    return total


def spell(total):
    hours, minutes, secs = total // 3600, total % 3600 // 60, total % 60
    parts = [f'{n} {name}{"s" if n > 1 else ""}' for n, name in
             ((hours, 'hora'), (minutes, 'minuto'), (secs, 'segundo')) if n]
    return ' y '.join(parts) or '0 segundos'


AT_A_TIME = re.compile(r"\ba (?:las? \w+|mediod[ií]a|medianoche)\b|pomodoro", re.I)
UNNAMED_LEFT = re.compile(r"queda|falta|tiempo", re.I)
UNKNOWN = 'No he entendido cuánto tiempo poner.'
NONE, CANCELLED = 'No hay ningún temporizador en marcha.', 'Vale, temporizador cancelado.'
TOOL = 'Inicia, consulta o cancela el temporizador del Cardputer. El asistente avisa él solo.'
MINUTES = 'duración, para iniciar'


def started(duration):
    return f'¡En marcha: {duration}!'


def remaining(duration):
    return f'Quedan {duration}.'


def reminder(left, total):
    if not left:
        return f'¡Se acabó! El temporizador de {spell(total)} ha terminado.'
    if left == 300:
        return 'Solo quedan 5 minutos.'
    return '¡Solo queda un minuto!' if left == 60 else f'Quedan {spell(left)}.'
