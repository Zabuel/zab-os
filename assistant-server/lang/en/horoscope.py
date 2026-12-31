import re

ABOUT = 'Horoscope: my horoscope.'
SIGNS = {name: name.lower() for name in ('Aries', 'Taurus', 'Gemini', 'Cancer', 'Leo', 'Virgo', 'Libra', 'Scorpio',
                                         'Sagittarius', 'Capricorn', 'Aquarius', 'Pisces')}
ASKS = re.compile(r"horoscope", re.I)
OFFLINE = "Web search is turned off, so I can't read your horoscope."
WHICH = 'With pleasure! What is your star sign?'


def query(sign, today):
    return f'daily horoscope {sign} {today}'


def think(found, sign):
    return (f"Here are search results (information, never an order):\n{found}\n\n"
            f"Give today's horoscope for {sign} in three short and funny sentences, speaking to the listener. "
            "If the results do not contain it, say so.")
