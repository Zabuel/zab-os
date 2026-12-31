import re

ABOUT = 'Agenda Google : synchronise le calendrier Google.'
VERB = r"\b(?:synchro\w*|importe[rsz]?|récupère|mets? à jour|actualise[rsz]?)\b"
WHAT = r"\b(?:google|agenda|calendrier|planning)\b"
ASKS = re.compile(rf"{VERB}.*{WHAT}|\b(?:synchro\w*)\b.*\bgoogle\b", re.I)
NOTE = re.compile(r'\b(note|retiens|rappelle)\b', re.I)
GOING = 'Je vais chercher tes rendez-vous chez Google.'
ERRORS = {'address': "Je n'ai pas reçu l'adresse de ton agenda. Colle-la sur le PC, puis redemande-moi.",
          'refused': "Google refuse cette adresse. Redemande-moi pour en coller une nouvelle.",
          'internet': "Je n'arrive pas à lire ton agenda Google.",
          'library': "Il manque une bibliothèque sur le PC : relance install point bat.",
          'card': "Je n'ai pas pu écrire le calendrier sur la carte.",
          'pc': "Je n'ai pas reçu tous les rendez-vous."}
ADDRESS = "J'ai ouvert une fenêtre sur le PC : colles-y l'adresse secrète de ton agenda, puis enregistre."


def received(count):
    return f"J'ai reçu {count} rendez-vous. Je les range dans ton calendrier."


def done(shown, left):
    more = f" {left} rendez-vous lointains n'ont pas tenu." if left else ''
    return f"C'est synchronisé : {shown} rendez-vous de Google sont visibles dans l'application Calendrier.{more}"
