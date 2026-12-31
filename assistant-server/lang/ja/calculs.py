import re

ABOUT = '計算と単位の変換：80の15パーセントは？'
NUMBER = r'\d+(?:\.\d+)?'
OPERATORS = {'+': '+', 'たす': '+', '足す': '+', 'プラス': '+', '-': '-', 'ひく': '-', '引く': '-', 'マイナス': '-',
             'x': '*', '×': '*', '*': '*', 'かける': '*', '掛ける': '*', '/': '/', '÷': '/', 'わる': '/', '割る': '/'}
OPERATOR = r'(?:たす|足す|プラス|ひく|引く|マイナス|かける|掛ける|わる|割る|[-+x×*/÷])'
SUM = re.compile(rf"^({NUMBER}(?:\s*{OPERATOR}\s*{NUMBER})+)\s*(?:は|って)?(?:いくつ|いくら|何|なに|=)?(?:ですか|になる)?[?!]*$")
PERCENT = re.compile(rf"({NUMBER})(?:%|パーセント)?\s*(?:の|-)\s*({NUMBER})\s*(?:%|パーセント)")
UNITS = {r'キロメートル|km': ('length', 1000, 'キロメートル'), r'メートル': ('length', 1, 'メートル'),
         r'センチ(?:メートル)?|cm': ('length', 0.01, 'センチ'), r'マイル': ('length', 1609.344, 'マイル'),
         r'フィート': ('length', 0.3048, 'フィート'), r'インチ': ('length', 0.0254, 'インチ'),
         r'キロ(?:グラム)?|kg': ('mass', 1, 'キロ'), r'グラム': ('mass', 0.001, 'グラム'),
         r'ポンド': ('mass', 0.45359237, 'ポンド'), r'オンス': ('mass', 0.0283495, 'オンス'),
         r'リットル': ('volume', 1, 'リットル'), r'ミリリットル|ml': ('volume', 0.001, 'ミリリットル'),
         r'ガロン': ('volume', 3.785411784, 'ガロン'), r'摂氏|℃|°c': ('heat', 'c', '摂氏'), r'華氏|°f': ('heat', 'f', '華氏')}
# Les plus longues d'abord : « キロメートル » avant « キロ »
UNITS = dict(sorted(UNITS.items(), key=lambda item: -len(item[0].split('|')[0])))
UNIT = '|'.join(f'(?:{name})' for name in UNITS)
CONVERT = re.compile(rf"({NUMBER})\s*度?\s*({UNIT})(?:は|を)(?:何)?\s*({UNIT})")
REVERSED = re.compile(rf"何\s*({UNIT})\s*(?:は|か)\s*({NUMBER})\s*({UNIT})")


def normalize(question):
    text = question.lower()
    text = re.sub(r'(?<=\d),(?=\d{3})', '', text)
    text = re.sub(r'(摂氏|華氏)(\d+(?:\.\d+)?)度?', r'\2\1', text)  # « 摂氏20度 » -> « 20摂氏 »
    return re.sub(r'(?<=\d)点(?=\d)', '.', text)


def number(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return 'マイナス' + text[1:] if text.startswith('-') else text


def equals(value):
    return f'答えは{value}です。'


def converted(value, name):
    return f'約{value}{name}です。'


INCOMPARABLE = 'その二つの単位は比べられません。'
BY_ZERO = 'ゼロで割ることはできません！'
