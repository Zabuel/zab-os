import re

ABOUT = 'Jokes: the joke of the day.'
ASKS = re.compile(r"\bjoke\b|\bmake me laugh\b", re.I)
JOKES = [
    "Why don't scientists trust atoms? Because they make up everything.",
    "What do you call a fish without eyes? A fsh.",
    "Why did the scarecrow win an award? He was outstanding in his field.",
    "What did the zero say to the eight? Nice belt!",
    "Why don't skeletons fight each other? They don't have the guts.",
    "What do you call a sleeping bull? A bulldozer.",
    "Why did the math book look so sad? It had too many problems.",
    "What do you call a boomerang that doesn't come back? A stick.",
    "Why can't a bicycle stand on its own? Because it's two tired.",
    "What did one wall say to the other wall? I'll meet you at the corner.",
    "Why are ghosts such bad liars? Because you can see right through them.",
    "What do you call cheese that isn't yours? Nacho cheese.",
    "Why did the computer go to the doctor? It had a virus.",
    "How does a penguin build its house? Igloos it together.",
    "I told my robot friend a joke about batteries. He said he didn't get a charge out of it.",
    "What did the snail say while riding on the turtle? Wheee, we are going so fast!",
    "Why did the golfer bring two pairs of trousers? In case he got a hole in one.",
    "What do you call a bear with no teeth? A gummy bear.",
    "Why don't eggs tell jokes? They'd crack each other up.",
    "A programmer goes to bed with two glasses: a full one in case he gets thirsty, and an empty one in case he doesn't.",
]
