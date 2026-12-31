import re

ABOUT = 'Pomodoro : lance un pomodoro.'
YES = re.compile(r"\b(oui|ouais|ok|d'accord|reprends?|c'est parti|go|allez)\b", re.I)
NO = re.compile(r"\b(non|stop|arrête|fini)\b", re.I)
SCOLD = ['Hé ! La pause est finie depuis un moment. Tu reprends ?', 'Je te vois traîner... Au travail ! Tu reprends ?',
         "Allô ? Ton travail ne va pas se faire tout seul. Tu reprends ?"]
NAMED = re.compile(r'pomodoro', re.I)
STOPS = re.compile(r'\b(arrête|annule|stop|coupe|termine)', re.I)
LEFT = re.compile(r'\b(combien|reste|où en)\b', re.I)
STOPPED, NONE, IDLE = "D'accord, pomodoro arrêté.", "Aucun pomodoro n'est lancé.", "Aucun pomodoro n'est en cours."
START = "C'est parti pour 25 minutes de travail. Concentre-toi !"
AGAIN = 'Très bien, 25 minutes. Au travail !'
BREAK_OVER = 'La pause est finie. Tu reprends ?'
GIVE_UP = 'Bon, puisque tu ne réponds pas, j’arrête le pomodoro.'


def left(minutes, working):
    return f"Encore {minutes} minutes de {'travail' if working else 'pause'}."


def rest(done, minutes):
    return f'Bravo ! {done} pomodoro. Pause de {minutes} minutes.'
