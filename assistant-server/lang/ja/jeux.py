import re

from .numbers import number  # noqa: F401  (lo lee la skill)

ABOUT = 'ゲーム：じゃんけん、数当て、魔法の玉、サイコロ。'
BALL = ['星がはっきり言ってるよ：はい、絶対にはい！', 'うーん…見えた…答えはいいえ。', '霧が晴れた…さあ、やってみよう！',
        '私の玉はだめだと言ってる。しかも機嫌が悪い。', '星に書いてある：はい。', 'それはやめた方がいいと思うな。',
        '答えがぼやけてる…おやつの後でもう一度聞いて。', 'もちろん。行こう！', '精霊は迷ってる…でも、たぶんはい。', 'それはだめ！']


def choice(text):
    if re.search(r'グー|ぐー|石', text):
        return 'pierre'
    if re.search(r'チョキ|ちょき|はさみ|ハサミ', text):
        return 'ciseaux'
    return 'feuille' if re.search(r'パー|ぱー|紙', text) else None


CHOICES = {'pierre': 'グー', 'feuille': 'パー', 'ciseaux': 'チョキ'}
RPS = re.compile(r"じゃんけん|ジャンケン")
GUESS = re.compile(r"数当て|数字当て|数を当て|数字を当て")
COIN = re.compile(r"コイントス|コインを投げ|表か裏|裏か表")
DIE = re.compile(r"(?:サイコロ|さいころ)を?(?:振って|ふって|投げて|転がして)")
MAGIC = re.compile(r"魔法の玉|マジックボール|べき(?:かな|ですか|かしら)?[?]*$")
BARE_MAGIC = re.compile(r"(?:魔法の玉|マジックボール)[!?]*$")
QUIT = re.compile(r"やめ|降参|終わり|おわり|ストップ|ギブアップ")
SIDES = ['表', '裏']
HINTS = {'chifoumi': 'グー チョキ パー', 'nombre': '数字'}
GO_RPS = 'いくよ！グー、チョキ、パー、どれにする？'
GO_GUESS = '1から100までの数字を考えたよ。当ててみて！'
ASK_MAGIC = '「…するべきかな？」と、魔法の玉に質問してください。'
NOT_A_NUMBER = '分かりませんでした。数字を言ってください。'


def tie(mine):
    return f'私も{mine}！あいこだね。'


def i_win(mine):
    return f'{mine}！私の勝ち、やった！'


def you_win(mine):
    return f'{mine}…あなたの勝ち。くやしいなあ。'


def coin(side):
    return f'出たのは…{side}！'


def die(value):
    return f'サイコロが転がって…{value}！'


def stopped(secret):
    hint = f'答えは{secret}でした。' if secret is not None else ''
    return f'はい、ここまでにしよう。{hint}'


def found(guess, tries):
    return f'すごい！正解は{guess}、{tries}回で当たり！'


def miss(guess, bigger, hint):
    return f'{guess}？もっと{"大きい" if bigger else "小さい"}よ。{hint}'


BURNING = ['すごく近い！', 'あとちょっと！']
WARMER = ['近づいてる！', 'いい感じ！']
COLDER = ['遠くなった！', 'あれ、離れてるよ。']
SAME_DISTANCE = 'さっきと同じ距離だよ！'
