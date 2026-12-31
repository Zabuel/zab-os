import re

from .numbers import to_digits

ABOUT = 'Timer: set a timer for ten minutes.'
ASKS = re.compile(r"\b(timer|countdown|count down|chrono\w*)\b|\b(?:remind|wake|alert|warn|ping|tell) me(?: up)? in\b|"
                  r"\blet me know in\b", re.I)
LEFT = re.compile(r"\b(how much time|how long|left|remaining|remains?)\b", re.I)
STOP = re.compile(r"\b(cancel|stop|delete|remove|turn off|clear)\b", re.I)


def seconds(text):
    """« an hour and a half », « twenty minutes », « 2 min 30 » -> secondes, 0 si aucune durée."""
    text = text.lower().replace('-', ' ')
    text = re.sub(r'\b(?:a )?quarter of an hour\b', '15 minutes', text)
    text = re.sub(r'\bhalf an hour\b', '30 minutes', text)
    text = to_digits(text, r'hours?|minutes?|seconds?|and a half')
    text = re.sub(r'\ban? (?=(?:hour|minute)\b)', '1 ', text)
    text = re.sub(r'(\d+) and a half (hour|minute)s?', r'\1 \2 and a half', text)
    text = re.sub(r'(\d+) (hours?|minutes?) and a half', lambda m: f"{m[1]} {m[2]} 30 "
                  f"{'minutes' if m[2].startswith('h') else 'seconds'}", text)
    total = 0
    for value, unit, rest in re.findall(r'(\d+)\s*(hours?\b|h(?![a-z])|minutes?\b|mins?(?![a-z])|seconds?\b|secs?\b)'
                                        r'(?:\s*(?:and )?(\d+)\b(?!\s*[hms]))?', text):
        scale = 3600 if unit.startswith('h') else 60 if unit.startswith('min') else 1
        total += int(value) * scale + (int(rest) * scale // 60 if rest else 0)
    return total


def spell(total):
    hours, minutes, secs = total // 3600, total % 3600 // 60, total % 60
    parts = [f'{n} {name}{"s" if n > 1 else ""}' for n, name in
             ((hours, 'hour'), (minutes, 'minute'), (secs, 'second')) if n]
    return ' and '.join(parts) or '0 seconds'


AT_A_TIME = re.compile(r"\bat (\d{1,2}|noon|midday|midnight)\b|pomodoro", re.I)
UNNAMED_LEFT = re.compile(r"\bleft\b|remaining|how much time", re.I)
UNKNOWN = "I didn't understand how long the timer should be."
NONE, CANCELLED = 'No timer is running.', 'Okay, timer cancelled.'
TOOL = "Starts, checks or cancels the Cardputer's timer. The assistant gives reminders by itself."
MINUTES = 'duration, to start it'


def started(duration):
    return f'Starting now: {duration}!'


def remaining(duration):
    return f'{duration} left.'


def reminder(left, total):
    if not left:
        return f'Time is up! The timer for {spell(total)} is over.'
    if left == 300:
        return 'Only 5 minutes left.'
    return 'Only one minute left!' if left == 60 else f'{spell(left)} left.'
