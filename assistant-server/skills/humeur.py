"""L'humeur est gérée par le Cardputer ; ici, seulement la phrase dite tard le soir."""
import random
from datetime import datetime

ABOUT = "Et j'ai mon humeur : secoue-moi !"
LATE = ['Il est tard... Je commence à avoir sommeil.', 'Ouaaah... Tu as vu l\'heure ? Moi, je tombe de sommeil.']


def say(request):
    hour = datetime.now().hour
    if request == 'tard' and (hour >= 23 or hour < 5):
        return random.choice(LATE)
