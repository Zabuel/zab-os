import re
from datetime import date, timedelta

from lang import Date, Time

from .numbers import NAMES
from .times import CLOCK, at, digits as clock_digits, read

ABOUT = 'Calendario: mi agenda, o recuerda el cumpleaños de María el 3 de marzo.'
MONTHS = ['enero', 'febrero', 'marzo', 'abril', 'mayo', 'junio', 'julio', 'agosto', 'septiembre', 'octubre', 'noviembre',
          'diciembre']
DAYS = ['lunes', 'martes', 'miércoles', 'jueves', 'viernes', 'sábado', 'domingo']
PLAIN_DAYS = ['lunes', 'martes', 'miercoles', 'jueves', 'viernes', 'sabado', 'domingo']
M = '|'.join(MONTHS)
D = '|'.join(DAYS + ['miercoles', 'sabado'])
KEYWORD = re.compile(r"\b(cumpleaños|citas?|calendario|agenda|planning)\b", re.I)
DATE = re.compile(rf"\b(?:el |para el )?(?P<day1>\d{{1,2}}|primero) de (?P<month1>{M})\b(?: (?:de |del )?(?P<year1>\d{{4}}))?|"
                  r"\b(?:el )?(?P<day2>\d{1,2})/(?P<month2>\d{1,2})(?:/(?P<year2>\d{4}))?\b|"
                  r"(?<!de la )(?<!por la )\b(?P<near>pasado mañana|mañana|hoy|esta noche)\b|"
                  rf"\b(?:el |este |el próximo )?(?P<weekday>{D})\b(?: que viene)?|"
                  r"\b(?:en|dentro de) (?P<later>\d{1,3}|un|dos|tres|cuatro|cinco) d[ií]as?\b", re.I)
TIME = re.compile(CLOCK, re.I)
ADD = re.compile(r"\b(recuerda|recu[eé]rdame|apunta|anota|añade|agrega|guarda|pon)\b", re.I)
REMINDS = re.compile(r"\brecu[eé]rdame\b", re.I)
STATES = re.compile(r"^\W*(?:el |mi )?cumpleaños de .+?\b(?:es|cae)\b", re.I)
DELETE = re.compile(r"\b(borra|elimina|cancela|anula|quita|suprime)\b", re.I)
ASKS = re.compile(r"(\bqu[eé] (?:tengo|tenemos)\b(?! que\b| para (?:cenar|comer))|\bqu[eé] hay (?:para |en (?:mi|el) (?:agenda|calendario))|"
                  r"\bqu[eé] hay (?:hoy|mañana|el \w+)|\bmis citas\b|\bmi agenda\b|\bmi calendario\b|\bmis cumpleaños\b)", re.I)
WHEN = re.compile(r"\b(?:cu[aá]ndo (?:es|cae|tengo)|qu[eé] d[ií]a es(?!\s+(?:hoy|mañana)\b))\s+(.+)", re.I)
WORD_DAYS = '|'.join(sorted((n for n, v in NAMES.items() if 1 <= v <= 31), key=len, reverse=True))


def digits(text):
    """« el doce de abril » -> « el 12 de abril » ; « a las siete » -> « a las 7 »."""
    text = re.sub(rf"\b({WORD_DAYS})(?= de (?:{M})\b)", lambda m: str(NAMES[m[1].lower()]), text, flags=re.I)
    return clock_digits(text)


DAY_ONLY = re.compile(rf"\bel (?:d[ií]a )?([12]?\d|3[01])\b(?![\d/%:.]|\s*(?:de (?:{M})|por ciento|horas?))", re.I)


def with_month(text, today):
    found = DAY_ONLY.search(text)
    if not found:
        return text
    number = int(found[1])
    for ahead in range(3):
        year, month = divmod(today.year * 12 + today.month - 1 + ahead, 12)
        try:
            if date(year, month + 1, number) >= today:
                return f'{text[:found.end()]} de {MONTHS[month]}{text[found.end():]}'
        except ValueError:
            pass
    return text


# Sin acentos: es así como se comparan los nombres
SMALL = {'el', 'la', 'los', 'las', 'un', 'una', 'de', 'del', 'mi', 'mis', 'con', 'a', 'al', 'en', 'es', 'cita', 'cumpleanos',
         'evento', 'agenda', 'calendario'}


def find_date(text):
    found = DATE.search(text)
    if not found:
        return None
    where = found.span()
    for n in '12':
        day = found[f'day{n}']
        if day:
            month = found[f'month{n}'].lower()
            return Date(*where, day=1 if day.lower() == 'primero' else int(day), year=int(found[f'year{n}'] or 0),
                        month=int(month) if month.isdigit() else MONTHS.index(month) + 1)
    near = (found['near'] or '').lower()
    if near:
        return Date(*where, offset=2 if near.startswith('pasado') else 1 if near == 'mañana' else 0)
    if found['weekday']:
        day = found['weekday'].lower().replace('é', 'e').replace('á', 'a')
        return Date(*where, weekday=PLAIN_DAYS.index(day))
    later = found['later'].lower()
    return Date(*where, later={'un': 1, 'dos': 2, 'tres': 3, 'cuatro': 4, 'cinco': 5}.get(later) or int(later))


