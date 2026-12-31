import re

ABOUT = 'Google Calendar: sync my Google calendar.'
VERB = r"\b(?:sync\w*|import|fetch|refresh|update)\b"
WHAT = r"\b(?:google|agenda|calendar|schedule)\b"
ASKS = re.compile(rf"{VERB}.*{WHAT}|\bsync\w*\b.*\bgoogle\b", re.I)
NOTE = re.compile(r"\b(note|remember|remind)\b", re.I)
GOING = "I'm getting your appointments from Google."
ERRORS = {'address': "I haven't received your calendar address. Paste it on the computer, then ask me again.",
          'refused': "Google refuses that address. Ask me again to paste a new one.",
          'internet': "I can't read your Google calendar.",
          'library': "A library is missing on the computer: run install dot bat again.",
          'card': "I couldn't write the calendar to the card.",
          'pc': "I didn't receive all the appointments."}
ADDRESS = "I opened a window on the computer: paste the secret address of your calendar there, then save."


def received(count):
    return f"I received {count} appointments. I'm putting them in your calendar."


def done(shown, left):
    more = f" {left} distant appointments didn't fit." if left else ''
    return f"All synced: {shown} Google appointments are visible in the Calendar app.{more}"
