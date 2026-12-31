import re

ABOUT = 'A compliment or a roast.'
NICE = ["You have the friendliest smile I know, and I don't even have spare eyes.",
        "Honestly, you have great ideas. The proof: you're talking to me.",
        "You're the coolest person who has shaken me today.",
        "With you around, even Monday is bearable.", "You shine so much that I could recharge my battery.",
        "Your brain runs better than my little processor."]
MEAN = ["You're so slow in the morning that even my screensaver gets impatient.",
        "I've seen toasters that are better organised than you.",
        "You asked a pocket robot to roast you. There. That's the roast.",
        "Your desk is so tidy that you could lose an elephant in it.",
        "You sing so well that all the neighbourhood cats have moved away.",
        "I'd say something clever, but you might have to look it up."]
COMPLIMENT = re.compile(r"\bcompliments?\b|\b(?:say|tell me) something (?:nice|kind|sweet)\b", re.I)
CLASH = re.compile(r"\broast me\b|\binsult me\b|\btease me\b|\bmake fun of me\b", re.I)
