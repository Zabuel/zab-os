import re

ABOUT = 'News feeds: read my news.'
READ = re.compile(r"\bread (?:me )?my (?:news(?: feeds?)?|feeds|headlines)\b", re.I)
GOING = 'Okay, reading your feeds.'
HEADLINES = 'Here are the latest headlines.'
NOTHING = 'There is no headline to read.'
