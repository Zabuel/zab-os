"""Le calendrier du Cardputer (application Calendar). Il envoie les évènements à venir avec chaque
question ; on lui renvoie l'ajout ou la suppression à faire."""
import re
import unicodedata
from datetime import date, timedelta

from . import Result, jeux

ABOUT = "Calendrier : mon planning, ou retiens l'anniversaire de Marie le 3 mars."
PRIORITY = 2  # avant la mémoire et les notes
MONTHS = ['janvier', 'février', 'mars', 'avril', 'mai', 'juin', 'juillet', 'août', 'septembre', 'octobre', 'novembre',
          'décembre']
DAYS = ['lundi', 'mardi', 'mercredi', 'jeudi', 'vendredi', 'samedi', 'dimanche']
KEYWORD = re.compile(r"\b(anniversaires?|rendez[- ]vous|rdv|agenda|calendrier|planning)\b", re.I)
DATE = re.compile(r"\b(?:le |au |pour le )?(1er|\d{1,2}) (" + '|'.join(MONTHS) + r")(?: (\d{4}))?|"
                  r"\b(?:le )?(\d{1,2})/(\d{1,2})(?:/(\d{4}))?\b|"
                  r"\b(après[- ]demain|demain|aujourd'hui|ce soir)\b|"
                  r"\b(" + '|'.join(DAYS) + r")(?: prochain)?\b|\bdans (\d{1,3}|un|deux|trois|quatre|cinq) jours?\b", re.I)
TIME = re.compile(r"\b(?:à|a) (midi|\d{1,2} ?(?:h(?:eures?)?|:) ?(\d{2}|et demie|et quart)?)(?![a-zé])", re.I)
ADD = re.compile(r"\b(retiens|retient|souviens[- ]toi|note[rsz]?|ajoute[rsz]?|mets|met|enregistre[rsz]?|rappelle[rsz]?|"
                 r"rappeler|préviens)\b", re.I)
REMINDS = re.compile(r"\b(rappelle[rsz]?|rappeler|préviens)\b", re.I)
STATES = re.compile(r"^\W*(?:l'|mon |ma )?anniversaire (?:de |d')?.+?\b(?:est|c'est|tombe)\b", re.I)
DELETE = re.compile(r"\b(supprime[rsz]?|annule[rsz]?|enlève[rsz]?|efface[rsz]?|retire[rsz]?)\b", re.I)
ASKS = re.compile(r"(qu'?est[- ]ce que (?:j'ai|on a)|qu'ai[- ]je|j'ai quoi|qu'y a[- ]t[- ]il|il y a quoi|quels? sont mes|"
                  r"mes rendez[- ]vous|mon agenda|mon calendrier|mes anniversaires)", re.I)
WHEN = re.compile(r"\b(?:c'est quand|quand (?:est|a lieu|tombe|c'est)|à quelle date est)\s+(.+)", re.I)
# La transcription écrit parfois le jour en lettres : « douze avril », « le premier mai »
SPELLED = {jeux.spelled(n): str(n) for n in range(2, 32)} | {'premier': '1er', 'un': '1er'}
IN_WORDS = re.compile(r"\b(" + '|'.join(sorted(SPELLED, key=len, reverse=True)).replace(' ', '[- ]') +
                      r")(?= (?:" + '|'.join(MONTHS) + r")\b)", re.I)


def digits(text):
    return IN_WORDS.sub(lambda m: SPELLED[m[1].lower().replace('-', ' ')], text)


# « le 31 » sans mois : le prochain 31, seulement quand il est clair qu'on parle du calendrier
DAY_ONLY = re.compile(r"\ble (1er|premier|[12]\d|3[01]|[2-9]|1\d?)(?![\d/%]|\s*(?:h\b|h\d|heures?|:|pour ?cent|" +
                      '|'.join(MONTHS) + r"))\b", re.I)


