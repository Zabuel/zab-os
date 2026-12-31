import re

ABOUT = 'Geräusche: ein Rülpser oder ein Pups.'
ORDER = r"^\W*(?:(?:ok|okay|hey|pixel|bitte|kannst du)\W+)*(?:(?:mach|lass|gib mir) )?(?:(?:mal|bitte) )*(?:(?:ein|einen) )?(?:(?:großen|lauten) )?"
END = r"(?:\W+(?:mal|bitte|pixel))*\W*$"
ASKS = {'pet': re.compile(ORDER + r"(?:pups\w*|furz\w*)(?: fahren)?" + END, re.I),
        'rot': re.compile(ORDER + r"(?:rülps\w*)" + END, re.I)}
WRITTEN = {'pet': '*pups*', 'rot': '*rülps*'}
