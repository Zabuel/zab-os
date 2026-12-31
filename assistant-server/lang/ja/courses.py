import re

from .text import Either

ABOUT = '買い物リスト：牛乳を買い物リストに追加して。'
ADD = Either(r"^(.+?)を?(?:買い物)?リストに(?:追加|入れ|加え|足し|書い)", r"(?:買い物)?リストに(.+?)を(?:追加|入れ|加え|足し|書い)")
REMOVE = Either(r"^(.+?)を?(?:買い物)?リストから(?:消し|削除|外し|はずし)", r"(?:買い物)?リストから(.+?)を(?:消し|削除|外し|はずし)")
CLEAR = re.compile(r"リストを(?:全部|すべて)?(?:空|から|クリア|消し|削除)")
READ = re.compile(r"(?:買い物)?リスト(?:には|に|は|を|の中身)?(?:何|なに|読んで|見せて|教えて|[?]|$)")
ARTICLE = re.compile(r"^(?:あと|それと)")
SPLIT = re.compile(r"、|,|と(?![うり])|それから")
UNREADABLE = 'リストを読めません。長すぎるのかもしれません。'
NOT_FOUND = 'リストに見つかりません。'
REMOVED, CLEARED, EMPTY = '消しました。', 'リストを空にしました。', '買い物リストは空です。'


def added(items):
    return f"追加しました：{'、'.join(items)}。"


def listed(lines):
    return 'リストには、' + '、'.join(lines) + 'があります。'
