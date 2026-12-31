import re

ABOUT = 'Respiration guidée : exercice de respiration.'
ASKS = re.compile(r"\b(?:exercice|séance) de respiration\b|\brespiration guidée\b|\bcohérence cardiaque\b|"
                  r"\b(?:aide[- ]moi à|fais[- ]moi) (?:respirer|me calmer)\b", re.I)
START = 'On respire ensemble. Suis mon visage.'
# Un mot par seconde : cinq pour inspirer, cinq pour expirer
BEATS = ['Inspire', 'deux', 'trois', 'quatre', 'cinq', 'Expire', 'deux', 'trois', 'quatre', 'cinq']
END = 'Bravo. Respire normalement.'
ANNOUNCE = 'On respire ensemble.'
