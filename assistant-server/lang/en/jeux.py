import re

from .numbers import number  # noqa: F401  (lu par le skill)

ABOUT = 'Games: rock paper scissors, guess the number, magic ball, dice.'
BALL = ["The stars are clear: yes, a thousand times yes!", "Hmm... I see... I see... absolutely not.",
        "The mist is clearing... go for it!", "My ball says no, and it has a bad temper.",
        "It is written in the stars: yes.", "A very bad idea, trust my wisdom.",
        "The answer is blurry... ask again after snack time.", "Without the slightest doubt. Go!",
        "The spirits hesitate... but rather yes.", "Oh dear, definitely not!"]


def choice(text):
    """Le coup entendu, sous son nom interne, ou None."""
    return 'pierre' if re.search(r'\b(rock|stone)\b', text) else 'feuille' if re.search(r'\bpaper\b', text) else \
        'ciseaux' if 'scissor' in text else None


CHOICES = {'pierre': 'rock', 'feuille': 'paper', 'ciseaux': 'scissors'}
RPS = re.compile(r"\brock\W+paper\W+(?:and )?scissors\b", re.I)
GUESS = re.compile(r"\bguess (?:the|a|my) number\b|\bnumber (?:guessing )?game\b", re.I)
COIN = re.compile(r"\bheads or tails\b|\b(?:flip|toss) a coin\b", re.I)
DIE = re.compile(r"\b(?:roll|throw|toss)\b.{0,12}\b(?:a die|the die|a dice|the dice|dice)\b", re.I)
MAGIC = re.compile(r"\bmagic (?:8 |eight )?ball\b|^\W*(?:(?:ok|okay|pixel)\W+)*should (?:i|we)\b", re.I)
BARE_MAGIC = re.compile(r"\bmagic (?:8 |eight )?ball\W*$", re.I)
QUIT = re.compile(r"\b(stop|quit|give up|end the game|enough)\b", re.I)
SIDES = ['Heads', 'Tails']
HINTS = {'chifoumi': 'rock paper scissors', 'nombre': 'a number'}
GO_RPS = "Let's play! Rock, paper or scissors? Your turn!"
GO_GUESS = "I've picked a number between 1 and 100. Guess!"
ASK_MAGIC = 'Ask the magic ball your question, starting with "should I".'
NOT_A_NUMBER = "I didn't catch that. Tell me a number."


def tie(mine):
    return f"Me too, {mine}! It's a tie."


def i_win(mine):
    return f'{mine.capitalize()}! I win, take that!'


def you_win(mine):
    return f"{mine.capitalize()}... You win. I'm sulking."


def coin(side):
    return f"And it's... {side.lower()}!"


def die(value):
    return f"The die rolls... and it's a {value}!"


def stopped(secret):
    hint = f' The number was {secret}.' if secret is not None else ''
    return f"Okay, let's stop.{hint}"


def found(guess, tries):
    return f'Well done! It was {guess}, found in {tries} {"tries" if tries > 1 else "try"}!'


def miss(guess, bigger, hint):
    return f'{guess}? It\'s {"higher" if bigger else "lower"}.{hint}'


BURNING = [" You're burning!", " Oh, you're on fire!"]
WARMER = [" You're getting warmer!", ' Warmer!']
COLDER = [" You're getting colder!", " Brr, you're drifting away!"]
SAME_DISTANCE = ' Still the same distance!'
