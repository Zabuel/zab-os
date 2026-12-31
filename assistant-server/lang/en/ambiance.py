import re

ABOUT = 'Ambient sounds: play rain for 20 minutes.'
SOUNDS = [(0, r'white noise', 'white noise'), (1, r'pink noise', 'pink noise'), (2, r'brown noise', 'brown noise'),
          (3, r'rain', 'rain'), (4, r'storm|thunder(?:storm)?', 'a thunderstorm'), (5, r'waves|ocean|sea', 'the waves'),
          (6, r'wind', 'the wind'), (7, r'camp ?fire|fire ?place|fire', 'the campfire'), (8, r'fan', 'the fan')]
ANY = '|'.join(f'(?:{said})' for _, said, _ in SOUNDS)
PLAY = re.compile(rf"^\W*(?:(?:ok|okay|pixel|can you|could you|please)\W+)*(?:play|put on|turn on|start|make)(?: me)?\s+"
                  rf"(?:(?:the|a|an|some)\s+)?(?:(?:sounds?|noises?) of (?:the |a )?)?({ANY})\b", re.I)
LIST = re.compile(r"\bwhat can you play\b.*\b(?:sleep|relax)\b|"
                  r"\b(?:what|which) (?:sounds|noises|ambien\w+)(?: (?:do you have|can you (?:play|make)))?\W*$", re.I)
ALONE = re.compile(rf"^\W*(?:(?:the|a|some)\s+)?({ANY})(?: please)?\W*$", re.I)


def which(names):
    return f'I can play: {names}. Which one would you like?'


def putting(name, duration):
    return f'Playing {name} for {duration}.'
