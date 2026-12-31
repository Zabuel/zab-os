import re
from datetime import date, timedelta

from lang import Date, Time

from .numbers import spelled as number_word
from .times import CLOCK, at, digits as clock_digits, read

ABOUT = 'Kalender: mein Terminplan, oder merk dir den Geburtstag von Maria am 3. März.'
MONTHS = ['januar', 'februar', 'märz', 'april', 'mai', 'juni', 'juli', 'august', 'september', 'oktober', 'november',
          'dezember']
SHOWN = [m.capitalize() for m in MONTHS]
DAYS = ['montag', 'dienstag', 'mittwoch', 'donnerstag', 'freitag', 'samstag', 'sonntag']
M = '|'.join(MONTHS)
D = '|'.join(DAYS)
KEYWORD = re.compile(r"\b\w*(geburtstag\w*|termine?\b|kalender|terminplan)", re.I)
DATE = re.compile(rf"\b(?:am |den |für den |zum )?(?P<day1>\d{{1,2}})\.?\s*(?P<month1>{M})\b(?: (?P<year1>\d{{4}}))?|"
                  r"\b(?:am |den |für den )?(?P<day2>\d{1,2})\.(?P<month2>\d{1,2})\.(?P<year2>\d{4})?|"
                  r"\b(?P<near>übermorgen|(?<!guten )morgen(?! früh\b)|morgen(?= früh)|heute(?: abend| morgen)?)\b|"
                  rf"\b(?:am |nächsten |diesen |kommenden )*(?P<weekday>{D})\b|"
                  r"\bin (?P<later>\d{1,3}|einem|zwei|drei|vier|fünf) tagen?\b", re.I)
TIME = re.compile(CLOCK, re.I)
ADD = re.compile(r"\b(merk dir|merke dir|notiere|notier|trag\w*|füg\w*|speicher\w*|setz\w*|erinnere|erinner)\b", re.I)
REMINDS = re.compile(r"\berinner\w*\b", re.I)
STATES = re.compile(r"^\W*(?:der |mein )?(?:\w+s )?geburtstag\b.*\bist\b|^\W*\w+ hat am .+ geburtstag\b", re.I)
DELETE = re.compile(r"\b(lösch\w*|streich\w*|entfern\w*|absagen|sag\w* .*\bab)\b", re.I)
ASKS = re.compile(r"(\bwas (?:habe|hab) ich\b(?! (?:gerade|eben|dir|dich|gesagt))|\bwas steht\b|\bwas ist (?:heute|morgen|am|diese|nächste)(?! für ein| der| das)|\bhabe ich (?:termine|etwas vor)|"
                  r"\bmeine termine\b|\bmein kalender\b|\bmeinen kalender\b|\bmeine geburtstage\b|\bwelche (?:termine|geburtstage)\b)", re.I)
WHEN = re.compile(r"\b(?:wann (?:ist|hat|habe ich)|an welchem tag ist)\s+(.+)", re.I)
ORDINALS = ['erste', 'zweite', 'dritte', 'vierte', 'fünfte', 'sechste', 'siebte', 'achte']
ORDINAL_WORDS = {}
for _n in range(1, 32):
    _stem = ORDINALS[_n - 1][:-1] if _n <= 8 else number_word(_n) + ('t' if _n < 20 else 'st')
    for _end in ('e', 'en', 'er'):
        ORDINAL_WORDS[_stem + _end] = _n
WORD_DAYS = '|'.join(sorted(ORDINAL_WORDS, key=len, reverse=True))


def digits(text):
    """« am zwölften April » -> « am 12. April » ; « um acht » -> « um 8 »."""
    text = re.sub(rf"\b({WORD_DAYS})(?= (?:{M})\b)", lambda m: f'{ORDINAL_WORDS[m[1].lower()]}.', text, flags=re.I)
    text = re.sub(rf"\b(am |den )({WORD_DAYS})\b", lambda m: f'{m[1]}{ORDINAL_WORDS[m[2].lower()]}.', text, flags=re.I)
    return clock_digits(text)


DAY_ONLY = re.compile(rf"\b(?:am|den) (\d{{1,2}})\.(?!\d|\s*(?:{M}))", re.I)


def with_month(text, today):
    found = DAY_ONLY.search(text)
    if not found:
        return text
    number = int(found[1])
    for ahead in range(3):
        year, month = divmod(today.year * 12 + today.month - 1 + ahead, 12)
        try:
            if date(year, month + 1, number) >= today:
                return f'{text[:found.end()]} {SHOWN[month]}{text[found.end():]}'
        except ValueError:
            pass
    return text


# Sans accents (« März » → « marz ») : c'est ainsi que les noms sont comparés
SMALL = {'der', 'die', 'das', 'den', 'dem', 'ein', 'eine', 'einen', 'mein', 'meine', 'meinen', 'von', 'bei', 'beim', 'mit',
         'am', 'im', 'um', 'aus', 'ist', 'termin', 'geburtstag', 'kalender'}


def find_date(text):
    found = DATE.search(text)
    if not found:
        return None
    where = found.span()
    for n in '12':
        day = found[f'day{n}']
        if day:
            month = found[f'month{n}'].lower()
            return Date(*where, day=int(day), year=int(found[f'year{n}'] or 0),
                        month=int(month) if month.isdigit() else MONTHS.index(month) + 1)
    near = (found['near'] or '').lower()
    if near:
        return Date(*where, offset=2 if near == 'übermorgen' else 1 if near == 'morgen' else 0)
    if found['weekday']:
        return Date(*where, weekday=DAYS.index(found['weekday'].lower()))
    later = found['later'].lower()
    return Date(*where, later={'einem': 1, 'zwei': 2, 'drei': 3, 'vier': 4, 'fünf': 5}.get(later) or int(later))


