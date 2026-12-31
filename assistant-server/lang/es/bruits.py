import re

ABOUT = 'Ruidos: un eructo o un pedo.'
ORDER = r"^\W*(?:(?:vale|oye|pixel|por favor|puedes)\W+)*(?:(?:haz|hacer|suelta|t[ií]rate|tirarte|echa) )?(?:(?:un|una) )?(?:(?:gran|buen) )?"
END = r"(?:\W+(?:por favor|pixel))*\W*$"
ASKS = {'pet': re.compile(ORDER + r"(?:pedo|p[eé]date)" + END, re.I),
        'rot': re.compile(ORDER + r"(?:eructo|eructa|eructar)" + END, re.I)}
WRITTEN = {'pet': '*pedo*', 'rot': '*eructo*'}
