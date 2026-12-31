import re

ABOUT = 'Traducción: cómo se dice gracias en japonés.'
LANGUAGES = (r"(franc[eé]s|ingl[eé]s|alem[aá]n|italiano|portugu[eé]s|japon[eé]s|chino|coreano|ruso|[aá]rabe|neerland[eé]s|"
             r"griego|polaco|sueco|turco|bret[oó]n|corso|lat[ií]n|hindi|vietnamita|tailand[eé]s)")
ASKS = [re.compile(r"\bc[oó]mo (?:se dice|se diría|digo)\s+(.+?)\s+en\s+" + LANGUAGES, re.I),
        re.compile(r"\btrad[uú]ce(?:me)?\s+(.+?)\s+(?:al|a|en)\s+" + LANGUAGES, re.I),
        re.compile(r"(.+?)\s*,?\s+c[oó]mo se dice en\s+" + LANGUAGES, re.I)]


def think(words, language):
    return (f'Traduce «{words}» al {language}. Responde con una sola frase de la forma «En {language} se dice …», escribiendo '
            'la pronunciación solo con la ortografía española, para que una voz española la lea. Ningún otro alfabeto.')
