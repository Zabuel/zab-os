import re

ABOUT = 'お話：寝る前のお話をして。'
FOLDER = 'ja'
ASKS = re.compile(r"(?:お話|物語|昔話|おとぎ話)(?:を(?:して|聞かせて|読んで|ひとつ)|して|聞かせて|お願い)|寝る前の(?:お話|物語)")
NIGHT = re.compile(r"寝る前|おやすみの|寝かしつけ")
GOOD_NIGHT = 'おやすみなさい。'


def think(question, night):
    return (f'お願い：「{question}」。やさしいオリジナルのお話を、短い文6つから8つで、題名なしで話してください。'
            + ('寝る前のお話です。静かに終わって、質問はせず、おやすみと言ってください。' if night else ''))
