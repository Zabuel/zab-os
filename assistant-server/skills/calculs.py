"""Calculs et conversions, faits par le PC plutôt que devinés par le modèle."""
import re

from . import Result

ABOUT = 'Calculs et conversions : 15 pour cent de 80.'
NUMBER = r'\d+(?:\.\d+)?'
OPERATORS = {'+': '+', 'plus': '+', '-': '-', 'moins': '-', 'x': '*', '×': '*', '*': '*', 'fois': '*',
             'multiplié par': '*', '/': '/', '÷': '/', 'divisé par': '/'}
OPERATOR = r'(?:multiplié par|divisé par|plus|moins|fois|[-+x×*/÷])'
SUM = re.compile(rf"^\W*(?:(?:ok|pixel)\W+)*(?:(?:combien (?:font|fait|ça fait)|calcule(?:[- ]moi)?|ça fait combien)\W+)?"
                 rf"({NUMBER}(?:\s*{OPERATOR}\s*{NUMBER})+)\s*(?:égale?|=)?\W*(?:ça fait combien)?\W*$")
PERCENT = re.compile(rf"({NUMBER})\s*(?:%|pour ?cents?)\s*(?:de |d'|sur )({NUMBER})")
# nom : (famille, valeur dans l'unité de base, ce qu'on dit)
UNITS = {r'kilom[èe]tres?|km': ('length', 1000, 'kilomètres'), r'm[èe]tres?': ('length', 1, 'mètres'),
         r'centim[èe]tres?|cm': ('length', 0.01, 'centimètres'), r'miles?': ('length', 1609.344, 'miles'),
         r'pieds?': ('length', 0.3048, 'pieds'), r'pouces?': ('length', 0.0254, 'pouces'),
         r'kilos?|kilogrammes?|kg': ('mass', 1, 'kilos'), r'grammes?': ('mass', 0.001, 'grammes'),
         r'livres?': ('mass', 0.45359237, 'livres'), r'onces?': ('mass', 0.0283495, 'onces'),
         r'litres?': ('volume', 1, 'litres'), r'centilitres?|cl': ('volume', 0.01, 'centilitres'),
         r'millilitres?|ml': ('volume', 0.001, 'millilitres'), r'gallons?': ('volume', 3.785411784, 'gallons'),
         r'(?:degr[ée]s? )?celsius': ('heat', 'c', 'degrés Celsius'),
         r'(?:degr[ée]s? )?fahrenheit': ('heat', 'f', 'degrés Fahrenheit')}
UNIT = '|'.join(f'(?:{name})' for name in UNITS)
CONVERT = re.compile(rf"({NUMBER})\s*({UNIT})\b\s*(?:en|vers|font combien (?:de |d'|en ))\s*({UNIT})\b")
REVERSED = re.compile(rf"combien (?:de |d')({UNIT})\b\s*(?:font|dans|pour|il y a dans)\s*({NUMBER})\s*({UNIT})\b")


def unit(said):
    return next(value for name, value in UNITS.items() if re.fullmatch(name, said))


def spoken(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return ('moins ' + text[1:] if text.startswith('-') else text).replace('.', ' virgule ')


def convert(amount, source, target):
    (family, a, _), (other, b, name) = unit(source), unit(target)
    if family != other:
        return Result('Ces deux unités ne se comparent pas.', 'pensif')
    if family == 'heat':
        result = amount if a == b else amount * 9 / 5 + 32 if a == 'c' else (amount - 32) * 5 / 9
    else:
        result = amount * a / b
    return Result(f'Ça fait environ {spoken(result)} {name}.', 'joie')


def compute(expression):
    tokens = re.findall(rf'{NUMBER}|{OPERATOR}', expression)
    terms, signs = [float(tokens[0])], []
    for symbol, value in zip(tokens[1::2], map(float, tokens[2::2])):
        sign = OPERATORS[symbol]
        if sign == '*':
            terms[-1] *= value
        elif sign == '/':
            terms[-1] /= value
        else:
            terms.append(value)
            signs.append(sign)
    total = terms[0]
    for sign, value in zip(signs, terms[1:]):
        total += value if sign == '+' else -value
    return total


def handle(question, state):
    text = re.sub(r'(?<=\d)\s*(?:,|virgule)\s*(?=\d)', '.', question.lower().replace('’', "'"))
    text = re.sub(r'(?<=\d)[\s\u202f](?=\d{3}\b)', '', text)
    found = PERCENT.search(text)
    if found:
        return Result(f'Ça fait {spoken(float(found[1]) * float(found[2]) / 100)}.', 'joie')
    found = CONVERT.search(text)
    if found:
        return convert(float(found[1]), found[2], found[3])
    found = REVERSED.search(text)
    if found:
        return convert(float(found[2]), found[3], found[1])
    found = SUM.search(text)
    if found:
        try:
            return Result(f'Ça fait {spoken(compute(found[1]))}.', 'joie')
        except ZeroDivisionError:
            return Result('On ne peut pas diviser par zéro !', 'surprise')
