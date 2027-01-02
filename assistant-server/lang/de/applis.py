import re

ABOUT = 'Apps: öffne das Metronom, mach das Radio an.'
APPS = [('Web Radio', r'web ?radio|radio', 'das Radio'), ('Music Player', r'musikplayer|mp3[- ]player|musik', 'den Musikplayer'),
        ('Voice Memo', r'diktiergerät|sprachmemos?', 'das Diktiergerät'), ('Sound Meter', r'schallpegelmesser', 'den Schallpegelmesser'),
        ('Morse', r'morse(?:code)?', 'den Morsecode'), ('Sound Box', r'soundbox', 'die Soundbox'),
        ('Guitar Tuner', r'(?:gitarren)?stimmgerät|tuner', 'das Stimmgerät'), ('Metronome', r'metronom', 'das Metronom'),
        ('Relax', r'entspannung', 'die Entspannung'), ('Car Travel', r'autofahrt', 'die Autofahrt'),
        ('Keyboard', r'tastatur|keyboard', 'die Tastatur'), ('Air Mouse', r'(?:air )?maus', 'die Maus'),
        ('ShortCut', r'tastenkürzel|shortcuts?', 'die Tastenkürzel'), ('Gamepad', r'gamepad|controller', 'das Gamepad'),
        ('Spirit Level', r'wasserwaage', 'die Wasserwaage'), ('Vault', r'tresor|passw[oö]rter', 'den Tresor'), ('TaskList', r'task ?list|aufgabenlisten?', 'die Aufgabenliste'), ('Torch', r'taschenlampe', 'die Taschenlampe'), ('TV Remote', r'(?:tv[- ]?)?fernbedienung', 'die Fernbedienung'),
        ('QR Code', r'qr[- ]?code', 'den QR-Code'), ('Notepad', r'notizblock|notizen', 'den Notizblock'),
        ('Calculator', r'taschenrechner|rechner', 'den Taschenrechner'), ('Converter', r'umrechner', 'den Umrechner'),
        ('Dice', r'würfel', 'die Würfel'), ('Alarm', r'wecker|alarm', 'den Wecker'), ('Countdown', r'timer|countdown', 'den Timer'),
        ('Stopwatch', r'stoppuhr', 'die Stoppuhr'), ('Pomodoro', r'pomodoro', 'den Pomodoro'), ('World Clock', r'weltuhr', 'die Weltuhr'),
        ('Days Left', r'tagezähler|resttage', 'den Tagezähler'), ('Calendar', r'kalender', 'den Kalender'),
        ('Wi-Fi Setup', r'(?:wlan|wi-?fi)[- ]einstellungen', 'die WLAN-Einstellungen'),
        ('Wi-Fi Transfer', r'(?:wlan[- ]|datei)?übertragung', 'die Dateiübertragung'), ('USB Drive', r'usb[- ](?:stick|laufwerk)', 'den USB-Stick'),
        ('Charge', r'lademodus', 'den Lademodus'), ('PassBomb', r'pass ?bomb|bombe|heiße kartoffel', 'PassBomb'),
        ('Marble Maze', r'(?:murmel)?labyrinth', 'das Labyrinth'), ('Tightrope', r'seiltänzer', 'den Seiltänzer'),
        ('Brick Breaker', r'brick ?breaker', 'Brick Breaker'), ('Echo', r'echo(?:[- ]spiel)?|simon', 'das Echo-Spiel'),
        ('Vocalize', r'singspiel|vocalize', 'Vocalize'), ('Reflex Duel', r'reflexduell', 'das Reflexduell'),
        ('Word Rain', r'wortregen', 'den Wortregen'), ('Moo Box', r'muh[- ]?box', 'die Muhbox'),
        ('Minesweeper', r'minensucher|minesweeper', 'den Minensucher'), ('Hangman', r'galgenmann|galgenmännchen', 'Galgenmännchen'), ('Mystery Word', r'rätselwort|wordle', 'das Rätselwort'), ('Numbers & Letters', r'zahlen (?:und|&) buchstaben', 'Zahlen und Buchstaben'),
        ('Fireworks', r'feuerwerk', 'das Feuerwerk'), ('News', r'nachrichten|rss[- ]feeds?|feeds?', 'die Nachrichten'),
        ('Weather', r'wetter', 'das Wetter'),
        ('GPS', r'gps', 'das GPS'),
        ('Speedometer', r'tacho(?:meter)?', 'den Tacho'),
        ('GPS Track', r'(?:gps[- ])?routen?', 'die Routen'),
        ('Find Back', r'zurückfinden', 'Zurückfinden'),
        ('Geocaching', r'geocaching', 'das Geocaching'),
        ('Zone Alert', r'zonenalarm', 'den Zonenalarm'),
        ('Sun Clock', r'sonne(?:nuhr)?|sonnenaufgang', 'die Sonnenzeiten'),
        ('Radio Analyzer', r'funkanaly(?:sator|zer)|spektrumanalysator', 'den Funkanalysator'),
        ('MeshChat', r'mesh ?chat|メッシュチャット', 'MeshChat'),
        ('BLE Scanner', r'ble[- ]?scanner|bluetooth[- ]?scanner|tracker finden|airtag finden|trackersuche|ger[äa]t (?:auslesen|lesen)|geräteauslesen', 'den BLE-Scanner'),
        ('BLE Radar', r'ble[- ]?radar|bluetooth[- ]?radar', 'das BLE-Radar')]
STRICT = {'Dice', 'Pomodoro'}
LEAD = r"^\W*(?:(?:ok|okay|hey|pixel|bitte|kannst du|könntest du)\W+)*"
THE = r"(?:(?:mir|mal|bitte) )*(?P<app>(?:die )?app )?(?:(?:der|die|das|den|dem|ein|eine|einen|meine|meinen) )?"
END = r"(?:\W+bitte)?\W*$"


def command(text, said):
    # « öffne das Metronom », « mach das Radio an », « das Metronom öffnen »
    found = re.search(rf'{LEAD}(?P<verb>öffne|starte?|zeig|spiel|macht?|schalte?|geh zu[rm]?)\s+{THE}(?:{said})'
                      rf'(?: (?P<tail>an|ein|auf))?{END}', text)
    if found:
        verb, tail = found['verb'], found['tail']
        if verb.startswith(('mach', 'schalt')) and not tail:
            return None
        return verb.startswith(('öffne', 'zeig')) or tail == 'auf', verb.startswith(('mach', 'schalt', 'spiel')), bool(found['app'])
    found = re.search(rf'{LEAD}{THE}(?:{said}) (?:öffnen|starten|anzeigen){END}', text)
    if found:
        return True, False, bool(found['app'])


def opening(answer):
    return f'Ich öffne {answer}.'
