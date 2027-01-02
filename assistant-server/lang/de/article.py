import re

ABOUT = 'Nachrichten-Feeds: lies meine Nachrichten vor.'
READ = re.compile(r"\b(?:lies|lese)(?: mir)? meine (?:nachrichten|feeds|schlagzeilen)\b", re.I)
GOING = 'Gut, ich lese deine Feeds.'
HEADLINES = 'Hier sind die neuesten Schlagzeilen.'
NOTHING = 'Es gibt keine Schlagzeilen.'
