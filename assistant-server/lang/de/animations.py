import re

ABOUT = 'Animationen: ein Zwinkern, ein Tanz.'
SAYS = {'joie': 'Juhu!', 'surprise': 'Oh!', 'triste': 'Schnief...', 'pensif': 'Hm, mal sehen.', 'fache': 'Grrr!',
        'dodo': 'Gute Nacht.', 'clin': 'Und zack!', 'danse': 'Los gehts, ich tanze!', 'rire': 'Ha, ha, ha!',
        'regarde': 'Ich schau mich mal um.', 'grimace': 'Blblbl!', 'tournis': 'Huch, mir wird schwindlig!',
        'baille': 'Uaaaah...', 'tout': 'Schau dir alles an, was ich kann!'}
WORDS = {'joie': r'freude|fröhlich|glücklich|lächel\w*', 'surprise': r'überrasch\w*|erstaunt', 'triste': r'traurig\w*|wein\w*',
         'pensif': r'nachdenklich|überleg\w*|denk nach', 'fache': r'wütend|böse|sauer', 'clin': r'zwinker\w*',
         'danse': r'tanz\w*', 'grimace': r'grimasse', 'tournis': r'schwindlig', 'baille': r'gähn\w*', 'rire': r'lach\w*',
         'regarde': r'(?:schau|guck) dich um|schau nach links', 'tout': r'animationen|gefühle|grimassen|gesichter'}
ORDER = (r"^\W*(?:(?:ok|okay|hey|pixel|los|jetzt|bitte)\W+)*(?:(?:kannst|könntest) du (?:mal )?(?:bitte )?)?"
         r"(?:mach\w*\b|zeig\w*\b|spiel\w*\b|sei\b|tu so\b|tanz\w*|lach\w*|lächel\w*|zwinker\w*|wein\w*|gähn\w*|"
         r"schau dich um|guck dich um|guck (?:traurig|überrascht|böse)|schau (?:traurig|überrascht|böse))")
ALONE = r'^\W*(tanz|lach|lächle|zwinker|weine|gähn|denk nach)\b'
SLEEP = re.compile(r"^\W*(?:(?:ok|okay|hey|pixel|los|jetzt|so)\W+)*(?:schlaf ein|geh (?:schlafen|ins bett)|mach (?:ein )?nickerchen)\b|"
                   r"^\W*(?:(?:ok|okay|pixel)\W+)*(?:schlaf|gute nacht|schlaf gut)(?:\W+(?:jetzt|pixel|schön|gut|bitte))*\W*$", re.I)
VOICE = re.compile(r"\b(stimme|sprich|rede)\b", re.I)
GOOD_NIGHT = 'Gute Nacht...'
TOOL = 'Spielt auf Wunsch eine Animation im Gesicht des Assistenten ab.'
