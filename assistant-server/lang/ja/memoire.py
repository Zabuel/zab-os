import re

from .text import tokens  # noqa: F401  (skills/memoire.py)

ABOUT = '記憶：車は2階にあると覚えて。'
KEEP = re.compile(r"^(.+?)(?:こと)?(?:を|って|と)(?:覚えて|おぼえて|忘れないで|記憶して)(?:おいて)?(?:ね|よ)?(?:ください)?[!]*$")
WHERE = re.compile(r"^(.+?)(?:は|って)?(?:どこ|何階)")
ALL = re.compile(r"何を覚えて|覚えていること|覚えてること")
FORGET = re.compile(r"^(.+?)(?:のこと)?(?:を|は)?忘れて(?:ね|ください)?[!]*$")
SMALL = set()
VERB = re.compile(r"は|が")
EVERYTHING = re.compile(r"(?:全部|すべて|ぜんぶ).*")
KEPT, NOTHING, ALL_GONE, GONE = 'はい、覚えておきます。', 'まだ何も覚えていません。', 'はい、全部忘れました。', '忘れました。'


def recall(facts):
    return '覚えているのは：' + '、'.join(facts) + '。'


def told(fact):
    return f'こう言っていましたよ：{fact}。'
