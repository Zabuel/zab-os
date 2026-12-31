"""Les nombres : en chiffres, ou en kanji."""
import re

from .text import NUMERAL, value


def number(text):
    found = re.search(r'\d{1,3}', text)
    if found:
        return int(found[0])
    found = re.search(NUMERAL, text)
    return value(found[0]) if found else None
