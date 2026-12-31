import re

ABOUT = 'Gedächtnis: merk dir, dass das Auto auf Ebene 2 steht.'
KEEP = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel|bitte)\W+)*(?:merk dir|merke dir|behalte|vergiss nicht)"
                  r"(?:[\s,]*(?:bitte )?dass\s+|\s*:\s*|\s*,\s*)(.+)$", re.I)
WHERE = re.compile(r"\b(?:wo (?:ist|sind|steht|stehen|liegt|liegen|habe ich|hab ich)|was (?:ist|war))\s+(.+?)"
                   r"(?: (?:geparkt|hingelegt|abgestellt|gelassen))?\W*$", re.I)
ALL = re.compile(r"\bwas hast du dir gemerkt\b|\bwas weißt du noch\b", re.I)
FORGET = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel|bitte)\W+)*vergiss\s+(?!nicht\b)(.+)$", re.I)
SMALL = {'der', 'die', 'das', 'den', 'dem', 'mein', 'meine', 'meinen', 'ein', 'eine', 'ich', 'dass', 'ist', 'sind', 'es'}
# L'allemand met le verbe à la fin : le sujet s'arrête au verbe ou au lieu
VERB = re.compile(r"\b(ist|sind|steht|stehen|liegt|liegen|auf|in|im|an|am|unter|neben|bei|beim|hinter|vor)\b", re.I)
EVERYTHING = re.compile(r"alles\b.*", re.I)
KEPT, NOTHING, ALL_GONE, GONE = ('Okay, ich merke es mir.', 'Ich habe mir noch nichts gemerkt.', 'Erledigt, ich habe alles vergessen.',
                                 'Vergessen.')


def recall(facts):
    return 'Ich habe mir gemerkt: ' + ' ; '.join(facts) + '.'


def told(fact):
    return f'Du hast mir gesagt: {fact}.'
