import re

ABOUT = 'ポモドーロ：ポモドーロを始めて。'
YES = re.compile(r"はい|うん|いいよ|続け|つづけ|やる|やろう|お願い|オーケー|ok", re.I)
NO = re.compile(r"いいえ|いや|やめ|終わり|おわり|ストップ|もういい|しない")
SCOLD = ['ねえ！休憩はとっくに終わったよ。続ける？', 'だらだらしてるのが見えるよ…仕事に戻ろう！続ける？',
         'もしもし？仕事は勝手には終わらないよ。続ける？']
NAMED = re.compile(r"ポモドー?ロ")
STOPS = re.compile(r"止めて|とめて|やめて|キャンセル|中止|終了|ストップ")
LEFT = re.compile(r"残り|あとどのくらい|あとどれくらい|あと何分")
STOPPED, NONE, IDLE = 'はい、ポモドーロを止めました。', '動いているポモドーロはありません。', 'ポモドーロは動いていません。'
START = 'よし、25分間の作業開始！集中しよう。'
AGAIN = 'いいね、25分。がんばろう！'
BREAK_OVER = '休憩は終わりです。続けますか？'
GIVE_UP = '返事がないので、ポモドーロを終わります。'


def left(minutes, working):
    return f"{'作業' if working else '休憩'}はあと{minutes}分です。"


def rest(done, minutes):
    return f'お疲れさま！ポモドーロ{done}回目。{minutes}分休憩しよう。'
