import re

from .numbers import to_digits

ABOUT = 'Timer: stell einen Timer auf zehn Minuten.'
ASKS = re.compile(r"\b\w*(timer|time(?= auf)|countdown|kurzzeitwecker)\b|\b(?:erinnere|weck|wecke|sag) (?:mich|mir)(?: bitte)? (?:in|bescheid in)\b", re.I)
LEFT = re.compile(r"\b(wie (?:lange|viel zeit)|verbleib\w*|noch übrig|restzeit)\b", re.I)
STOP = re.compile(r"\b(abbrechen|brich|lösch\w*|stopp?\w*|beende\w*|schalte? .* (?:ab|aus))\b", re.I)


def seconds(text):
    text = text.lower()
    text = re.sub(r'\b(?:eine )?viertelstunde\b', '15 minuten', text)
    text = re.sub(r'\b(?:eine[rn]? )?halben? stunde\b', '30 minuten', text)
    text = re.sub(r'\b(?:anderthalb|eineinhalb) stunden\b', '1 stunde 30', text)
    text = re.sub(r'\bdreiviertelstunde\b', '45 minuten', text)
    text = re.sub(r'-(?=(?:stunden|minuten|sekunden)\b)', ' ', text)
    text = re.sub(r'\b(zwei|drei|vier|fünf|\d+) ?einhalb (stunden|minuten)\b',
                  lambda m: f"{m[1]} {m[2]} 30 {'minuten' if m[2] == 'stunden' else 'sekunden'}", text)
    text = to_digits(text, r'stunden?|minuten?|sekunden?')
    text = re.sub(r'(\d+) (stunden?|minuten?) und (?:eine )?(?:halbe?|einhalb)', lambda m: f"{m[1]} {m[2]} 30 "
                  f"{'minuten' if m[2].startswith('stu') else 'sekunden'}", text)
    total = 0
    for value, unit, rest in re.findall(r'(\d+)\s*(stunden?\b|std\b|h(?![a-zä])|minuten?\b|min(?![a-z])|sekunden?\b|sek(?![a-z]))'
                                        r'(?:\s*(?:und )?(\d+)\b(?!\s*[hms]))?', text):
        scale = 3600 if unit.startswith(('stu', 'std', 'h')) else 60 if unit.startswith('min') else 1
        total += int(value) * scale + (int(rest) * scale // 60 if rest else 0)
    return total


def spell(total):
    hours, minutes, secs = total // 3600, total % 3600 // 60, total % 60
    parts = [f'{n} {name}{"n" if n > 1 else ""}' for n, name in
             ((hours, 'Stunde'), (minutes, 'Minute'), (secs, 'Sekunde')) if n]
    return ' und '.join(parts) or '0 Sekunden'


AT_A_TIME = re.compile(r"\bum (?:halb \w+|viertel \w+ \w+|\d{1,2}|mittag|mitternacht|\w+ uhr)\b|pomodoro", re.I)
UNNAMED_LEFT = re.compile(r"wie lange|wie viel zeit|übrig|verbleib", re.I)
UNKNOWN = 'Ich habe nicht verstanden, wie lange der Timer laufen soll.'
NONE, CANCELLED = 'Es läuft kein Timer.', 'Okay, Timer abgebrochen.'
TOOL = 'Startet, prüft oder stoppt den Timer des Cardputers. Der Assistent erinnert von selbst.'
MINUTES = 'Dauer, zum Starten'


def started(duration):
    return f'Los gehts: {duration}!'


def remaining(duration):
    return f'Noch {duration}.'


def reminder(left, total):
    if not left:
        return f'Die Zeit ist um! Der Timer über {spell(total)} ist abgelaufen.'
    if left == 300:
        return 'Nur noch 5 Minuten.'
    return 'Nur noch eine Minute!' if left == 60 else f'Noch {spell(left)}.'
