import re

ABOUT = 'Übersetzen: was heißt danke auf Japanisch.'
LANGUAGES = (r"(französisch|englisch|spanisch|italienisch|portugiesisch|japanisch|chinesisch|koreanisch|russisch|arabisch|"
             r"niederländisch|griechisch|polnisch|schwedisch|türkisch|bretonisch|korsisch|latein|hindi|vietnamesisch|thai)")
ASKS = [re.compile(r"\b(?:was (?:heißt|bedeutet)|wie sagt man|wie heißt)\s+(.+?)\s+auf\s+" + LANGUAGES, re.I),
        re.compile(r"\bübersetz\w*\s+(.+?)\s+(?:ins|auf|in)\s+" + LANGUAGES, re.I)]


def think(words, language):
    name = language.capitalize()
    return (f'Übersetze »{words}« auf {name}. Antworte mit einem einzigen Satz der Form »Auf {name} sagt man …« und schreibe '
            'die Aussprache nur in deutscher Schreibweise, damit eine deutsche Stimme sie vorlesen kann. Kein anderes Alphabet.')
