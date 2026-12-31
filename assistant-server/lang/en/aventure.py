import re

ABOUT = "Adventure: tell me an adventure where I'm the hero (with pirates, in space)."
THEMES = ('a magic forest', 'a spaceship', 'a pirate castle', 'a forgotten temple in the jungle',
          'a snowy village where animals talk', 'a city at the bottom of the sea')
ASKS = re.compile(r"\b(?:adventure (?:where|in which) (?:you are|you're|i am|i'm|we are) the hero|"
                  r"(?:tell|start|launch|begin|play|do)\w*(?: (?:me|us))? (?:an |the )?adventure)\b"
                  r"(?:\W+(?:story\W+)?(?P<theme>(?:with|in|on|about|at|among|under)\b[^.!?]{2,60}))?", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|okay|pixel)\W+)*(?:stop|let's stop|quit|the end|end)"
                  r"(?:\W+(?:the adventure|the story|the game|pixel|thanks|thank you|now|there|here))*\W*$", re.I)
RULES = ("You are Pixel and you lead, by voice, an adventure in which the listener is the hero. Theme: {theme}. "
         "Speak simple English, in the present tense, and address the hero as \"you\". Each answer: at most 3 short "
         "sentences for the scene, then exactly two choices, as \"You can ... or ... . What do you do?\". Decide from the "
         "start on a clear goal (a treasure, someone to save) and one or two characters, and keep them until the end. "
         "Respect everything that happened: places, names, objects. The hero only has the objects in the bag: if they "
         "mention another one, say they don't have it. If the answer leaves the story or is impossible, say so in one "
         "sentence and resume the scene. No list, no title, no emoji. The adventure lasts {turns} turns: on the last one, "
         "tell the ending in 4 sentences, without offering choices, and finish with \"The end.\" After your answer, always "
         "add a last line \"BAG:\" followed by the objects the hero really carries, or \"BAG: nothing\".")
MOVE = re.compile(r"^\W*(?:(?:ok|okay|well|so|um|uh)\W+)*(?:i\b|i'm|i'll|we\b|let's|(?:the )?(?:first|second)\b|"
                  r"(?:the )?(?:choice|option)\b)", re.I)
BAG = re.compile(r'\**\bBAG\s*:\s*(.*)', re.I | re.S)
NOTHING = 'nothing'
STOPPED = "Okay, let's stop the adventure there."


def theme(said):
    return f'a story {said}'


def rules(theme, turns):
    return RULES.format(theme=theme, turns=turns)


def opening(turns):
    return f'Start the adventure. (turn 1 of {turns})'


def step(move, turn, turns, bag):
    note = 'last turn: tell the ending' if turn >= turns else f'turn {turn} of {turns}'
    return f"{move} ({note}; hero's bag: {bag})"
