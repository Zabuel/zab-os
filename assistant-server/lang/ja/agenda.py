import re
from datetime import date, timedelta

from lang import Date, Time

from .text import tokens  # noqa: F401  (skills/agenda.py)
from .times import CLOCK, at, read

ABOUT = 'カレンダー：私の予定を教えて。3月3日はマリーの誕生日と覚えて。'
DAYS = '月火水木金土日'
KEYWORD = re.compile(r"誕生日|予定|カレンダー|スケジュール|約束|アポ")
DATE = re.compile(r"(?:(?P<year1>\d{4})年)?(?P<month1>\d{1,2})月(?P<day1>\d{1,2})日|"
                  r"(?P<month2>\d{1,2})/(?P<day2>\d{1,2})|"
                  r"(?P<near>明後日|あさって|明日|あした|今日|きょう|今夜|今晩)|"
                  r"(?:(?:今度の|次の|来週の|今週の))?(?P<weekday>[月火水木金土日])曜日?|"
                  r"(?P<later>\d{1,3})日後")
TIME = re.compile(CLOCK)
ADD = re.compile(r"覚えて|おぼえて|記録して|登録して|追加して|入れて|メモして|書いて|思い出させて")
REMINDS = re.compile(r"思い出させて|リマインド")
STATES = re.compile(r"誕生日は\d{1,2}月")
DELETE = re.compile(r"消して|削除|キャンセル|取り消")
ASKS = re.compile(r"何がある|何かある|予定(?:は|を|ある|って|[?]|$)|スケジュール(?:は|を|ある|[?]|$)|誕生日(?:一覧|を全部|を教えて)")
WHEN = re.compile(r"^(.+?)(?:は|って)?いつ(?:ですか|だっけ|だ|なの)?[?!]*$")


def digits(text):
    return text


DAY_ONLY = re.compile(r"(?<![月\d/])([12]?\d|3[01])日(?![後間])")


def with_month(text, today):
    found = DAY_ONLY.search(text)
    if not found:
        return text
    number = int(found[1])
    for ahead in range(3):
        year, month = divmod(today.year * 12 + today.month - 1 + ahead, 12)
        try:
            if date(year, month + 1, number) >= today:
                return f'{text[:found.start()]}{month + 1}月{text[found.start():]}'
        except ValueError:
            pass
    return text


def find_date(text):
    found = DATE.search(text)
    if not found:
        return None
    where = found.span()
    for n in '12':
        if found[f'day{n}']:
            return Date(*where, day=int(found[f'day{n}']), month=int(found[f'month{n}']),
                        year=int(found['year1'] or 0) if n == '1' else 0)
    near = found['near']
    if near:
        return Date(*where, offset=2 if near in ('明後日', 'あさって') else 1 if near in ('明日', 'あした') else 0)
    if found['weekday']:
        return Date(*where, weekday=DAYS.index(found['weekday']))
    return Date(*where, later=int(found['later']))


def find_time(text):
    found = TIME.search(text)
    clock = found and read(found, text)
    if not clock:
        return None
    hour, minutes, exact = clock
    if not exact and hour <= 6:  # « 3時に歯医者 » : l'après-midi
        hour += 12
    return Time(*found.span(), hour, minutes)


def without_dates(text):
    return re.sub(r"(?:を|は)?(?:消して|削除して|削除|キャンセルして|キャンセル|取り消して)(?:ください|ね)?", ' ', DATE.sub(' ', text))


def spelled(day):
    return f'{day.month}月{day.day}日'


def day_label(day):
    return spelled(day)


def weekday_label(day):
    return f'{spelled(day)}{DAYS[day.weekday()]}曜日'


def timed(name, hour, minutes):
    return f'{at(hour, minutes)}{name}'


PLANNING = re.compile(r"(?:私の|今週の|今月の|来週の|来月の|\d{1,2}月の)(?:予定|スケジュール)|(?:予定|スケジュール)を教えて")
MONTH = re.compile(r"(\d{1,2})月(?!\d)")


def period(text, today):
    monday = today - timedelta(days=today.weekday())
    if '来週' in text and not re.search('来週の[月火水木金土日]曜', text):
        return monday + timedelta(days=7), monday + timedelta(days=13), '来週'
    if '今週' in text and not re.search('今週の[月火水木金土日]曜', text):
        return today, monday + timedelta(days=6), '今週'
    year, month = today.year, today.month
    named = MONTH.search(text)
    if '来月' in text:
        year, month = (year + 1, 1) if month == 12 else (year, month + 1)
        label = '来月'
    elif named and 1 <= int(named[1]) <= 12:
        month = int(named[1])
        year += month < today.month
        label = f'{month}月'
    elif '今月' in text:
        label = '今月'
    else:
        return None
    first = date(year, month, 1)
    end = (first + timedelta(days=32)).replace(day=1) - timedelta(days=1)
    return max(today, first), end, label


PLANNED = re.compile(r"予定されて")
ELSEWHERE = re.compile(r"リマインダー|リスト|メモ|買い物|テレビ|ニュース|天気|夕飯|晩ご飯|晩御飯|映画|ラジオ|ネット")
BIRTHDAYS = re.compile(r"誕生日(?:一覧|を全部|の予定|を教えて)")
BIRTHDAY = re.compile(r"誕生日")
THIS_WEEK = '今週'
NEXT_SEVEN = 'これから7日間'
NOTHING_WEEK = 'これから7日間の予定はありません。'
NOT_FOUND = 'カレンダーに見つかりません。'
UNREADABLE = 'カレンダーを読めません。'
NO_SUCH_DATE = 'その日付はありません。'
EMPTY = 'カレンダーに予定はありません。'
UNKNOWN_DATE = '日付が分かりませんでした。例えば「31日の8時15分」のように言ってください。'
BRIEFED = 'その日のブリーフィングでお伝えします。'
THAT_DAY = 'その日'


def beyond(until):
    return f'カレンダーは{spelled(until)}までしか分かりません。アプリで確認してください。'


def nothing(label):
    return f'{label}の予定はありません。'


def plan(label, lines, others, until):
    more = f'ほかに{others}件あります。' if others else ''
    if until:
        more += f'{spelled(until)}より先は分かりません。'
    return f'{label}の予定：' + '、'.join(lines) + '。' + more


def matched(name, day):
    return f'{name}は{spelled(day)}です。'


def on_day(label, said):
    return f"{label}：{'、'.join(said)}。" if said else nothing(label)


def coming(entries):
    return 'これからの予定：' + '、'.join(f'{spelled(day)}、{said}' for day, said in entries) + '。'


def deleted(name):
    return f'削除しました：{name}。'


def already(day):
    return f'もう{spelled(day)}に入っています。'


def added(name, day):
    return f'カレンダーに入れました：{name}、{spelled(day)}。'


def name_of(text):
    text = re.sub(r"(?:(?:私の)?カレンダー|予定表|予定|スケジュール)(?:に|へ)", ' ', text)
    text = re.sub(r"(?:って|と|を)?(?:覚えて|おぼえて|記録して|登録して|追加して|入れて|メモして|書いて|思い出させて|リマインドして)"
                  r"(?:おいて)?(?:ね|よ)?(?:ください|くれる)?", ' ', text)
    text = ' '.join(text.split()).strip(' 。、,.!?')
    text = re.sub(r"^(?:は|に|の|で|、|\s)+", '', text)
    text = re.sub(r"(?:を|に|は|が|だよ|です|だ|、|\s)+$", '', text)
    return text.replace(';', ',')[:30]
