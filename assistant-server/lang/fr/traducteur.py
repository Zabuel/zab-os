import re

ABOUT = 'Traduction : comment dit-on merci en japonais.'
LANGUAGES = (r"(anglais|espagnol|allemand|italien|portugais|japonais|chinois|coréen|russe|arabe|néerlandais|grec|"
             r"polonais|suédois|turc|breton|corse|latin|hindi|vietnamien|thaï)")
# Chaque expression capture les mots à traduire puis la langue
ASKS = [re.compile(r"comment\s+(?:est[- ]ce qu'?\s*)?(?:on\s+)?(?:dit|dire)(?:[- ]on)?\s+(.+?)\s+en\s+" + LANGUAGES, re.I),
        re.compile(r"\btradui[st](?:[- ]moi)?\s+(.+?)\s+en\s+" + LANGUAGES, re.I),
        re.compile(r"(.+?)\s*,?\s+(?:ça se dit comment|se dit comment|comment ça se dit)\s+en\s+" + LANGUAGES, re.I)]


def think(words, language):
    return (f"Traduis « {words} » en {language}. Réponds par une seule phrase de la forme "
            f"« En {language}, on dit … », en écrivant la prononciation avec des lettres "
            "françaises uniquement, pour qu'une voix française la lise. Aucun autre alphabet.")
