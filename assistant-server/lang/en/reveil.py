import re

from .rappels import clock

ABOUT = 'Alarm: wake me up at 7.'
ASKS = re.compile(r"\bwake me\b|\bset (?:me )?(?:an |the |my |a )?alarm\b|\balarm (?:at|for)\b", re.I)
IN = re.compile(r"\bin (?:\d|an? |half|\w+ (?:minutes?|hours?))", re.I)
WHAT_TIME = 'What time? Say for example: wake me up at 7.'
TOO_FAR = "The alarm can't go further than twenty-four hours. Put it in the calendar instead."


def armed(at):
    return f"Alarm set for {clock(at)}. Leave me on this page: I can't hear you any more."
