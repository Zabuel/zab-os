import re

ABOUT = 'Dolmetscher: sei mein Dolmetscher für Französisch.'
LANGUAGES = {'französisch': 'fr', 'englisch': 'en', 'spanisch': 'es', 'italienisch': 'it', 'portugiesisch': 'pt',
             'niederländisch': 'nl', 'chinesisch': 'zh', 'japanisch': 'ja'}
ASKS = re.compile(r"\b(?:sei|spiel|starte|aktiviere|mach)(?: (?:den|einen|mein(?:en)?))?\b.{0,30}\bdolmetsche[rn]?\b|"
                  r"\b(?:dolmetsch(?:er)?|übersetzungs|übersetzer)[- ]?modus\b|^\W*(?:(?:ok|okay|hey|pixel)\W+)*(?:\w+er )?dolmetsche[rn]?\b|"
                  r"\bmein dolmetscher\b", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel)\W+)*(?:stopp?|halt|aufhören|hör auf|ende|schluss|fertig|das war's)"
                  r"(?:\W+(?:mit dem |der )?(?:dolmetschen|dolmetscher|übersetzen|übersetzung|pixel|danke|jetzt))*\W*$|"
                  r"^\W*(?:arrête|ストップ|やめて|終わり)\W*$", re.I)
WHICH = 'Sag mir die Sprache, zum Beispiel: Dolmetscher Französisch.'


def missing(name):
    return f'Für {name.capitalize()} habe ich noch keine Stimme: Führe auf dem PC install punkt bat noch einmal aus und sage bei dieser Sprache Ja.'


def starting(name):
    return f'Okay, ich übersetze zwischen Deutsch und {name.capitalize()}.'
