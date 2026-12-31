import re

ABOUT = 'Geschichten: erzähl mir eine Gutenachtgeschichte.'
FOLDER = 'de'
ASKS = re.compile(r"\berzähl\w*(?: (?:mir|uns))? (?:eine|die) (?:kleine |kurze |schöne )?(?:gute[- ]?nacht[- ]?)?geschichte\b(?! (?:von|der|des)\b)|"
                  r"\bgute[- ]?nacht[- ]?geschichte\b", re.I)
NIGHT = re.compile(r"\bgute[- ]?nacht|\bzum einschlafen\b|\bvor dem (?:schlafen|schlafengehen)\b", re.I)
GOOD_NIGHT = 'Gute Nacht.'


def think(question, night):
    return (f'Wunsch: »{question}«. Erzähl eine originelle und sanfte Geschichte in sechs bis acht kurzen Sätzen, ohne Titel.'
            + (' Es ist die Gutenachtgeschichte: Ende ruhig und wünsche gute Nacht, ohne eine Frage.' if night else ''))
