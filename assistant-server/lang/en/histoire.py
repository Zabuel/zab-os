import re

ABOUT = 'Stories: tell me a bedtime story.'
FOLDER = 'en'  # sous-dossier de stories/
ASKS = re.compile(r"\btell (?:me |us )?(?:a|one|the) (?:short |little |nice )?(?:bedtime )?story\b(?! of\b)|\bbedtime story\b", re.I)
NIGHT = re.compile(r"\b(bedtime|before (?:i |we )?(?:go to )?(?:bed|sleep)|(?:to )?(?:fall|get to) (?:a)?sleep|to sleep)\b", re.I)
GOOD_NIGHT = 'Good night.'


def think(question, night):
    return (f'Request: "{question}". Tell an original and gentle story, in six to eight short sentences, without a title.'
            + (" It is the bedtime story: end calmly, then wish good night, without any question." if night else ''))
