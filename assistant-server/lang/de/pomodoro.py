import re

ABOUT = 'Pomodoro: starte einen Pomodoro.'
YES = re.compile(r"\b(ja|jawohl|klar|okay|ok|weiter|los|gern|einverstanden)\b", re.I)
NO = re.compile(r"\b(nein|nee|stopp?|aufhören|fertig|schluss)\b", re.I)
SCOLD = ['He! Die Pause ist schon eine Weile vorbei. Machst du weiter?', 'Ich sehe dich trödeln... An die Arbeit! Machst du weiter?',
         'Hallo? Deine Arbeit macht sich nicht von allein. Machst du weiter?']
NAMED = re.compile(r"pomodoro", re.I)
STOPS = re.compile(r"\b(stopp?\w*|brich|abbrechen|beende\w*|lösch\w*)", re.I)
LEFT = re.compile(r"\b(wie lange|wie viel|übrig|noch (?:beim|zeit|auf))\b", re.I)
STOPPED, NONE, IDLE = 'Okay, Pomodoro gestoppt.', 'Es läuft kein Pomodoro.', 'Gerade läuft kein Pomodoro.'
START = 'Los gehts: 25 Minuten Arbeit. Konzentrier dich!'
AGAIN = 'Sehr gut, 25 Minuten. An die Arbeit!'
BREAK_OVER = 'Die Pause ist vorbei. Machst du weiter?'
GIVE_UP = 'Na gut, da du nicht antwortest, stoppe ich den Pomodoro.'


def left(minutes, working):
    return f"Noch {minutes} Minuten {'Arbeit' if working else 'Pause'}."


def rest(done, minutes):
    return f'Bravo! Pomodoro Nummer {done}. {minutes} Minuten Pause.'
