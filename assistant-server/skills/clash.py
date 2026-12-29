"""Compliment ou clash, pour rire."""
import random
import re

from . import Result

ABOUT = 'Compliment ou clash.'
NICE = ["Tu as le sourire le plus sympa que je connaisse, et pourtant je n'ai pas d'yeux de rechange.",
        "Franchement, tu as de très bonnes idées. La preuve : tu me parles.",
        "Tu es la personne la plus cool qui m'ait secoué aujourd'hui.",
        "Avec toi, même un lundi devient supportable.", "Tu rayonnes tellement que je pourrais recharger ma batterie.",
        "Ton cerveau tourne mieux que mon petit processeur."]
MEAN = ["Tu es tellement lent au réveil que même mon écran de veille s'impatiente.",
        "J'ai vu des grille-pains avec plus de sens de l'organisation que toi.",
        "Tu demandes un clash à un robot de poche. Voilà, c'est ça, le clash.",
        "Ton bureau est si bien rangé qu'on pourrait y perdre un éléphant.",
        "Tu chantes si juste que les chats du quartier ont déménagé.",
        "Je te dirais bien quelque chose d'intelligent, mais tu risques de chercher sur internet."]


def handle(question, state):
    text = question.lower()
    if re.search(r'\bcompliments?\b|dis[- ]moi quelque chose de (gentil|sympa)', text):
        return Result(random.choice(NICE), 'joie', play='clin')
    if re.search(r'\bclash\w*\b|\bvanne[sz]?[- ]moi\b|\btaquine[- ]moi\b|une vanne\b', text):
        return Result(random.choice(MEAN), 'joie', play='rire')
