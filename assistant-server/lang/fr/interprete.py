import re

ABOUT = "Interprète : fais l'interprète en anglais."
LANGUAGES = {'anglais': 'en', 'espagnol': 'es', 'allemand': 'de', 'italien': 'it', 'portugais': 'pt',
             'néerlandais': 'nl', 'chinois': 'zh', 'japonais': 'ja'}
ASKS = re.compile(r"\b(?:fais|faire|sois|joue|active|lance|mets)(?:[- ]moi)?\b.{0,20}\binterpr[eèé]te\b|"
                  r"\bmode (?:interprète|traduction)\b|^\W*(?:(?:ok|pixel)\W+)*interpr[eèé]te\b|\bmon interprète\b", re.I)
STOP = re.compile(r"^\W*(?:(?:ok|pixel)\W+)*(?:stop|stoppe|arrête|arrêtez|arrêter|fin|terminé|c'est fini|stop it|that's all)"
                  r"(?:\W+(?:l'interprète|la traduction|pixel|merci))*\W*$|^\W*(?:ストップ|やめて|終わり)\W*$", re.I)
WHICH = 'Dis-moi la langue, par exemple : interprète anglais.'


def missing(name):
    return f"Je n'ai pas encore la voix pour parler {name} : sur le PC, relance install point bat et réponds oui pour cette langue."


def starting(name):
    article = "l'" if name[0] in 'aei' else 'le '
    return f"D'accord, je traduis entre le français et {article}{name}."
