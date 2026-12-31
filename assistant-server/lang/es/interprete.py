import re

ABOUT = 'Intérprete: haz de intérprete de francés.'
LANGUAGES = {'francés': 'fr', 'inglés': 'en', 'alemán': 'de', 'italiano': 'it', 'portugués': 'pt', 'neerlandés': 'nl',
             'chino': 'zh', 'japonés': 'ja'}
ASKS = re.compile(r"\b(?:haz|s[eé]|act[uú]a|activa|inicia)(?: de| como)?\b.{0,20}\bint[eé]rprete\b|"
                  r"\bmodo (?:int[eé]rprete|traducci[oó]n|traductor)\b|^\W*(?:(?:vale|oye|pixel)\W+)*int[eé]rprete\b|"
                  r"\bmi int[eé]rprete\b|^\W*(?:(?:vale|oye|pixel)\W+)*interpreta\b", re.I)
STOP = re.compile(r"^\W*(?:(?:vale|oye|pixel)\W+)*(?:stop|para|basta|fin|terminado|ya est[aá])"
                  r"(?:\W+(?:el int[eé]rprete|la traducci[oó]n|de traducir|pixel|gracias))*\W*$|"
                  r"^\W*(?:arr[eê]te|ストップ|やめて|終わり)\W*$", re.I)
WHICH = 'Dime el idioma, por ejemplo: intérprete francés.'


def missing(name):
    return f'Todavía no tengo la voz para hablar {name}: en el PC, vuelve a ejecutar install punto bat y responde que sí a ese idioma.'


def starting(name):
    return f'Vale, traduzco entre el español y el {name}.'