def with_month(text, today):
    found = DAY_ONLY.search(text)
    if not found:
        return text
    number = 1 if found[1].lower() in ('1er', 'premier') else int(found[1])
    for ahead in range(3):  # tous les mois n'ont pas de 31
        year, month = divmod(today.year * 12 + today.month - 1 + ahead, 12)
        try:
            if date(year, month + 1, number) >= today:
                return f'{text[:found.end()]} {MONTHS[month]}{text[found.end():]}'
        except ValueError:
            pass
    return text


SMALL = {'le', 'la', 'les', 'l', 'un', 'une', 'de', 'd', 'du', 'des', 'mon', 'ma', 'mes', 'chez', 'a', 'au', 'rendez', 'vous',
         'anniversaire', 'evenement', 'agenda', 'calendrier', 'est', 'c'}


def words(text):
    plain = ''.join(c for c in unicodedata.normalize('NFD', text.lower()) if not unicodedata.combining(c))
    return {w for w in re.findall(r'[a-z0-9]+', plain) if w not in SMALL}


def when(found, today, yearly=False):
    """La date désignée, ou None si elle n'existe pas."""
    day, month, year, d2, m2, y2, near, weekday, later = found.groups()
    try:
        if day or d2:
            number = 1 if day == '1er' else int(day or d2)
            month = MONTHS.index(month.lower()) + 1 if day else int(m2)
            year = year or y2
            if year:
                return date(int(year), month, number)
            if yearly and (month, number) == (2, 29):
                return date(2028, 2, 29)
            wanted = date(today.year, month, number)
            return wanted if wanted >= today else date(today.year + 1, month, number)
    except ValueError:
        return None
    if near:
        return today + timedelta(days=2 if near.lower().startswith('après') else 1 if near.lower() == 'demain' else 0)
    if weekday:
        return today + timedelta(days=(DAYS.index(weekday.lower()) - today.weekday()) % 7 or 7)
    count = {'un': 1, 'deux': 2, 'trois': 3, 'quatre': 4, 'cinq': 5}.get(later.lower())
    return today + timedelta(days=count or int(later))


def spelled(day):
    return f"{'premier' if day.day == 1 else day.day} {MONTHS[day.month - 1]}"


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
    return f"{event['name']} à {hour} heures" + (f' {minutes:02d}' if minutes else '')


PLANNING = re.compile(r"\bplan(?:n?ing|n?igne|inning)\b", re.I)  # et ce que la transcription en fait
MONTH = re.compile(r"(?<!\d )(?<!1er )\b(?:de |d'|en |au mois de |au mois d'|pour )(" + '|'.join(MONTHS) + r")\b", re.I)


def period(text, today):
    """(début, fin, comment le dire) de la semaine ou du mois demandé, ou None."""
    monday = today - timedelta(days=today.weekday())
    if re.search(r'\bsemaine prochaine\b|\bprochaine semaine\b', text, re.I):
        return monday + timedelta(days=7), monday + timedelta(days=13), 'la semaine prochaine'
    if re.search(r'\bsemaine\b', text, re.I):
        return today, monday + timedelta(days=6), 'cette semaine'
    year, month, start = today.year, today.month, today
    named = MONTH.search(text)
    if re.search(r'\bmois prochain\b|\bprochain mois\b', text, re.I):
        year, month = (year + 1, 1) if month == 12 else (year, month + 1)
        label = 'le mois prochain'
    elif named:
        month = MONTHS.index(named[1].lower()) + 1
        year += month < today.month
        label = f'en {named[1].lower()}'
    elif re.search(r'\bce mois\b|\bdu mois\b', text, re.I):
        label = 'ce mois-ci'
    else:
        return None
    first = date(year, month, 1)
    start = max(today, first)
    end = (first + timedelta(days=32)).replace(day=1) - timedelta(days=1)
    return start, end, label


