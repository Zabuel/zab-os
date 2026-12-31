import re

from .rappels import clock

ABOUT = '目覚まし：7時に起こして。'
ASKS = re.compile(r"起こして|(?:目覚まし|アラーム)を?(?:セット|かけ|設定|お願い|して|入れ)")
IN = re.compile(r"\d+(?:分|時間)(?:半)?後")
WHAT_TIME = '何時に起こしますか？例えば「7時に起こして」と言ってください。'
TOO_FAR = 'アラームは24時間以内です。カレンダーに入れてください。'


def armed(at):
    return f'{clock(at)}アラームをセットしました。この画面のままにしてね。もう聞こえません。'
