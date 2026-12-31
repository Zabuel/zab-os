import re
from datetime import date, timedelta

from lang import Date, Time

from .numbers import ordinal, ordinal_word
from .times import CLOCK, digits as clock_digits, read, spell

ABOUT = "Calendar: my schedule, or remember Mary's birthday on March 3rd."
MONTHS = ['january', 'february', 'march', 'april', 'may', 'june', 'july', 'august', 'september', 'october', 'november',
          'december']
DAYS = ['monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday', 'sunday']
M = '|'.join(MONTHS)
KEYWORD = re.compile(r"\b(birthdays?|appointments?|calendar|agenda|schedule)\b", re.I)
DATE = re.compile(rf"\b(?:on |for )?(?P<month1>{M}) (?:the )?(?P<day1>\d{{1,2}})(?:st|nd|rd|th)?\b(?:,? (?P<year1>\d{{4}}))?|"
                  rf"\b(?:on |for )?(?:the )?(?P<day2>\d{{1,2}})(?:st|nd|rd|th)?(?: of)? (?P<month2>{M})\b(?:,? (?P<year2>\d{{4}}))?|"
                  r"\b(?:on )?(?P<month3>\d{1,2})/(?P<day3>\d{1,2})(?:/(?P<year3>\d{4}))?\b|"
                  r"\b(?P<near>(?:the )?day after tomorrow|tomorrow|today|tonight)\b|"
                  rf"\b(?:on |next |this )*(?P<weekday>{'|'.join(DAYS)})\b|"
                  r"\bin (?P<later>\d{1,3}|one|two|three|four|five|a) days?\b", re.I)
TIME = re.compile(CLOCK, re.I)
ADD = re.compile(r"\b(remember|note|add|put|save|mark|enter|remind)\b", re.I)
REMINDS = re.compile(r"\bremind\b", re.I)
STATES = re.compile(r"^\W*(?:(?:my|the) )?(?:[\w-]+(?:'s)? )?birthday (?:of [\w -]+ )?(?:is|falls)\b|"
                    r"^\W*[\w-]+'s birthday (?:is|falls)\b", re.I)
DELETE = re.compile(r"\b(delete|cancel|remove|erase)\b", re.I)
ASKS = re.compile(r"\b(?:what (?:do|did) i have|what have i got|what(?:'s| is)(?: planned)? (?:on|in|for)(?= (?:my|today|tomorrow|tonight|next|this|that|the (?:day after|\d)|"
                  rf"the (?:calendar|agenda|schedule)|{'|'.join(DAYS)}|{M}))|do i have|"
                  r"have i got|my appointments|my calendar|my agenda|my birthdays|what are my)\b", re.I)
WHEN = re.compile(r"\b(?:when(?:'s| is| do i have)|what (?:date|day) is)\s+(.+)", re.I)
ORDINAL_WORDS = {ordinal_word(n).replace(' ', '[- ]'): n for n in range(1, 32)}
ORDINAL = '|'.join(sorted(ORDINAL_WORDS, key=len, reverse=True))


def digits(text):
    """« the twelfth of April », « April twelfth » -> « 12th » ; « at seven » -> « at 7 »."""
    def figure(said):
        said = said.lower().replace('-', ' ')
        return ordinal(next(n for n in range(1, 32) if ordinal_word(n) == said))

    text = re.sub(rf"\b({M})(\s+(?:the )?)({ORDINAL})\b", lambda m: m[1] + m[2] + figure(m[3]), text, flags=re.I)
    text = re.sub(rf"\b({ORDINAL})(?=(?: of)? (?:{M})\b)", lambda m: figure(m[1]), text, flags=re.I)
    text = re.sub(rf"\b(the )({ORDINAL})\b", lambda m: m[1] + figure(m[2]), text, flags=re.I)
    return clock_digits(text)


DAY_ONLY = re.compile(rf"\bthe (\d{{1,2}})(?:st|nd|rd|th)\b(?!(?: of)? (?:{M})\b)", re.I)


def with_month(text, today):
    found = DAY_ONLY.search(text)
    if not found or re.search(rf"\b(?:{M}) the \d", text, re.I):
        return text
    number = int(found[1])
    for ahead in range(3):
        year, month = divmod(today.year * 12 + today.month - 1 + ahead, 12)
        try:
            if date(year, month + 1, number) >= today:
                return f'{text[:found.end()]} of {MONTHS[month].capitalize()}{text[found.end():]}'
        except ValueError:
            pass
    return text


SMALL = {'the', 'a', 'an', 'my', 's', 'of', 'at', 'with', 'to', 'for', 'on', 'is', 'from', 'appointment', 'birthday', 'event',
         'calendar', 'agenda', 'schedule'}


def find_date(text):
    found = DATE.search(text)
    if not found:
        return None
    where = found.span()
    for n in '123':
        day = found[f'day{n}']
        if day:
            month = found[f'month{n}'].lower()
            return Date(*where, day=int(day), year=int(found[f'year{n}'] or 0),
                        month=int(month) if month.isdigit() else MONTHS.index(month) + 1)
    near = (found['near'] or '').lower()
    if near:
        return Date(*where, offset=2 if 'after' in near else 1 if near == 'tomorrow' else 0)
    if found['weekday']:
        return Date(*where, weekday=DAYS.index(found['weekday'].lower()))
    later = found['later'].lower()
    return Date(*where, later={'a': 1, 'one': 1, 'two': 2, 'three': 3, 'four': 4, 'five': 5}.get(later) or int(later))


