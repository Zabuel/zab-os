import re

from .text import Either

ABOUT = 'メモ：会議は木曜日とメモして。'
ASKS = Either(r"^メモして[、,:\s]+(.+)$",
              r"^(.+?)(?:と|って|を)?(?:メモ(?:して|しといて|しておいて|をお願い|お願い)|書き留めて|ノートして)(?:ね|よ)?(?:ください)?[!]*$")
READ = re.compile(r"メモを?(?:読んで|読み上げて|聞かせて|教えて)")
NONE = 'メモはありません。'
HERE, SAVED = 'メモを読みます。', 'メモしました。'


def dated(line):
    found = re.match(r'(\d\d)/(\d\d) \d\d:\d\d : (.*)', line)
    if not found:
        return line
    return f'{int(found[2])}月{int(found[1])}日、{found[3]}'


def latest(lines):
    return '最近のメモです。' + '。'.join(line.rstrip('.。') for line in lines) + '。'
