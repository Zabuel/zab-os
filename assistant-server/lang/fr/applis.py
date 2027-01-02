import re

ABOUT = 'Applications : ouvre le métronome, mets la radio.'
# (nom du menu, façons de le dire, ce qu'on répond)
APPS = [('Web Radio', r'web ?radio|radio', 'la radio'),
        ('Music Player', r'lecteur (?:de )?musique|lecteur mp3|musique', 'le lecteur de musique'),
        ('Voice Memo', r'dictaphone|mémos? vocaux|mémo vocal|voice memo', 'le dictaphone'),
        ('Sound Meter', r'sonomètre', 'le sonomètre'), ('Morse', r'morse', 'le morse'),
        ('Sound Box', r'boîte à (?:sons?|bruits?)|sound ?box', 'la boîte à sons'),
        ('Guitar Tuner', r'accordeur(?: de guitare)?', "l'accordeur"), ('Metronome', r'métronome', 'le métronome'),
        ('Relax', r'relax(?:ation)?', 'la relaxation'), ('Car Travel', r'car travel|voyage en voiture|trajet en voiture|simulation de voiture|voiture', 'le voyage en voiture'),
        ('Keyboard', r'clavier|keyboard', 'le clavier'), ('Air Mouse', r'air mouse|souris', 'la souris'),
        ('ShortCut', r'raccourcis|shortcuts?', 'les raccourcis'), ('Gamepad', r'manette|game ?pad', 'la manette'),
        ('Spirit Level', r'niveau(?: à bulles?)?', 'le niveau'), ('Vault', r'coffre(?:[- ]fort)?|mots? de passe', 'le coffre'), ('TaskList', r'task ?list|listes? à cocher|listes? de t[âa]ches', 'la TaskList'), ('Torch', r'lampe(?: torche)?|torche', 'la torche'), ('TV Remote', r'télécommande(?: télé| tv)?', 'la télécommande'),
        ('QR Code', r'qr ?code|code qr', 'le QR code'), ('Notepad', r'note ?pad|bloc[- ]notes?|notes', 'le bloc-notes'),
        ('Calculator', r'calculatrice|calculette', 'la calculatrice'), ('Converter', r'convertisseur', 'le convertisseur'),
        ('Dice', r'dés', 'les dés'), ('Alarm', r'alarme|réveil', "l'alarme"),
        ('Countdown', r'minuteur|compte à rebours', 'le minuteur'), ('Stopwatch', r'chrono(?:mètre)?', 'le chronomètre'),
        ('Pomodoro', r'pomodoro', 'le pomodoro'), ('World Clock', r'horloge(?: mondiale)?|heure dans le monde', "l'horloge mondiale"),
        ('Days Left', r'days left|compte des jours|jours restants|décompte des jours', 'le compte des jours'),
        ('Calendar', r'calendrier|agenda', 'le calendrier'),
        ('Wi-Fi Setup', r'réglages? (?:du )?wi-?fi|configuration (?:du )?wi-?fi', 'les réglages wifi'),
        ('Wi-Fi Transfer', r'transfert(?: de fichiers?)?(?: wi-?fi)?', 'le transfert'), ('USB Drive', r'usb drive|clé usb', 'la clé USB'),
        ('Charge', r'(?:mode |mode de )?(?:re)?charge', 'le mode charge'),
        ('PassBomb', r'pass ?bombe?|patate chaude|la bombe|bombe', 'PassBomb'), ('Marble Maze', r'labyrinthe(?: à billes?)?', 'le labyrinthe'),
        ('Tightrope', r'équilibriste|funambule', "l'équilibriste"), ('Brick Breaker', r'casse[- ]briques?', 'le casse-briques'),
        ('Echo', r'écho|simon', 'le jeu Écho'), ('Vocalize', r'vocalises?|jeu de chant', 'Vocalize'),
        ('Reflex Duel', r'duel(?: de réflexes)?|réflexes', 'le duel de réflexes'), ('Word Rain', r'frappe éclair|pluie de mots', 'la pluie de mots'),
        ('Minesweeper', r'démineur', 'le Démineur'), ('Hangman', r'(?:jeu du )?pendu', 'le Pendu'), ('Mystery Word', r'mot mystère|motus|wordle|sutom', 'le Mot mystère'), ('Numbers & Letters', r'(?:le )?compte est bon|(?:des )?chiffres (?:et (?:des )?|& )lettres', 'des Chiffres et des Lettres'),
        ('Moo Box', r'boîte à meuh', 'la boîte à meuh'),
        ('Fireworks', r"feux? d'artifices?|fireworks?", "le feu d'artifice"), ('News', r'actualités|actus|flux rss|flux', 'les actualités'),
        ('Weather', r'météo', 'la météo'),
        ('GPS', r'gps', 'le GPS'),
        ('Speedometer', r'compteur(?: de vitesse)?', 'le compteur'),
        ('GPS Track', r'traces?(?: gps)?', 'les traces'),
        ('Find Back', r'retrouver(?: ma voiture)?', 'Retrouver'),
        ('Geocaching', r'géocaching|géocache', 'le géocaching'),
        ('Zone Alert', r'alerte (?:de )?zone', "l'alerte de zone"),
        ('Sun Clock', r'soleil|lever du soleil', "l'heure et le soleil"),
        ('Radio Analyzer', r'analyseur(?: radio)?', "l'analyseur radio"),
        ('MeshChat', r'mesh ?chat|メッシュチャット', "l'application MeshChat"),
        ('BLE Scanner', r"scanner? ble|scanner? bluetooth|trouver? (?:un |mon )?tracker|retrouver? un tracker|chercheur de tracker|lecture d'appareil|lire? (?:un |l')?appareil(?: ble| bluetooth)?", 'le scanner BLE'),
        ('BLE Radar', r'radar ble|radar bluetooth', 'le radar BLE')]
# « lance les dés » joue et « lance un pomodoro » le démarre : pour l'application, « ouvre » ou « l'appli »
STRICT = {'Dice', 'Pomodoro'}
START = (r"^\W*(?:(?:ok|allez|pixel|peux[- ]tu|tu peux)\W+)*(?P<verb>ouvre[rsz]?|ouvrir|lance[rsz]?|démarre[rsz]?|affiche[rsz]?|allume[rsz]?|"
         r"mets|met|mais|va (?:dans|sur))(?:[- ]moi)?\s+(?P<app>(?:l'appli(?:cation)?|l'app)\s+(?:de |du |d')?)?(?:de la |du |le |la |les |l'|mes |mon |ma |une? )?")
END = r"(?:\W+s'il te pla[iî]t)?\W*$"


def command(text, said):
    """(verbe d'affichage seulement, verbe « mets », « l'appli » dit) si la phrase demande cette application."""
    found = re.search(f'{START}(?:{said}){END}', text)
    if found:
        verb = found['verb']
        return verb.startswith(('ouvr', 'affich')), verb in ('mets', 'met', 'mais'), bool(found['app'])


def opening(answer):
    return f"J'ouvre {answer}."
