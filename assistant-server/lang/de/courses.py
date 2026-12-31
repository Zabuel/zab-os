import re

ABOUT = 'Einkaufsliste: setz Milch auf die Liste.'
LIST = r"(?:die |der |meine |meiner )?(?:einkaufs)?liste\b"
ADD = re.compile(r"\b(?:füge?|setze?|schreibe?|pack\w*|tu|notiere?)\b\s+(.+?)\s+(?:auf|zur|zu|in)\s+" + LIST, re.I)
REMOVE = re.compile(r"\b(?:streiche?|lösche?|entferne?|nimm)\b\s+(.+?)\s+(?:von|aus)\s+" + LIST, re.I)
CLEAR = re.compile(r"\b(?:leere?|lösche?)\b (?:die |meine )?(?:ganze )?(?:einkaufs)?liste\b|\b(?:einkaufs)?liste (?:leeren|löschen)\b", re.I)
READ = re.compile(r"\b(?:was (?:steht|ist)|lies|lese|zeig|sag)\b.{0,30}\b(?:meiner?|die|der) (?:einkaufs)?liste\b", re.I)
ARTICLE = re.compile(r"^(?:(?:noch|ein paar|etwas|ein|eine|einen|den|die|das) )+", re.I)
SPLIT = re.compile(r",\s*(?:und )?| und | dann ", re.I)
UNREADABLE = 'Ich kann deine Liste nicht lesen: Vielleicht ist sie zu lang.'
NOT_FOUND = 'Das finde ich nicht auf der Liste.'
REMOVED, CLEARED, EMPTY = 'Gestrichen.', 'Die Liste ist leer.', 'Deine Einkaufsliste ist leer.'


def added(items):
    return f"Hinzugefügt: {', '.join(items)}."


def listed(lines):
    return 'Auf deiner Liste: ' + ', '.join(lines) + '.'
