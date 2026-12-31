import re

ABOUT = 'Histoires : raconte-moi une histoire du soir.'
FOLDER = ''  # sous-dossier de stories/
ASKS = re.compile(r"\braconte[rz]?(?:[- ](?:moi|nous))? (?:une|l')\s*(?:petite |courte |jolie )?histoire\b(?! de (?:france|la |l'))|"
                  r"\bhistoire du soir\b|\bhistoire pour (?:dormir|m'endormir)\b", re.I)
NIGHT = re.compile(r"\b(du soir|pour (?:dormir|m'endormir|s'endormir)|avant de dormir)\b", re.I)
GOOD_NIGHT = 'Bonne nuit.'


def think(question, night):
    return (f'Demande : « {question} ». Raconte une histoire originale et douce, en six à huit phrases courtes, '
            "sans titre." + (" C'est l'histoire du soir : termine au calme, puis souhaite bonne nuit, sans question."
                             if night else ''))
