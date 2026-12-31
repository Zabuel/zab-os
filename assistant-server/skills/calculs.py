"""Calculs et conversions, faits par le PC plutôt que devinés par le modèle."""
import re

import lang

from . import Result


def unit(said):
    return next(value for name, value in lang.of(__name__).UNITS.items() if re.fullmatch(name, said))


def convert(amount, source, target):
    say = lang.of(__name__)
    (family, a, _), (other, b, name) = unit(source), unit(target)
    if family != other:
        return Result(say.INCOMPARABLE, 'pensif')
    if family == 'heat':
        result = amount if a == b else amount * 9 / 5 + 32 if a == 'c' else (amount - 32) * 5 / 9
    else:
        result = amount * a / b
    return Result(say.converted(say.number(result), name), 'joie')


def compute(expression):
    say = lang.of(__name__)
    tokens = re.findall(rf'{say.NUMBER}|{say.OPERATOR}', expression)
    terms, signs = [float(tokens[0])], []
    for symbol, value in zip(tokens[1::2], map(float, tokens[2::2])):
        sign = say.OPERATORS[symbol]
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
    say = lang.of(__name__)
    text = say.normalize(question)
    found = say.PERCENT.search(text)
    if found:
        return Result(say.equals(say.number(float(found[1]) * float(found[2]) / 100)), 'joie')
    found = say.CONVERT.search(text)
    if found:
        return convert(float(found[1]), found[2], found[3])
    found = say.REVERSED.search(text)
    if found:
        return convert(float(found[2]), found[3], found[1])
    found = say.SUM.search(text)
    if found:
        try:
            return Result(say.equals(say.number(compute(found[1]))), 'joie')
        except ZeroDivisionError:
            return Result(say.BY_ZERO, 'surprise')
