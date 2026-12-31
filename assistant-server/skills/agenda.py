"""Le calendrier du Cardputer (application Calendar). Il envoie les évènements à venir avec chaque
question ; on lui renvoie l'ajout ou la suppression à faire."""
import re
import unicodedata
from datetime import date, timedelta

import lang

from . import Result

PRIORITY = 2  # avant la mémoire et les notes


def words(text):
    own = getattr(lang.of(__name__), 'tokens', None)
    if own:
        return own(text)
    plain = ''.join(c for c in unicodedata.normalize('NFD', text.lower()) if not unicodedata.combining(c))
    small = lang.of(__name__).SMALL
    return {w for w in re.findall(r'[a-z0-9]+', plain) if w not in small}


def when(found, today, yearly=False):
    """La date désignée, ou None si elle n'existe pas."""
    if found.day:
        try:
            if found.year:
                return date(found.year, found.month, found.day)
            if yearly and (found.month, found.day) == (2, 29):
                return date(2028, 2, 29)
            wanted = date(today.year, found.month, found.day)
            return wanted if wanted >= today else date(today.year + 1, found.month, found.day)
        except ValueError:
            return None
    if found.offset is not None:
        return today + timedelta(days=found.offset)
    if found.weekday is not None:
        return today + timedelta(days=(found.weekday - today.weekday()) % 7 or 7)
    return today + timedelta(days=found.later)


def on(events, day):
    """Les évènements de ce jour-là, les anniversaires revenant chaque année."""
    return [e for e in events if (e['date'][5:] == f'{day:%m-%d}' if e['yearly'] else e['date'] == f'{day:%Y-%m-%d}')]


def next_date(event, today):
    wanted = date.fromisoformat(event['date'])
    if not event['yearly']:
        return wanted
    for year in (today.year, today.year + 1):
        try:
            found = wanted.replace(year=year)
        except ValueError:  # 29 février
            found = date(year, 2, 28)
        if found >= today:
            return found


def said(event):
    if not event['time']:
        return event['name']
    hour, minutes = map(int, event['time'].split(':'))
    return lang.of(__name__).timed(event['name'], hour, minutes)


def planning(events, start, end, label):
    say = lang.of(__name__)
    found = []
    for event in events:
        day = next_date(event, start)
        if start <= day <= end:
            found.append((day, event['time'], event))
    found.sort(key=lambda f: f[:2])
    until = getattr(events, 'until', None)
    partial = until is not None and end >= until
    if not found:
        if partial:
            return Result(say.beyond(until), 'pensif')
        return Result(say.nothing(label), 'neutre')
    lines = [f'{say.weekday_label(day)} : {said(event)}' for day, _, event in found[:10]]
    return Result(say.plan(label, lines, max(0, len(found) - 10), until if partial else None), 'joie')


def upcoming(events, today):
    """La phrase du briefing : les sept prochains jours, dite telle quelle."""
    say = lang.of(__name__)
    end = today + timedelta(days=7)
    if not any(today <= next_date(e, today) <= end for e in events):
        return say.NOTHING_WEEK
    return planning(events, today, end, say.NEXT_SEVEN).reply


class Events(list):
    until = None  # dernier jour connu quand le Cardputer n'a pas tout envoyé


def parse(header):
    """« id;AAAA-MM-JJ;HH:MM;0 ou 1;nom » par ligne. « #cut;AAAA-MM-JJ » : la liste s'arrête là."""
    events = Events()
    for line in header.splitlines():
        parts = line.split(';', 4)
        if parts[0] == '#cut' and len(parts) == 2:
            events.until = date.fromisoformat(parts[1])
        if len(parts) == 5 and parts[0].isdigit():
            events.append({'id': int(parts[0]), 'date': parts[1], 'time': parts[2], 'yearly': parts[3] == '1',
                           'name': parts[4]})
    return events


def name_of(text, found, time):
    """Ce qui reste une fois retirés l'ordre, la date et l'heure."""
    for part in sorted([p for p in (found, time) if p], key=lambda p: -p.start):
        text = text[:part.start] + ' ' + text[part.end:]
    return lang.of(__name__).name_of(text)


