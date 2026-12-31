import re

ABOUT = 'Pomodoro: start a pomodoro.'
YES = re.compile(r"\b(yes|yeah|yep|ok|okay|sure|resume|go|let's go|alright)\b", re.I)
NO = re.compile(r"\b(no|nope|stop|quit|done|finished)\b", re.I)
SCOLD = ['Hey! The break has been over for a while. Ready to resume?', 'I can see you slacking... Back to work! Ready to resume?',
         'Hello? Your work is not going to do itself. Ready to resume?']
NAMED = re.compile(r"pomodoro", re.I)
STOPS = re.compile(r"\b(stop|cancel|end|quit|turn off)\b", re.I)
LEFT = re.compile(r"\b(how much|how long|left|remaining|where are we)\b", re.I)
STOPPED, NONE, IDLE = 'Okay, pomodoro stopped.', 'No pomodoro is running.', 'There is no pomodoro in progress.'
START = "Let's go: 25 minutes of work. Stay focused!"
AGAIN = 'Great, 25 minutes. Back to work!'
BREAK_OVER = 'The break is over. Ready to resume?'
GIVE_UP = "Well, since you are not answering, I'm stopping the pomodoro."


def left(minutes, working):
    return f"{minutes} more minutes of {'work' if working else 'break'}."


def rest(done, minutes):
    return f'Well done! Pomodoro number {done}. Take a {minutes} minute break.'
