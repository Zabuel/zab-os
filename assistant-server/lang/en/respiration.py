import re

ABOUT = 'Guided breathing: a breathing exercise.'
ASKS = re.compile(r"\bbreathing (?:exercise|session)\b|\bguided breathing\b|\bcardiac coherence\b|"
                  r"\bhelp me (?:to )?(?:breathe|calm down|relax my breathing)\b", re.I)
START = "Let's breathe together. Follow my face."
BEATS = ['In', 'two', 'three', 'four', 'five', 'Out', 'two', 'three', 'four', 'five']
END = 'Well done. Breathe normally.'
ANNOUNCE = "Let's breathe together."