def find_time(text):
    found = TIME.search(text)
    clock = found and read(found, text)
    if not clock:
        return None
    hour, minutes, exact = clock
    if not exact and hour <= 6:  # « Zahnarzt um 3 » : nachmittags
        hour += 12
    return Time(*found.span(), hour, minutes)


def without_dates(text):
    return DELETE.sub(' ', DATE.sub(' ', text))


def spelled(day):
    return f'{day.day}. {SHOWN[day.month - 1]}'


def day_label(day):
    return f'am {spelled(day)}'


def weekday_label(day):
    return f'{DAYS[day.weekday()].capitalize()}, {spelled(day)}'


def timed(name, hour, minutes):
    return f'{name} {at(hour, minutes)}'


PLANNING = re.compile(r"\b(?:mein|meinen) (?:terminplan|wochenplan|plan)\b|\bterminplan\b", re.I)
MONTH = re.compile(rf"(?<!\d\. )(?<!\d )\b(?:im|für|für den monat) ({M})\b", re.I)


def period(text, today):
    monday = today - timedelta(days=today.weekday())
    if re.search(r'\bnächste[nr]? woche\b|\bkommende[nr]? woche\b', text, re.I):
        return monday + timedelta(days=7), monday + timedelta(days=13), 'für nächste Woche'
    if re.search(r'\bwoche\b', text, re.I):
        return today, monday + timedelta(days=6), 'für diese Woche'
    year, month = today.year, today.month
    named = MONTH.search(text)
    if re.search(r'\bnächste[nr]? monat\b|\bkommende[nr]? monat\b', text, re.I):
        year, month = (year + 1, 1) if month == 12 else (year, month + 1)
        label = 'für nächsten Monat'
    elif named:
        month = MONTHS.index(named[1].lower()) + 1
        year += month < today.month
        label = f'im {named[1].capitalize()}'
    elif re.search(r'\bdiese[nm] monat\b', text, re.I):
        label = 'für diesen Monat'
    else:
        return None
    first = date(year, month, 1)
    end = (first + timedelta(days=32)).replace(day=1) - timedelta(days=1)
    return max(today, first), end, label


PLANNED = re.compile(r"\b(geplant|etwas vor)\b", re.I)
ELSEWHERE = re.compile(r"\b(erinnerungen|liste|notizen|einkauf\w*|fernsehen|tv|nachrichten|wetter|abendessen|essen|kino|menü|"
                       r"radio|internet|kopf)\b", re.I)
BIRTHDAYS = re.compile(r"geburtstage\b", re.I)
BIRTHDAY = re.compile(r"geburtstag\b", re.I)
THIS_WEEK = 'für diese Woche'
NEXT_SEVEN = 'für die nächsten sieben Tage'
NOTHING_WEEK = 'In den nächsten sieben Tagen steht nichts im Kalender.'
NOT_FOUND = 'Das finde ich nicht im Kalender.'
UNREADABLE = 'Ich kann deinen Kalender nicht lesen.'
NO_SUCH_DATE = 'Dieses Datum gibt es nicht.'
EMPTY = 'Im Kalender steht nichts.'
UNKNOWN_DATE = 'Ich habe das Datum nicht verstanden. Sag alles noch einmal mit dem Tag, zum Beispiel: am 31. um 8 Uhr 15.'
BRIEFED = ' Ich sage es dir an dem Tag im Briefing.'
THAT_DAY = 'an dem Tag'


def beyond(until):
    return f'Ich sehe deinen Kalender nur bis zum {spelled(until)}: Schau in der App nach.'


def nothing(label):
    return f'{label[0].upper()}{label[1:]} ist nichts geplant.'


def plan(label, lines, others, until):
    more = f' Und {others} weitere.' if others else ''
    if until:
        more += f' Über den {spelled(until)} hinaus sehe ich nichts.'
    return f'Dein Plan {label}: ' + ' ; '.join(lines) + '.' + more


def matched(name, day):
    return f'{name}: am {spelled(day)}.'


def on_day(label, said):
    return f"{label[0].upper()}{label[1:]}: {', '.join(said)}." if said else nothing(label)


def coming(entries):
    return 'Hier sind sie: ' + ' ; '.join(f'am {spelled(day)}, {said}' for day, said in entries) + '.'


def deleted(name):
    return f'Gelöscht: {name}.'


def already(day):
    return f'Das steht schon im Kalender, am {spelled(day)}.'


def added(name, day):
    return f'Im Kalender eingetragen: {name}, am {spelled(day)}.'


def name_of(text):
    text = re.sub(r"\b(?:in|im|zum) (?:den |meinen |meinem )?(?:kalender|terminplan)\b(?: ein(?:tragen)?)?", ' ', text, flags=re.I)
    text = re.sub(r"\bim kalender\b|\bam (?:morgen|abend|nachmittag|vormittag)\b", ' ', text, flags=re.I)
    text = re.sub(r"^.*?\b(?:merke? dir|notiere?|trage?|füge?|speichere?|setze?|erinnere?)\b(?: mich)?", ' ', text, flags=re.I)
    text = ' '.join(text.split()).strip(' .!?,:;')
    text = re.sub(r"^(?:(?:dass|daran|an|ich habe|einen|eine|ein|den|die|das|der|meinen|mein)[\s,]+)+", '', text, flags=re.I)
    text = re.sub(r"(?:[\s,]*\b(?:ein|hinzu|ist|am|um|an|zu)\b)+\s*$", '', text, flags=re.I)
    return text.replace(';', ',').strip(' .!?,:')[:60]
