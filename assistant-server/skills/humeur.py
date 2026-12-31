"""L'humeur est gérée par le Cardputer ; ici, seulement la phrase dite tard le soir."""
import random
from datetime import datetime

import lang


def say(request):
    hour = datetime.now().hour
    if request == 'tard' and (hour >= 23 or hour < 5):
        return random.choice(lang.of(__name__).LATE)
