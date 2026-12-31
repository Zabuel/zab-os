import re

ABOUT = 'Noises: a burp or a fart.'
ORDER = (r"^\W*(?:(?:ok|okay|pixel|please)\W+)*(?:(?:can|could|will) you (?:please )?)?"
         r"(?:(?:do|make|let out|give me|let me hear) )?(?:(?:a|an) )?(?:(?:big|small|little|loud) )?(?:one )?")
END = r"(?:\W+(?:please|pixel|for me))*\W*$"
ASKS = {'pet': re.compile(ORDER + r"(?:fart|toot)" + END, re.I),
        'rot': re.compile(ORDER + r"(?:burp|belch)" + END, re.I)}
WRITTEN = {'pet': '*fart*', 'rot': '*burp*'}