def planning(events, start, end, label):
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
            return Result(f"Je ne vois ton calendrier que jusqu'au {spelled(until)} : regarde dans l'application.", 'pensif')
        return Result(f'Rien de prévu {label}.', 'neutre')
    lines = [f'{DAYS[day.weekday()]} {spelled(day)} : {said(event)}' for day, _, event in found[:10]]
    more = f' Et {len(found) - 10} autres.' if len(found) > 10 else ''
    if partial:
        more += f" Je ne vois pas au-delà du {spelled(until)}."
    return Result(f"Ton planning {label} : " + ' ; '.join(lines) + '.' + more, 'joie')


def upcoming(events, today):
    """La phrase du briefing : les sept prochains jours, dite telle quelle."""
    end = today + timedelta(days=7)
    if not any(today <= next_date(e, today) <= end for e in events):
        return 'Rien au calendrier dans les sept prochains jours.'
    return planning(events, today, end, 'des sept prochains jours').reply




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
    for part in sorted([p for p in (found, time) if p], key=lambda p: -p.start()):
        text = text[:part.start()] + ' ' + text[part.end():]
    text = re.sub(r"\b(?:dans|sur|à|au) (?:mon |l'|le )?(?:agenda|calendrier|planning)\b", ' ', text, flags=re.I)
    text = re.sub(r'\bdu (?:matin|soir)\b', ' ', text, flags=re.I)
    text = re.sub(r"^.*?\b(?:retiens|retient|souviens[- ]toi|note[rsz]?|ajoute[rsz]?|mets|met|enregistre[rsz]?|rappelle[rsz]?|"
                  r"rappeler|préviens)\b(?:[- ]moi)?", ' ', text, flags=re.I)
    text = ' '.join(text.split()).strip(' .!?,:;')
    text = re.sub(r"^(?:que |qu'|de |d')", '', text, flags=re.I)
    text = re.sub(r"\s*\b(?:est|c'est|sera|tombe)\b\s*$", '', text, flags=re.I)
    text = re.sub(r"^(?:j'ai |on a |il y a |un |une |l'|le |la |mon |ma )+", '', text.strip(), flags=re.I)
    return text.replace(';', ',').strip(' .!?,:')[:60]


