import re

ABOUT = 'Klänge: spiel zwanzig Minuten lang Regen.'
SOUNDS = [(0, r'weißes rauschen', 'weißes Rauschen'), (1, r'rosa rauschen', 'rosa Rauschen'),
          (2, r'braunes rauschen', 'braunes Rauschen'), (3, r'regen(?:geräusche?)?', 'Regen'),
          (4, r'gewitter|donner', 'ein Gewitter'), (5, r'wellen|meer(?:esrauschen)?|ozean', 'die Wellen'),
          (6, r'wind', 'den Wind'), (7, r'lagerfeuer|kamin(?:feuer)?|feuer', 'das Lagerfeuer'), (8, r'ventilator', 'den Ventilator')]
ANY = '|'.join(f'(?:{said})' for _, said, _ in SOUNDS)
PLAY = re.compile(rf"^\W*(?:(?:ok|okay|hey|pixel|kannst du)\W+)*(?:spiel\w*|mach\w*|start\w*|schalte?)(?: mir)?\s+"
                  rf"(?:(?:den|die|das|ein|eine|einen|etwas|mal) )*(?:(?:zwanzig|dreißig|\d+) minuten (?:lang(?:er|e)? ?)?)?"
                  rf"(?:(?:geräusch(?:e)?|klang) (?:von |vom )(?:dem |der )?)?({ANY})\b", re.I)
LIST = re.compile(r"\bwas kannst du (?:zum (?:einschlafen|entspannen) )?(?:abspielen|spielen)\b|"
                  r"\bwelche (?:klänge|geräusche|sounds)(?: (?:gibt es|hast du|kannst du (?:spielen|abspielen)))?\W*$", re.I)
ALONE = re.compile(rf"^\W*(?:(?:den|die|das|ein|einen) )?({ANY})(?: bitte)?\W*$", re.I)


def which(names):
    return f'Ich kann abspielen: {names}. Was möchtest du?'


def putting(name, duration):
    return f'Ich spiele {name}, {duration} lang.'
