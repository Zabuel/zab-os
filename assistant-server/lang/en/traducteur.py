import re

ABOUT = 'Translation: how do you say thank you in Japanese.'
LANGUAGES = (r"(french|spanish|german|italian|portuguese|japanese|chinese|korean|russian|arabic|dutch|greek|polish|"
             r"swedish|turkish|breton|corsican|latin|hindi|vietnamese|thai)")
ASKS = [re.compile(r"\bhow (?:do|would) (?:you|we|i) say\s+(.+?)\s+in\s+" + LANGUAGES, re.I),
        re.compile(r"\btranslate\s+(.+?)\s+(?:in|into|to)\s+" + LANGUAGES, re.I),
        re.compile(r"\bwhat(?: is|'s)\s+(.+?)\s+in\s+" + LANGUAGES + r"\W*$", re.I)]


def think(words, language):
    name = language.capitalize()
    return (f'Translate "{words}" into {name}. Answer with a single sentence of the form "In {name}, you say …", '
            "writing the pronunciation with English spelling only, so that an English voice can read it. No other alphabet.")
