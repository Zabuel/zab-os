"""« Synchronise le calendrier Google » : le Cardputer mène la suite (voir google_agenda.py)."""
import re

from . import Result

ABOUT = 'Agenda Google : synchronise le calendrier Google.'
PRIORITY = 3  # avant le calendrier, qui prendrait la phrase pour lui
VERB = r"\b(?:synchro\w*|importe[rsz]?|récupère|mets? à jour|actualise[rsz]?)\b"
WHAT = r"\b(?:google|agenda|calendrier|planning)\b"
ASKS = re.compile(rf"{VERB}.*{WHAT}|\b(?:synchro\w*)\b.*\bgoogle\b", re.I)
ERRORS = {'address': "Je n'ai pas reçu l'adresse de ton agenda. Colle-la sur le PC, puis redemande-moi.",
          'refused': "Google refuse cette adresse. Redemande-moi pour en coller une nouvelle.",
          'internet': "Je n'arrive pas à lire ton agenda Google.",
          'library': "Il manque une bibliothèque sur le PC : relance install point bat.",
          'card': "Je n'ai pas pu écrire le calendrier sur la carte.",
          'pc': "Je n'ai pas reçu tous les rendez-vous."}


def handle(question, state):
    if not ASKS.search(question) or re.search(r'\b(note|retiens|rappelle)\b', question, re.I):
        return None
    return Result('Je vais chercher tes rendez-vous chez Google.', 'joie', order='sync=google')


def say(request):
    """Les phrases dites pendant l'import, demandées par le Cardputer."""
    words = request.split()
    if len(words) < 3 or words[0] != 'sync':
        return None
    if words[1] == 'error':
        return ERRORS.get(words[2], ERRORS['internet'])
    if words[1] == 'address':
        return "J'ai ouvert une fenêtre sur le PC : colles-y l'adresse secrète de ton agenda, puis enregistre."
    if words[1] == 'import' and words[2].isdigit():
        count = int(words[2])
        return f"J'ai reçu {count} rendez-vous. Je les range dans ton calendrier."
    if words[1] == 'done' and words[2].isdigit():
        left = int(words[3]) if len(words) > 3 and words[3].isdigit() else 0
        more = f" {left} rendez-vous lointains n'ont pas tenu." if left else ''
        return f"C'est synchronisé : {words[2]} rendez-vous de Google sont visibles dans l'application Calendrier.{more}"
