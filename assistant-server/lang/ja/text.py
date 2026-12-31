"""Outils communs au japonais, qui n'a pas d'espaces entre les mots."""
import re
import unicodedata

KANJI = {'〇': 0, '零': 0, '一': 1, '二': 2, '三': 3, '四': 4, '五': 5, '六': 6, '七': 7, '八': 8, '九': 9}
NUMERAL = '[〇零一二三四五六七八九十百]+'
COUNTED = r'(?=\s*(?:分|秒|時|日|月|回|パーセント|%|階|個|キロ|グラム|メートル|センチ|マイル|リットル|度|たす|足す|ひく|引く|かける|掛ける|わる|割る|つ目))'
JAPANESE = r'[぀-ヿ一-鿿々ー]'


def value(numeral):
    """« 二十五 » -> 25."""
    total = digit = 0
    for c in numeral:
        if c == '百':
            total, digit = total + (digit or 1) * 100, 0
        elif c == '十':
            total, digit = total + (digit or 1) * 10, 0
        else:
            digit = digit * 10 + KANJI[c]
    return total + digit


def normalize(text):
    """Chiffres et signes en largeur simple, nombres en kanji devant un compteur, sans espaces ni point final."""
    text = unicodedata.normalize('NFKC', text).strip()
    text = re.sub(rf'(?<={JAPANESE})\s+(?=\S)|(?<=\S)\s+(?={JAPANESE})', '', text)
    text = re.sub(rf'{NUMERAL}{COUNTED}|(?<=午前)(?:{NUMERAL})|(?<=午後)(?:{NUMERAL})', lambda m: str(value(m[0])), text)
    return text.rstrip('。.、 ')


class Either:
    """Plusieurs tournures pour la même demande : la première qui convient."""
    def __init__(self, *patterns):
        self.patterns = [re.compile(p, re.I) for p in patterns]

    def search(self, text):
        return next((found for found in (p.search(text) for p in self.patterns) if found), None)


def tokens(text, ignored=r'から|誕生日|予定|カレンダー|スケジュール|約束|次の|私の'):
    """De quoi comparer deux noms : les caractères qui portent le sens."""
    text = re.sub(ignored, '', unicodedata.normalize('NFKC', text.lower()))
    return {c for c in text if c.isalnum() and c not in 'はがをにでのともへやねよか'}
