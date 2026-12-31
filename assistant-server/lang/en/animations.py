import re

ABOUT = 'Animations: a wink, a dance.'
SAYS = {'joie': 'Yippee!', 'surprise': 'Oh!', 'triste': 'Sniff...', 'pensif': 'Hmm, let me see.', 'fache': 'Grrr!',
        'dodo': 'Good night.', 'clin': 'There you go!', 'danse': "Here we go, I'm dancing!", 'rire': 'Ha ha ha!',
        'regarde': "I'm having a look.", 'grimace': 'Blblbl!', 'tournis': "Whoa, I'm dizzy!", 'baille': 'Yaaaawn...',
        'tout': 'Look at everything I can do!'}
WORDS = {'joie': r'joy\w*|happy|smile', 'surprise': r'surpris\w*|amazed|astonished', 'triste': r'sad\w*|cry\w*',
         'pensif': r'thoughtful|thinking|think', 'fache': r'angry|anger|mad|upset', 'clin': r'wink\w*',
         'danse': r'danc(?:e|es|ing)', 'grimace': r'(?:funny )?face|grimace', 'tournis': r'dizzy',
         'baille': r'yawn\w*', 'rire': r'laugh\w*', 'regarde': r'look (?:around|left)',
         'tout': r'animations?|emotions|expressions|faces'}
LEAD = r"^\W*(?:(?:ok|okay|pixel|please|now|hey|so)\W+)*(?:(?:can|could|will) you (?:please )?)?"
ORDER = LEAD + (r"(?:(?:do|show(?: me)?|play|pull) (?:a|an|the|your|some|me a)\b|make (?:a|an|the|your|some)\b|be\b|act\b|"
                r"(?:dance|laugh|smile|wink|cry|yawn|look)\b)")
ALONE = r'^\W*(dance|laugh|smile|think|wink|cry|yawn|look around)\b'
SLEEP = re.compile(r"^\W*(?:(?:ok|okay|now|well|pixel|you can|can you)\W+)*(?:go to (?:sleep|bed)|fall asleep|"
                   r"(?:take|have) a nap)\b|^\W*(?:(?:ok|okay|now|pixel)\W+)*(?:sleep|good ?night|sleep well)"
                   r"(?:\W+(?:now|pixel|well|please))*\W*$")
VOICE = re.compile(r"\b(voice|speak|talk)\b", re.I)
GOOD_NIGHT = 'Good night...'
TOOL = "Plays an animation on the assistant's face, when asked."
