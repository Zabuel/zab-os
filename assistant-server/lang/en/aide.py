import re

ASKS = re.compile(r"\bwhat (?:can|are you able to) you do\W*(?:for me)?\W*$|\bwhat can you do for me\b|"
                  r"\bwhat are you able to do\b|\bwhat do you do\W*$|\b(?:your|list your) (?:skills|abilities|features|"
                  r"capabilities|talents)\b(?!\s+of\b)", re.I)
TOOLS = {'meteo': 'Weather.', 'wikipedia': 'Wikipedia.', 'recherche_web': 'Search: look it up on the internet.',
         'actualites': 'The news.'}
INTRO = ['Here is what I can do.', 'Chat with you, answer your questions, and give you the date and time.']
