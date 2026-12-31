"""Les heures dites en japonais."""
import re

CLOCK = (r"(?:(?P<half>午前|午後|朝|夜|晩|夕方|昼|深夜)の?)?(?P<hour>正午|真夜中|\d{1,2}時(?!間))"
         r"(?:(?P<minutes>半|\d{1,2}分)(?!間|後))?")


def read(found, sentence=''):
    """(heures, minutes, précisé) sur 24 heures, ou None."""
    text = found['hour']
    if text in ('正午', '真夜中'):
        return (12 if text == '正午' else 0), 0, True
    hour = int(text[:-1])
    said = found['minutes'] or ''
    minutes = 30 if said == '半' else int(said[:-1]) if said else 0
    part = found['half'] or ''
    if not part:
        part = next((p for p in ('今夜', '今晩', '今朝') if p in sentence), '')
    later = part in ('午後', '夜', '晩', '夕方', '今夜', '今晩') or part == '昼' and hour < 6
    night = part in ('夜', '晩', '深夜', '今夜', '今晩') and (hour == 12 or hour < 5)  # « 夜の2時 » : après minuit
    early = part in ('午前', '朝', '深夜', '今朝')
    exact = bool(part) or not 1 <= hour <= 11
    if night:
        hour %= 12
    elif later and hour < 12:
        hour += 12
    elif early and hour == 12:
        hour = 0
    return (hour, minutes, exact) if hour < 24 and minutes < 60 else None


def spell(hour, minutes):
    if (hour, minutes) == (12, 0):
        return '正午'
    part = '深夜' if hour < 4 else '朝' if hour < 11 else '昼' if hour < 14 else '午後' if hour < 18 else '夜'
    return f'{part}の{hour % 12 or 12 if hour != 12 else 12}時' + (f'{minutes}分' if minutes else '')


def at(hour, minutes):
    return f'{spell(hour, minutes)}に'
