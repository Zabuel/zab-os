import re

ABOUT = 'Memory: remember that the car is on level 2.'
KEEP = re.compile(r"^\W*(?:(?:ok|okay|pixel|please)\W+)*(?:remember|memorize|memorise|keep in mind|don't forget)"
                  r"(?:\s+that\s+|\s*:\s*)(.+)$", re.I)
WHERE = re.compile(r"\b(?:where(?: is| are|'s)|where did i (?:put|leave|park)|where have i (?:put|left|parked)|"
                   r"what(?: is|'s| was| are))\s+(.+)", re.I)
ALL = re.compile(r"\bwhat (?:do|did) you remember\b|\bwhat have you (?:remembered|memorized|memorised)\b", re.I)
FORGET = re.compile(r"^\W*(?:(?:ok|okay|pixel|please)\W+)*forget\s+(?:about\s+)?(.+)$", re.I)
SMALL = {'the', 'a', 'an', 'my', 'your', 's', 'of', 'i', 'that', 'is', 'are', 'it', 'at', 'in', 'on', 'to', 'some'}
VERB = re.compile(r"\b(is|are)\b", re.I)
EVERYTHING = re.compile(r"(?:everything|all(?: of (?:it|that))?)\b.*", re.I)
KEPT, NOTHING, ALL_GONE, GONE = ("Okay, I'll remember that.", "I haven't memorised anything yet.",
                                 "Done, I've forgotten everything.", "It's forgotten.")


def recall(facts):
    return 'I remember: ' + ' ; '.join(facts) + '.'


def told(fact):
    return f'You told me: {fact}.'
