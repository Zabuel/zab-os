import re

ABOUT = 'Calculations and conversions: 15 percent of 80.'
NUMBER = r'\d+(?:\.\d+)?'
OPERATORS = {'+': '+', 'plus': '+', '-': '-', 'minus': '-', 'x': '*', '×': '*', '*': '*', 'times': '*',
             'multiplied by': '*', '/': '/', '÷': '/', 'divided by': '/', 'over': '/'}
OPERATOR = r'(?:multiplied by|divided by|plus|minus|times|over|[-+x×*/÷])'
SUM = re.compile(rf"^\W*(?:(?:ok|okay|pixel)\W+)*(?:(?:how much is|what is|what's|calculate|compute)\W+)?"
                 rf"({NUMBER}(?:\s*{OPERATOR}\s*{NUMBER})+)\s*(?:equals?|=)?\W*$")
PERCENT = re.compile(rf"({NUMBER})\s*(?:%|per ?cent)\s*of\s*({NUMBER})")
UNITS = {r'kilomet(?:er|re)s?|km': ('length', 1000, 'kilometres'), r'met(?:er|re)s?': ('length', 1, 'metres'),
         r'centimet(?:er|re)s?|cm': ('length', 0.01, 'centimetres'), r'miles?': ('length', 1609.344, 'miles'),
         r'feet|foot': ('length', 0.3048, 'feet'), r'inch(?:es)?': ('length', 0.0254, 'inches'),
         r'kilos?|kilograms?|kg': ('mass', 1, 'kilos'), r'grams?': ('mass', 0.001, 'grams'),
         r'pounds?|lbs?': ('mass', 0.45359237, 'pounds'), r'ounces?|oz': ('mass', 0.0283495, 'ounces'),
         r'lit(?:er|re)s?': ('volume', 1, 'litres'), r'centilit(?:er|re)s?|cl': ('volume', 0.01, 'centilitres'),
         r'millilit(?:er|re)s?|ml': ('volume', 0.001, 'millilitres'), r'gallons?': ('volume', 3.785411784, 'gallons'),
         r'(?:degrees? )?celsius': ('heat', 'c', 'degrees Celsius'),
         r'(?:degrees? )?fahrenheit': ('heat', 'f', 'degrees Fahrenheit')}
UNIT = '|'.join(f'(?:{name})' for name in UNITS)
CONVERT = re.compile(rf"({NUMBER})\s*({UNIT})\b\s*(?:in|to|into|is how many)\s*({UNIT})\b")
REVERSED = re.compile(rf"how many ({UNIT})\b\s*(?:are |is )?(?:there )?(?:in |make )?\s*({NUMBER})\s*({UNIT})\b")


def normalize(question):
    """En anglais la virgule sépare les milliers, et le point les décimales."""
    text = question.lower().replace('’', "'")
    text = re.sub(r'(?<=\d)[,\s\u202f](?=\d{3}\b)', '', text)
    return re.sub(r'(?<=\d)\s*point\s*(?=\d)', '.', text)


def number(value):
    text = f'{value:.2f}'.rstrip('0').rstrip('.')
    return 'minus ' + text[1:] if text.startswith('-') else text


def equals(value):
    return f"That's {value}."


def converted(value, name):
    return f"That's about {value} {name}."


INCOMPARABLE = "Those two units can't be compared."
BY_ZERO = "You can't divide by zero!"
