import re

ABOUT = '翻訳：ありがとうはフランス語で何？'
LANGUAGES = r"(フランス語|英語|スペイン語|ドイツ語|イタリア語|ポルトガル語|中国語|韓国語|ロシア語|アラビア語|オランダ語|ラテン語)"
ASKS = [re.compile(rf"^(.+?)(?:は|って)?{LANGUAGES}で(?:何|なん|どう)"),
        re.compile(rf"^(.+?)を{LANGUAGES}(?:に|で)(?:翻訳|訳し|言う|言って)")]


def think(words, language):
    words = words.strip('「」『』')
    return (f'「{words}」を{language}に訳してください。「{language}では〜と言います」という形の一文で答え、'
            '発音は日本の声が読めるようにカタカナだけで書いてください。ほかの文字は使わないでください。')