def handle(question, state):
    say = lang.of(__name__)
    text = say.digits(question.replace('’', "'"))
    events = state.get('calendar')
    today = date.today()
    if say.KEYWORD.search(text) or say.REMINDS.search(text) or say.ASKS.search(text):
        text = say.digits(say.with_month(text, today))  # « le premier » devient « le 1er »
    found = say.find_date(text)
    time = say.find_time(text)
    keyword = say.KEYWORD.search(text)

    until = getattr(events, 'until', None)  # au-delà, la liste reçue est incomplète
    beyond = say.beyond(until) if until else ''
    asked = say.WHEN.search(text)
    if asked and events is not None:
        wanted = words(asked[1])
        matches = sorted((e for e in events if wanted and wanted <= words(e['name'])), key=lambda e: next_date(e, today))
        if matches:
            return Result(say.matched(matches[0]['name'], next_date(matches[0], today)), 'joie')
        return Result(beyond or say.NOT_FOUND, 'pensif') if keyword else None

    # « qu'est-ce que j'ai » seul ne suffit pas : il faut parler du calendrier, d'un jour ou de la semaine
    wanted_period = say.period(text, today)
    ours = (keyword or found or wanted_period or say.PLANNED.search(text)) and not say.ELSEWHERE.search(text)
    # « mon planning », « le planning de mars » : la semaine en cours si rien n'est précisé
    if say.PLANNING.search(text) and not (say.ADD.search(text) and not say.ASKS.search(text)) and not say.DELETE.search(text):
        if events is None:
            return Result(say.UNREADABLE, 'triste')
        if found and not wanted_period:
            day = when(found, today)
            return planning(events, day, day, say.day_label(day)) if day else Result(say.NO_SUCH_DATE, 'pensif')
        monday = today - timedelta(days=today.weekday())
        return planning(events, *(wanted_period or (today, monday + timedelta(days=6), say.THIS_WEEK)))
    if say.ASKS.search(text) and ours and not say.ADD.search(text):
        if events is None:
            return Result(say.UNREADABLE, 'triste')
        if wanted_period and not found and not say.BIRTHDAYS.search(text):
            return planning(events, *wanted_period)
        if found:
            day = when(found, today)
            here = on(events, day) if day else []
            label = say.day_label(day) if day else say.THAT_DAY
            if not here and day and until and day >= until:
                return Result(beyond, 'pensif')
            return Result(say.on_day(label, list(map(said, here))), 'joie')
        coming = sorted((e for e in events if 0 <= (next_date(e, today) - today).days <= 60),
                        key=lambda e: next_date(e, today))
        if say.BIRTHDAYS.search(text):
            coming = sorted((e for e in events if e['yearly']), key=lambda e: next_date(e, today))
        if not coming:
            return Result(beyond or say.EMPTY, 'neutre')
        return Result(say.coming([(next_date(e, today), said(e)) for e in coming[:5]]), 'joie')

    if say.DELETE.search(text) and keyword:
        wanted = words(say.without_dates(text))
        matches = [e for e in events or [] if wanted and wanted <= words(e['name'])]
        if not matches:
            return Result(say.NOT_FOUND, 'pensif')
        return Result(say.deleted(matches[0]['name']), 'neutre', order=f"unevent={matches[0]['id']}")

    if not (say.ADD.search(text) or say.STATES.search(text)) or text.rstrip().endswith('?') and not say.ADD.search(text):
        return None
    # Aujourd'hui et demain à une heure précise restent des rappels sonores
    remind = bool(say.REMINDS.search(text))
    if remind and (not found or found.offset in (0, 1)) and not keyword:
        return None
    if not found:  # pas de date reconnue : on le dit, plutôt que de le ranger dans la mémoire des objets
        return Result(say.UNKNOWN_DATE, 'pensif') if keyword else None
    if not (keyword or found.month or remind):  # sans mot du calendrier, il faut un mois
        return None  # « note que la réunion est jeudi » reste une note
    birthday = bool(say.BIRTHDAY.search(text))
    day = when(found, today, birthday)
    if not day:
        return Result(say.NO_SUCH_DATE, 'pensif')
    name = name_of(text, found, time)
    if not name:
        return None
    name = name[0].upper() + name[1:]
    clock = f'{time.hour:02d}:{time.minutes:02d}' if time and time.hour < 24 and time.minutes < 60 else ''
    for event in events or []:
        if words(event['name']) == words(name) and birthday and event['yearly']:
            return Result(say.already(next_date(event, today)), 'neutre')
    later = say.BRIEFED if remind else ''
    return Result(say.added(name, day) + later, 'joie', order=f'event={day:%Y-%m-%d};{clock};{int(birthday)};{name}')
