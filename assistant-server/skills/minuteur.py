"""Minuteur avec rappels. Le Cardputer décompte lui-même : le PC peut s'éteindre ensuite."""
import re

from . import Result

ABOUT = 'Minuteur : minuteur dix minutes.'
LONGEST = 12 * 3600
MARKS = (600, 300, 60)  # rappels quand il reste 10, 5 et 1 minutes
WORDS = {'un': '1', 'une': '1', 'deux': '2', 'trois': '3', 'quatre': '4', 'cinq': '5', 'six': '6', 'sept': '7',
         'huit': '8', 'neuf': '9', 'dix': '10', 'quinze': '15', 'vingt': '20', 'trente': '30'}
ASKS = re.compile(r'\b(minuteur|minuterie|timer|compte à rebours|chrono\w*)\b|'
                  r'\b(préviens|rappelle|réveille|alerte)[- ]moi (dans|quand|d\'ici)\b|'
                  r'\bm\'(alerter|avertir)\b|\bme (prévenir|rappeler|réveiller)\b', re.I)
LEFT = re.compile(r'\b(combien de temps|reste|restant)\b', re.I)
STOP = re.compile(r'\b(annule[rz]?|arrête[rz]?|stoppe[rz]?|supprime[rz]?|coupe[rz]?)\b', re.I)


def seconds(text):
    """« 1 heure et demie », « vingt minutes », « 2 min 30 » -> secondes, 0 si aucune durée."""
    text = text.lower().replace("quart d'heure", '15 minutes').replace('demi-heure', '30 minutes')
    text = re.sub(r'\b(' + '|'.join(WORDS) + r')\b(?=[ -](heures?|minutes?|secondes?)\b)',
                  lambda m: WORDS[m[1]], text)
    text = re.sub(r'(\d+) (heures?|minutes?) et demie?', lambda m: f"{m[1]} {m[2]} 30 "
                  f"{'minutes' if m[2].startswith('h') else 'secondes'}", text)
    total = 0
    for value, unit, rest in re.findall(r'(\d+)\s*(heures?\b|h(?![a-zé])|minutes?\b|min(?![a-zé])|secondes?\b)(?:\s*(\d+)\b(?!\s*[hms]))?',
                                        text):
        scale = 3600 if unit.startswith('h') else 60 if unit.startswith('min') else 1
        total += int(value) * scale + (int(rest) * scale // 60 if rest else 0)
    return total


def spell(total):
    hours, minutes, secs = total // 3600, total % 3600 // 60, total % 60
    parts = [f'{n} {name}{"s" if n > 1 else ""}' for n, name in
             ((hours, 'heure'), (minutes, 'minute'), (secs, 'seconde')) if n]
    return ' et '.join(parts) or '0 seconde'


def start(total):
    total = min(int(total), LONGEST)
    if total < 5:
        return Result("Je n'ai pas compris la durée du minuteur.", 'pensif')
    marks = [m for m in MARKS if m <= total * 0.8] + [0]
    return Result(f'C\'est parti pour {spell(total)} !', 'joie', f"{total};{','.join(map(str, marks))}")


def remaining(state):
    left = state.get('timer', 0)
    return Result(f'Il reste {spell(left)}.') if left else Result("Aucun minuteur n'est lancé.", 'neutre')


def stop(state):
    if not state.get('timer'):
        return Result("Aucun minuteur n'est lancé.", 'neutre')
    return Result("D'accord, minuteur annulé.", 'neutre', '0;')


def handle(question, state):
    if re.search(r'\b(à|a) (\d{1,2} ?(h|heures?)(?![a-zé])|midi|minuit)|pomodoro', question, re.I):
        return None  # une heure précise : c'est un rappel
    asks = ASKS.search(question)
    if asks and STOP.search(question):
        return stop(state)
    duration = seconds(question)
    if asks and duration:
        return start(duration)
    # « combien de temps reste-t-il ? » ne nomme pas toujours le minuteur
    if LEFT.search(question) and (asks or state.get('timer') and re.search(r'reste.{0,4}(il|t-il)|de temps', question)):
        return remaining(state)


TOOL = {'type': 'function', 'function': {
    'name': 'minuteur',
    'description': "Lance, consulte ou annule le minuteur du Cardputer. L'assistant fera des rappels tout seul.",
    'parameters': {'type': 'object', 'required': ['action'], 'properties': {
        'action': {'type': 'string', 'enum': ['lancer', 'restant', 'annuler']},
        'minutes': {'type': 'number', 'description': 'durée, pour lancer'}}}}}


def run(arguments, state):
    action = arguments.get('action')
    if action == 'annuler':
        return stop(state)
    if action == 'restant':
        return remaining(state)
    return start(float(arguments.get('minutes') or 0) * 60)


def say(request):
    """« total:restant » -> la phrase du rappel."""
    found = re.fullmatch(r'(\d{1,5}):(\d{1,5})', request)
    if not found:
        return None
    total, left = int(found[1]), int(found[2])
    if not left:
        return f'La minuterie de {spell(total)} est terminée.'
    if left == 300:
        return 'Plus que 5 minutes.'
    return 'Plus qu\'une minute !' if left == 60 else f'Il reste {spell(left)}.'
