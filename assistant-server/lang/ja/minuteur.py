import re

ABOUT = 'タイマー：10分のタイマーをセットして。'
ASKS = re.compile(r"タイマー|カウントダウン|(?:分|時間|秒)半?(?:後|たったら|経ったら)に?(?:教えて|知らせて|起こして|声をかけて)")
LEFT = re.compile(r"残り|あとどのくらい|あとどれくらい|あと何分|あと何秒")
STOP = re.compile(r"キャンセル|取り消|止めて|とめて|消して|中止|ストップ|やめて")


def seconds(text):
    text = re.sub(r'(\d+)時間半', r'\1時間30分', text)
    text = re.sub(r'(\d+)分半', r'\1分30秒', text)
    return sum(int(n) * {'時間': 3600, '分': 60, '秒': 1}[unit] for n, unit in re.findall(r'(\d+)\s*(時間|分|秒)', text))


def spell(total):
    hours, minutes, secs = total // 3600, total % 3600 // 60, total % 60
    return ''.join(f'{n}{name}' for n, name in ((hours, '時間'), (minutes, '分'), (secs, '秒')) if n) or '0秒'


AT_A_TIME = re.compile(r"\d時(?!間)|正午|ポモドー?ロ")
UNNAMED_LEFT = re.compile(r"残り|あと")
UNKNOWN = 'タイマーの時間が分かりませんでした。'
NONE, CANCELLED = '動いているタイマーはありません。', 'はい、タイマーを止めました。'
TOOL = 'Cardputerのタイマーを開始、確認、取り消します。時間が来るとアシスタントが自分で知らせます。'
MINUTES = '開始するときの長さ'


def started(duration):
    return f'{duration}のタイマー、スタート！'


def remaining(duration):
    return f'残り{duration}です。'


def reminder(left, total):
    if not left:
        return f'時間です！{spell(total)}のタイマーが終わりました。'
    return f'残り{spell(left)}です。'
