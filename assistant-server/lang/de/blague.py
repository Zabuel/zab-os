import re

ABOUT = 'Witze: der Witz des Tages.'
ASKS = re.compile(r"\bwitz\b|\bbring mich zum lachen\b", re.I)
JOKES = [
    'Was ist grün und klopft an die Tür? Ein Klopfsalat.',
    'Warum können Seeräuber keine Kreise berechnen? Weil sie Pi raten.',
    'Was macht eine Wolke, wenn es sie juckt? Sie sucht einen Wolkenkratzer.',
    'Treffen sich zwei Magneten. Sagt der eine: Was soll ich heute bloß anziehen?',
    'Was ist orange und läuft durch den Wald? Eine Wanderine.',
    'Warum ging der Pilz auf die Party? Weil er ein netter Champignon ist.',
    'Was sagt die Null zur Acht? Schicker Gürtel!',
    'Wie nennt man einen Bumerang, der nicht zurückkommt? Stock.',
    'Warum ist das Mathebuch so traurig? Es hat zu viele Probleme.',
    'Was liegt am Strand und spricht undeutlich? Eine Nuschel.',
    'Sitzen zwei Kühe auf der Wiese. Sagt die eine: Muh. Sagt die andere: Das wollte ich auch gerade sagen.',
    'Was ist weiß und stört beim Essen? Eine Lawine.',
    'Kommt ein Pferd in die Bar. Fragt der Wirt: Warum so ein langes Gesicht?',
    'Was macht ein Clown im Büro? Faxen.',
    'Was ist braun, klebrig und läuft durch die Wüste? Ein Karamel.',
]
