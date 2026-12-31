import re
from datetime import timedelta

from lang import Moment

from .times import CLOCK, at as at_time, read

ABOUT = 'リマインダー：午後7時に思い出させて。'
ASKS = re.compile(r"思い出させて|リマインド|リマインダー|通知して|時.*(?:に知らせて|に声をかけて)")
WHEN = re.compile(rf"(?P<day>(?:明日|あした)の?|(?:今日|今夜|今晩|今朝)の?)?(?:{CLOCK})(?:に|ごろに?)?")


def find(text, now, alarm=False):
    found = WHEN.search(text)
    clock_time = found and read(found, text)
    if not clock_time:
        return None
    hour, minutes, exact = clock_time
    said = found['day'] or ''
    at = now.replace(hour=hour, minute=minutes, second=0, microsecond=0)
    if said.startswith(('明日', 'あした')) or '明日' in text[:found.start()]:
        at += timedelta(days=1)
    else:
        if not exact and not alarm and at <= now < at + timedelta(hours=12):
            at += timedelta(hours=12)
        if at <= now:
            at += timedelta(days=1)
    return Moment(*found.span(), at)


def clock(at):
    return at_time(at.hour, at.minute)


def digits(text):
    return text


NAMED = re.compile(r"リマインダー|リマインド")
CANCEL = re.compile(r"消して|削除|キャンセル|取り消")
LIST = re.compile(r"リマインダー(?:を|は|の)?(?:教えて|一覧|見せて|ある|何|読んで|[?]|$)")
CANCELLED, NONE = 'はい、リマインダーを全部消しました。', 'リマインダーはありません。'


def task(text):
    text = re.sub(r"(?:って|と|を|よう)?(?:思い出させて|リマインドして|リマインド|通知して|知らせて|声をかけて|リマインダーをセットして)"
                  r"(?:ね|よ)?(?:ください|くれる|ほしい)?", '', text)
    text = re.sub(r"^(?:に|は|、|,|\s)+|(?:こと|を|に|、|,|[。!?\s])+$", '', text.strip())
    return text or 'お知らせ'


def listed(entries):
    return 'リマインダー：' + '、'.join(f'{clock(at)}{task}' for at, task in entries) + '。'


def noted(task, at, tomorrow):
    return f"メモしました。{'明日の' if tomorrow else ''}{clock(at)}、{task}。"


def now_due(task):
    return f'リマインダーの時間です：{task}！'
