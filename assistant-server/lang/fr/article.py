import re

ABOUT = "Flux d'actualités : lis mes actualités."
READ = re.compile(r"\b(?:lis|lit|lire)[sz]?(?:[- ]moi)?\s+(?:mes (?:actualit[ée]s|actus|flux)|les titres de mes flux)\b", re.I)
GOING = "D'accord, je lis tes flux."
HEADLINES = 'Voici les derniers titres.'
NOTHING = "Je n'ai aucun titre à lire."