def handle(question, state):
    text = digits(question.replace('’', "'"))
    events = state.get('calendar')
    today = date.today()
    if KEYWORD.search(text) or REMINDS.search(text) or ASKS.search(text):
        text = digits(with_month(text, today))  # « le premier » devient « le 1er »
    found = DATE.search(text)
    time = TIME.search(text)
    keyword = KEYWORD.search(text)

    until = getattr(events, 'until', None)  # au-delà, la liste reçue est incomplète
    beyond = f"Je ne vois ton calendrier que jusqu'au {spelled(until)} : regarde dans l'application." if until else ''
    asked = WHEN.search(text)
    if asked and events is not None:
        wanted = words(asked[1])
        matches = sorted((e for e in events if wanted and wanted <= words(e['name'])), key=lambda e: next_date(e, today))
        if matches:
            return Result(f"{matches[0]['name']} : le {spelled(next_date(matches[0], today))}.", 'joie')
        return Result(beyond or "Je ne trouve pas ça dans le calendrier.", 'pensif') if keyword else None

    # « qu'est-ce que j'ai » seul ne suffit pas : il faut parler du calendrier, d'un jour ou de la semaine
    wanted_period = period(text, today)
    ours = (keyword or found or wanted_period or re.search(r'\bprévu\w*\b', text, re.I)) \
        and not re.search(r'\b(rappels?|liste|notes?|courses)\b', text, re.I)
    # « mon planning », « le planning de mars » : la semaine en cours si rien n'est précisé
    if PLANNING.search(text) and not (ADD.search(text) and not ASKS.search(text)) and not DELETE.search(text):
        if events is None:
            return Result("Je n'arrive pas à lire ton calendrier.", 'triste')
        if found and not wanted_period:
            day = when(found, today)
            return planning(events, day, day, f'le {spelled(day)}') if day else Result("Cette date n'existe pas.", 'pensif')
        monday = today - timedelta(days=today.weekday())
        return planning(events, *(wanted_period or (today, monday + timedelta(days=6), 'cette semaine')))
    if ASKS.search(text) and ours and not ADD.search(text):
        if events is None:
            return Result("Je n'arrive pas à lire ton calendrier.", 'triste')
        if wanted_period and not found and not re.search(r'anniversaires', text, re.I):
            return planning(events, *wanted_period)
        if found:
            day = when(found, today)
            here = on(events, day) if day else []
            label = f'le {spelled(day)}' if day else 'ce jour-là'
            if not here and day and until and day >= until:
                return Result(beyond, 'pensif')
            return Result(f"{label.capitalize()} : {', '.join(map(said, here))}." if here else f'Rien de prévu {label}.', 'joie')
        coming = sorted((e for e in events if 0 <= (next_date(e, today) - today).days <= 60),
                        key=lambda e: next_date(e, today))
        if re.search(r'anniversaires', text, re.I):
            coming = sorted((e for e in events if e['yearly']), key=lambda e: next_date(e, today))
        if not coming:
            return Result(beyond or "Rien de prévu dans le calendrier.", 'neutre')
        return Result('Voici : ' + ' ; '.join(f"le {spelled(next_date(e, today))}, {said(e)}" for e in coming[:5]) + '.', 'joie')

    if DELETE.search(text) and keyword:
        wanted = words(DELETE.sub(' ', DATE.sub(' ', text)))
        matches = [e for e in events or [] if wanted and wanted <= words(e['name'])]
        if not matches:
            return Result("Je ne trouve pas ça dans le calendrier.", 'pensif')
        return Result(f"C'est supprimé : {matches[0]['name']}.", 'neutre', order=f"unevent={matches[0]['id']}")

    if not (ADD.search(text) or STATES.search(text)) or text.rstrip().endswith('?') and not ADD.search(text):
        return None
    # Aujourd'hui et demain à une heure précise restent des rappels sonores
    soon = found and (found[7] or '')
    remind = bool(REMINDS.search(text))
    if remind and (not found or soon.lower() in ('demain', "aujourd'hui", 'ce soir')) and not keyword:
        return None
    if not found:  # pas de date reconnue : on le dit, plutôt que de le ranger dans la mémoire des objets
        return Result("Je n'ai pas compris la date. Redis-moi tout avec le jour, par exemple : le 31 à 8 h 15.", 'pensif') \
            if keyword else None
    if not (keyword or found[2] or found[5] or remind):
        return None  # « note que la réunion est jeudi » reste une note
    birthday = bool(re.search(r'\banniversaire\b', text, re.I))
    day = when(found, today, birthday)
    if not day:
        return Result("Cette date n'existe pas.", 'pensif')
    name = name_of(text, found, time)
    if not name:
        return None
    name = name[0].upper() + name[1:]
    clock = ''
    if time:
        hour = 12 if time[1].lower() == 'midi' else int(re.match(r'\d+', time[1])[0])
        if re.search(r'\bdu soir\b', text, re.I) and hour < 12:
            hour += 12
        minutes = 30 if 'demie' in (time[2] or '') else 15 if 'quart' in (time[2] or '') else int(time[2] or 0)
        clock = f'{hour:02d}:{minutes:02d}' if hour < 24 and minutes < 60 else ''
    for event in events or []:
        if words(event['name']) == words(name) and birthday and event['yearly']:
            return Result(f"C'est déjà dans le calendrier, au {spelled(next_date(event, today))}.", 'neutre')
    later = " Je t'en parlerai au briefing ce jour-là." if remind else ''
    return Result(f"C'est noté dans le calendrier : {name}, le {spelled(day)}.{later}", 'joie',
                  order=f'event={day:%Y-%m-%d};{clock};{int(birthday)};{name}')