def find_time(text):
    found = TIME.search(text)
    clock = found and read(found, text)
    if not clock:
        return None
    hour, minutes, exact = clock
    if not exact and hour <= 6:  # « dentista a las 3 » : por la tarde
        hour += 12
    return Time(*found.span(), hour, minutes)


def without_dates(text):
    return DELETE.sub(' ', DATE.sub(' ', text))


def spelled(day):
    return f'{day.day} de {MONTHS[day.month - 1]}'


def day_label(day):
    return f'el {spelled(day)}'


def weekday_label(day):
    return f'{DAYS[day.weekday()]} {spelled(day)}'


def timed(name, hour, minutes):
    return f'{name} {at(hour, minutes)}'


PLANNING = re.compile(r"\b(?:mi|la) (?:agenda|planning|planificación)\b|\bmi horario\b", re.I)
MONTH = re.compile(rf"(?<!\d )\b(?:de|en|para|durante) ({M})\b", re.I)


def period(text, today):
    monday = today - timedelta(days=today.weekday())
    if re.search(r'\bsemana que viene\b|\bpr[oó]xima semana\b', text, re.I):
        return monday + timedelta(days=7), monday + timedelta(days=13), 'la semana que viene'
    if re.search(r'\bsemana\b', text, re.I):
        return today, monday + timedelta(days=6), 'de esta semana'
    year, month = today.year, today.month
    named = MONTH.search(text)
    if re.search(r'\bmes que viene\b|\bpr[oó]ximo mes\b', text, re.I):
        year, month = (year + 1, 1) if month == 12 else (year, month + 1)
        label = 'el mes que viene'
    elif named:
        month = MONTHS.index(named[1].lower()) + 1
        year += month < today.month
        label = f'en {named[1].lower()}'
    elif re.search(r'\beste mes\b|\bdel mes\b', text, re.I):
        label = 'este mes'
    else:
        return None
    first = date(year, month, 1)
    end = (first + timedelta(days=32)).replace(day=1) - timedelta(days=1)
    return max(today, first), end, label


PLANNED = re.compile(r"\b(previsto|planeado)\b", re.I)
ELSEWHERE = re.compile(r"\b(recordatorios?|lista|notas?|compra|tele|televisión|noticias|tiempo|cena|comida|cine|menú|radio|"
                       r"internet|mente)\b", re.I)
BIRTHDAYS = re.compile(r"\b(mis|los) cumpleaños\b", re.I)
BIRTHDAY = re.compile(r"\bcumpleaños\b", re.I)
THIS_WEEK = 'de esta semana'
NEXT_SEVEN = 'de los próximos siete días'
NOTHING_WEEK = 'No hay nada en el calendario en los próximos siete días.'
NOT_FOUND = 'No encuentro eso en el calendario.'
UNREADABLE = 'No consigo leer tu calendario.'
NO_SUCH_DATE = 'Esa fecha no existe.'
EMPTY = 'No hay nada previsto en el calendario.'
UNKNOWN_DATE = 'No he entendido la fecha. Repítelo todo con el día, por ejemplo: el 31 a las 8 y cuarto.'
BRIEFED = ' Te lo diré en el resumen de ese día.'
THAT_DAY = 'ese día'


def beyond(until):
    return f'Solo veo tu calendario hasta el {spelled(until)}: mira en la aplicación.'


def nothing(label):
    return f'No hay nada previsto {label}.'


def plan(label, lines, others, until):
    more = f' Y {others} más.' if others else ''
    if until:
        more += f' No veo más allá del {spelled(until)}.'
    return f'Tu agenda {label}: ' + ' ; '.join(lines) + '.' + more


def matched(name, day):
    return f'{name}: el {spelled(day)}.'


def on_day(label, said):
    return f"{label[0].upper()}{label[1:]}: {', '.join(said)}." if said else nothing(label)


def coming(entries):
    return 'Aquí tienes: ' + ' ; '.join(f'el {spelled(day)}, {said}' for day, said in entries) + '.'


def deleted(name):
    return f'Borrado: {name}.'


def already(day):
    return f'Ya está en el calendario, el {spelled(day)}.'


def added(name, day):
    return f'Apuntado en el calendario: {name}, el {spelled(day)}.'


def name_of(text):
    text = re.sub(r"\b(?:en|a) (?:mi |el |la )?(?:calendario|agenda)\b", ' ', text, flags=re.I)
    text = re.sub(r"\b(?:de|por) la (?:mañana|tarde|noche)\b", ' ', text, flags=re.I)
    text = re.sub(r"^.*?\b(?:recu[eé]rdame|recuerda|apunta|anota|añade|agrega|guarda|pon)\b", ' ', text, flags=re.I)
    text = ' '.join(text.split()).strip(' .!?¿¡,:;')
    text = re.sub(r"^(?:(?:que|tengo|hay|un|una|el|la|mi)\s+)+", '', text, flags=re.I)
    text = re.sub(r"(?:\s*\b(?:es|cae|será|el|a|en|para)\b)+\s*$", '', text, flags=re.I)
    return text.replace(';', ',').strip(' .!?,:')[:60]
