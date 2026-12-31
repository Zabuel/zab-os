import re
import unicodedata
from datetime import date, timedelta

from lang import Date, Time

from . import jeux

ABOUT = "Calendrier : mon planning, ou retiens l'anniversaire de Marie le 3 mars."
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


def find_date(text):
    found = DATE.search(text)
    if not found:
        return None
    day, month, year, d2, m2, y2, near, weekday, later = found.groups()
    where = found.span()
    if day or d2:
        return Date(*where, day=1 if day == '1er' else int(day or d2), year=int(year or y2 or 0),
                    month=MONTHS.index(month.lower()) + 1 if day else int(m2))
    if near:
        return Date(*where, offset=2 if near.lower().startswith('après') else 1 if near.lower() == 'demain' else 0)
    if weekday:
        return Date(*where, weekday=DAYS.index(weekday.lower()))
    count = {'un': 1, 'deux': 2, 'trois': 3, 'quatre': 4, 'cinq': 5}.get(later.lower())
    return Date(*where, later=count or int(later))


def find_time(text):
    found = TIME.search(text)
    if not found:
        return None
    hour = 12 if found[1].lower() == 'midi' else int(re.match(r'\d+', found[1])[0])
    if re.search(r'\bdu soir\b', text, re.I) and hour < 12:
        hour += 12
    minutes = 30 if 'demie' in (found[2] or '') else 15 if 'quart' in (found[2] or '') else int(found[2] or 0)
    return Time(*found.span(), hour, minutes)


def without_dates(text):
    return DELETE.sub(' ', DATE.sub(' ', text))


def spelled(day):
    return f"{'premier' if day.day == 1 else day.day} {MONTHS[day.month - 1]}"


def day_label(day):
    return f'le {spelled(day)}'


def weekday_label(day):
    return f'{DAYS[day.weekday()]} {spelled(day)}'


def timed(name, hour, minutes):
    return f"{name} à {hour} heures" + (f' {minutes:02d}' if minutes else '')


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

# « rien de prévu », « les rappels » : ce qui parle d'un jour sans parler d'autre chose
PLANNED = re.compile(r'\bprévu\w*\b', re.I)
ELSEWHERE = re.compile(r'\b(rappels?|liste|notes?|courses)\b', re.I)
BIRTHDAYS = re.compile(r'anniversaires', re.I)
BIRTHDAY = re.compile(r'\banniversaire\b', re.I)
THIS_WEEK = 'cette semaine'
NEXT_SEVEN = 'des sept prochains jours'
NOTHING_WEEK = 'Rien au calendrier dans les sept prochains jours.'
NOT_FOUND = "Je ne trouve pas ça dans le calendrier."
UNREADABLE = "Je n'arrive pas à lire ton calendrier."
NO_SUCH_DATE = "Cette date n'existe pas."
EMPTY = "Rien de prévu dans le calendrier."
UNKNOWN_DATE = "Je n'ai pas compris la date. Redis-moi tout avec le jour, par exemple : le 31 à 8 h 15."
BRIEFED = " Je t'en parlerai au briefing ce jour-là."
THAT_DAY = 'ce jour-là'


def beyond(until):
    return f"Je ne vois ton calendrier que jusqu'au {spelled(until)} : regarde dans l'application."


def nothing(label):
    return f'Rien de prévu {label}.'


def plan(label, lines, others, until):
    more = f' Et {others} autres.' if others else ''
    if until:
        more += f" Je ne vois pas au-delà du {spelled(until)}."
    return f"Ton planning {label} : " + ' ; '.join(lines) + '.' + more


def matched(name, day):
    return f"{name} : le {spelled(day)}."


def on_day(label, said):
    return f"{label.capitalize()} : {', '.join(said)}." if said else nothing(label)


def coming(entries):
    """entries : (date, ce qu'on dit)"""
    return 'Voici : ' + ' ; '.join(f"le {spelled(day)}, {said}" for day, said in entries) + '.'


def deleted(name):
    return f"C'est supprimé : {name}."


def already(day):
    return f"C'est déjà dans le calendrier, au {spelled(day)}."


def added(name, day):
    return f"C'est noté dans le calendrier : {name}, le {spelled(day)}."


def name_of(text):
    """Ce qui reste une fois retirés la date et l'heure : on enlève aussi l'ordre."""
    text = re.sub(r"\b(?:dans|sur|à|au) (?:mon |l'|le )?(?:agenda|calendrier|planning)\b", ' ', text, flags=re.I)
    text = re.sub(r'\bdu (?:matin|soir)\b', ' ', text, flags=re.I)
    text = re.sub(r"^.*?\b(?:retiens|retient|souviens[- ]toi|note[rsz]?|ajoute[rsz]?|mets|met|enregistre[rsz]?|rappelle[rsz]?|"
                  r"rappeler|préviens)\b(?:[- ]moi)?", ' ', text, flags=re.I)
    text = ' '.join(text.split()).strip(' .!?,:;')
    text = re.sub(r"^(?:que |qu'|de |d')", '', text, flags=re.I)
    text = re.sub(r"\s*\b(?:est|c'est|sera|tombe)\b\s*$", '', text, flags=re.I)
    text = re.sub(r"^(?:j'ai |on a |il y a |un |une |l'|le |la |mon |ma )+", '', text.strip(), flags=re.I)
    return text.replace(';', ',').strip(' .!?,:')[:60]
