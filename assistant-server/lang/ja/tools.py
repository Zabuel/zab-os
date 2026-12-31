GEOCODING = 'ja'
WIKIPEDIA = 'ja'
REGION = 'jp-jp'
NOTHING = '何も見つかりませんでした。'
UNKNOWN_TOOL = '知らないツールです。'
DESCRIPTIONS = {
    'meteo': '町の現在の天気と予報。',
    'wikipedia': '百科事典：人物、場所、概念、歴史。',
    'recherche_web': 'インターネット検索：最近の出来事、価格、結果など、変わった可能性のあるもの。',
    'actualites': 'あるテーマの今週のニュース。',
}
DAYS = ['今日', '明日', '明後日', '3日後']
STORM = '雷雨'
SKIES = [(0, '快晴'), (2, '晴れ時々くもり'), (3, 'くもり'), (48, '霧'),
         (57, '霧雨'), (67, '雨'), (77, '雪'), (82, 'にわか雨'), (86, 'にわか雪')]


def unknown_city(city):
    return f'知らない町です：{city}'


def current(place, temperature, sky, wind):
    return f'{place}の現在：{temperature}℃、{sky}、風速 時速{wind}キロ'


def day(name, date, sky, low, high, rain):
    return f'{name}（{date}）：{sky}、{low}℃から{high}℃、降水確率{rain}%'


def failed_http(code):
    return f'調べられませんでした（エラー{code}）。'


def failed(kind):
    return f'調べられませんでした（{kind}）。'
