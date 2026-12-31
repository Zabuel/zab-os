"""Programme de la TNT française."""
import re

ENABLED = True
ABOUT = "Programme télé : qu'y a-t-il à la télé ce soir ?"
ASKS = re.compile(r"\bprogrammes? (?:de )?(?:la )?(?:tv|télé\w*)\b|\bà la (?:télé\w*|tv)\b|\bprogramme de ce soir\b|\bquoi la (?:télé\w*|tv)\b", re.I)  # « à la » est parfois avalé
# « il y a quoi sur TF1 ce soir ? » : une chaîne et un moment suffisent
ON = re.compile(r"\b(?:sur|de) (.+)", re.I)
WHEN = re.compile(r"\bce soir\b|\bdemain soir\b|\bmaintenant\b|\ben ce moment\b|\btout de suite\b", re.I)
# Une note, un rappel ou un rendez-vous qui parle de télé n'est pas pour nous
OTHERS = re.compile(r"\b(note|retiens|souviens|rappelle|ajoute|planning|calendrier|agenda|rendez[- ]vous)\b", re.I)
NOW = re.compile(r"\bmaintenant\b|\ben ce moment\b|\btout de suite\b|\blà\b|\bactuellement\b", re.I)
# Ce que la transcription fait de « TF1 »
HEARD = re.compile(r"\b(?:t[eé]u?f+ ?(?:1\b|un\b|in\b|ain\b)|teufin|teffin|tes fins\b)", re.I)
NUMBERS = {'un': '1', 'une': '1', 'deux': '2', 'trois': '3', 'quatre': '4', 'cinq': '5', 'six': '6'}
TOMORROW = re.compile(r'\bdemain\b', re.I)
ON_WORD = re.compile(r'\bsur\b', re.I)
NO_PROGRAMME = "Je n'ai pas le programme pour ce moment-là."
OFFLINE = "La consultation d'internet est désactivée, je ne peux pas lire le programme."
NO_GUIDE = "Je n'arrive pas à récupérer le programme télé."
NO_CHANNEL = "Je ne connais pas cette chaîne : je n'ai que celles de la TNT."


def hour(moment):
    return f'{moment.hour} heures' + (f' {moment.minute:02d}' if moment.minute else '')


def moment(live, tomorrow):
    return 'En ce moment' if live else 'Demain soir' if tomorrow else 'Ce soir'


def one(moment_said, title, start, show, live, after):
    """Une chaîne nommée ; « after » : (début, titre) de l'émission suivante, ou None."""
    then = f' Ensuite, à {hour(after[0])} : {after[1]}.' if after else ''
    since = f'depuis {hour(start)}' if live else f'à {hour(start)}'
    return f'{moment_said} sur {title}, {since} : {show}.{then}'


def several(moment_said, shows):
    """shows : (chaîne, émission)"""
    return f"{moment_said} : " + ' ; '.join(f'sur {title}, {show}' for title, show in shows) + '.'
