import re

ABOUT = 'Shopping list: add milk to the list.'
LIST = r"(?:the |my )?(?:shopping |grocery )?list\b"
ADD = re.compile(r"\b(?:add|put|write|note)\b\s+(.+?)\s+(?:to|on|onto|in)\s+" + LIST, re.I)
REMOVE = re.compile(r"\b(?:remove|delete|take|cross|scratch|erase)\b\s+(.+?)\s+(?:from|off(?: of)?|on)\s+" + LIST, re.I)
CLEAR = re.compile(r"\b(?:clear|empty|erase|wipe|delete)\b (?:the |my )?(?:whole )?(?:shopping |grocery )?list\b", re.I)
READ = re.compile(r"\b(?:what(?:'s| is| do i have)|read|show|tell|give|check)\b.{0,30}\b(?:my|the) (?:shopping |grocery )?list\b", re.I)
ARTICLE = re.compile(r"^(some |a |an |the |of )+", re.I)
SPLIT = re.compile(r",\s*(?:and )?| and | then ", re.I)
UNREADABLE = "I can't read your list: maybe it is too long."
NOT_FOUND = "I can't find that on the list."
REMOVED, CLEARED, EMPTY = 'Crossed off.', 'The list is empty.', 'Your shopping list is empty.'


def added(items):
    return f"Added: {', '.join(items)}."


def listed(lines):
    return 'On your list: ' + ', '.join(lines) + '.'
