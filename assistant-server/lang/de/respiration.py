import re

ABOUT = 'Geführtes Atmen: eine Atemübung.'
ASKS = re.compile(r"\bat[eo]m(?:übung|training)\b|\bgeführtes atmen\b|\bherzkohärenz\b|\bhilf mir (?:beim |zu )?(?:atmen|entspannen|beruhigen)\b", re.I)
START = 'Wir atmen zusammen. Folge meinem Gesicht.'
BEATS = ['Ein', 'zwei', 'drei', 'vier', 'fünf', 'Aus', 'zwei', 'drei', 'vier', 'fünf']
END = 'Sehr gut. Atme ganz normal.'
ANNOUNCE = 'Wir atmen zusammen.'