def find_time(text):
    found = TIME.search(text)
    clock = found and read(found, text)
    if not clock:
        return None
    hour, minutes, exact = clock
    if not exact and hour <= 6:  # « dentist at 3 » : l'après-midi
        hour += 12
    return Time(*found.span(), hour, minutes)


def without_dates(text):
    return DELETE.sub(' ', DATE.sub(' ', text))


def spelled(day):
    return f'{MONTHS[day.month - 1].capitalize()} {ordinal(day.day)}'


def day_label(day):
    return f'on {spelled(day)}'


def weekday_label(day):
    return f'{DAYS[day.weekday()].capitalize()}, {spelled(day)}'


def timed(name, hour, minutes):
    return f'{name} at {spell(hour, minutes)}'


PLANNING = re.compile(r"\b(?:my|the) (?:schedule|planning)\b", re.I)
MONTH = re.compile(rf"\b(?:in|for|during) ({M})\b(?! (?:the )?\d)", re.I)


def period(text, today):
    monday = today - timedelta(days=today.weekday())
    if re.search(r'\bnext week\b', text, re.I):
        return monday + timedelta(days=7), monday + timedelta(days=13), 'next week'
    if re.search(r'\bweek\b', text, re.I):
        return today, monday + timedelta(days=6), 'this week'
    year, month = today.year, today.month
    named = MONTH.search(text)
    if re.search(r'\bnext month\b', text, re.I):
        year, month = (year + 1, 1) if month == 12 else (year, month + 1)
        label = 'next month'
    elif named:
        month = MONTHS.index(named[1].lower()) + 1
        year += month < today.month
        label = f'in {named[1].capitalize()}'
    elif re.search(r'\b(?:this|the) month\b', text, re.I):
        label = 'this month'
    else:
        return None
    first = date(year, month, 1)
    end = (first + timedelta(days=32)).replace(day=1) - timedelta(days=1)
    return max(today, first), end, label


PLANNED = re.compile(r"\b(planned|anything on)\b", re.I)
ELSEWHERE = re.compile(r"\b(reminders?|list|notes?|shopping|tv|television|telly|news|weather|dinner|lunch|cinema|movies|"
                       r"menu|radio|internet|mind)\b", re.I)
BIRTHDAYS = re.compile(r"birthdays", re.I)
BIRTHDAY = re.compile(r"\bbirthday\b", re.I)
THIS_WEEK = 'this week'
NEXT_SEVEN = 'for the next seven days'
NOTHING_WEEK = 'Nothing in the calendar for the next seven days.'
NOT_FOUND = "I can't find that in the calendar."
UNREADABLE = "I can't read your calendar."
NO_SUCH_DATE = "That date doesn't exist."
EMPTY = 'Nothing planned in the calendar.'
UNKNOWN_DATE = "I didn't understand the date. Tell me again with the day, for example: the 31st at 8:15."
BRIEFED = " I'll mention it in the briefing that day."
THAT_DAY = 'that day'


def beyond(until):
    return f"I can only see your calendar up to {spelled(until)}: have a look in the app."


def nothing(label):
    return f'Nothing planned {label}.'


def plan(label, lines, others, until):
    more = f' And {others} more.' if others else ''
    if until:
        more += f" I can't see beyond {spelled(until)}."
    return f'Your schedule {label}: ' + ' ; '.join(lines) + '.' + more


def matched(name, day):
    return f'{name}: {spelled(day)}.'


def on_day(label, said):
    return f"{label[0].upper()}{label[1:]}: {', '.join(said)}." if said else nothing(label)


def coming(entries):
    return 'Here they are: ' + ' ; '.join(f'{spelled(day)}, {said}' for day, said in entries) + '.'


def deleted(name):
    return f'Deleted: {name}.'


def already(day):
    return f"It's already in the calendar, on {spelled(day)}."


def added(name, day):
    return f"It's in the calendar: {name}, on {spelled(day)}."


def name_of(text):
    text = re.sub(r"\b(?:in|on|to|into) (?:my |the )?(?:calendar|agenda|schedule)\b", ' ', text, flags=re.I)
    text = re.sub(r"\bin the (?:morning|afternoon|evening)\b", ' ', text, flags=re.I)
    text = re.sub(r"^.*?\b(?:remember|note|add|put|save|mark|enter|remind)\b(?: me)?(?: down)?", ' ', text, flags=re.I)
    text = ' '.join(text.split()).strip(' .!?,:;')
    text = re.sub(r"^(?:(?:that|to|about|of|i have|there is|a|an|the|my)\s+)+", '', text, flags=re.I)
    text = re.sub(r"(?:\s*\b(?:is|falls|will be|on|at|for|in)\b)+\s*$", '', text, flags=re.I)
    return text.replace(';', ',').strip(' .!?,:')[:60]
