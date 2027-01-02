"""Phrases allemandes et ce qu'on attend (tests/langue.py de, tests/voix.py de)."""

NOTHING = None  # aucune skill : c'est le modèle qui répond
HEY = 'Hey'

CASES = [[case] for case in [
    ('Stell einen Timer auf 5 Minuten', 'timer=300;'), ('Timer zwanzig Minuten', 'timer=1200;'),
    ('Erinnere mich in anderthalb Stunden', 'timer=5400;'), ('Timer eine halbe Stunde', 'timer=1800;'),
    ('Weck mich in 20 Minuten', 'timer=1200;'), ('Brich den Timer ab', 'abgebrochen', {'timer': 125}),
    ('Wie lange noch auf dem Timer?', 'Noch 2 Minuten und 5 Sekunden', {'timer': 125}),
    ('Öffne das Metronom', 'order=app=Metronome'), ('Mach das Radio an', 'order=app=Web Radio'),
    ('Starte den Taschenrechner', 'order=app=Calculator'), ('Zeig mir das Wetter', 'order=app=Weather'),
    ('Den Kalender öffnen', 'order=app=Calendar'),
    ('Sprich leiser', 'volume=-15'), ('Lauter', 'volume=+15'), ('Lautstärke auf 40', 'volume=40'),
    ('Helligkeit runter', 'brightness=-20'), ('Sprich wie ein Roboter', 'Robotermodus'), ('Roboterstimme', 'Robotermodus'),
    ('Normale Stimme', 'normalen Stimme'), ('Sprich schneller', 'schneller'), ('Sprich langsamer', 'langsamer'),
    ('Zeig deine Animationen', 'play=joie,'), ('Zwinker mal', 'play=clin'), ('Tanz', 'play=danse'),
    ('Mach eine Grimasse', 'play=grimace'), ('Schlaf ein', 'play=sommeil'), ('Gute Nacht Pixel', 'play=sommeil'),
    ('Rülps', 'play==rot'), ('Mach einen Pups', 'play==pet'), ('Erzähl mir einen Witz', 'play=rire'),
    ('Mach mir ein Kompliment', 'play=clin'), ('Ärgere mich', 'play=rire'),
    ('Was ist 12 plus 30 mal 2?', 'Das ergibt 72.'), ('15 Prozent von 80', 'Das ergibt 12.'),
    ('100 geteilt durch 0', 'Durch null'), ('5 Kilometer in Meilen', '3,11 Meilen'),
    ('20 Grad Celsius in Fahrenheit', '68 Grad Fahrenheit'), ('Kopf oder Zahl', 'Und es ist'),
    ('Würfle', 'Der Würfel rollt'), ('Soll ich schlafen gehen?', 'suspense|clin'),
    ('Setz Milch und Eier auf die Einkaufsliste', 'Hinzugefügt: Milch, Eier.'),
    ('Füge Butter zur Liste hinzu', 'Hinzugefügt: Butter.'),
    ('Streiche das Brot von der Liste', 'Gestrichen', {'courses': 'Brot\nMilch\n'}), ('Leere die Liste', 'leer'),
    ('Was steht auf meiner Einkaufsliste?', 'Auf deiner Liste'), ('Notiere, dass das Treffen am Donnerstag ist', 'order=note='),
    ('Mach eine Notiz: Klempner anrufen', 'order=note='), ('Lies meine Notizen', 'order=read=notes'),
    ('Wo ist der Eiffelturm?', NOTHING),
    ('Erinnere mich um 19 Uhr daran, den Hund auszuführen', 'Notiert: den Hund auszuführen, um 19 Uhr.'),
    ('Erinnere mich morgen um halb neun an Paul', 'an Paul, morgen um 8 Uhr 30.'),
    ('Erinnere mich um drei an Paul', 'an Paul, um 15 Uhr.'),
    ('Erinnere mich heute Abend um 9 an die Tablette', 'an die Tablette, um 21 Uhr.'),
    ('Welche Erinnerungen habe ich?', 'keine Erinnerungen'), ('Lösche meine Erinnerungen', 'mehr'),
    ('Weck mich um 7 Uhr', 'app=Alarm;420'), ('Weck mich um halb acht', 'app=Alarm;450'),
    ('Stell den Wecker auf Viertel vor neun', 'app=Alarm;525'), ('Weck mich um 7 Uhr abends', 'app=Alarm;1140'),
    ('Stell einen Wecker', 'Um wie viel Uhr'),
    ('Was habe ich morgen?', '12. März'), ('Was habe ich diese Woche?', 'Woche'), ('Mein Terminplan für nächsten Monat', 'nächsten Monat'),
    ('Wann ist der Geburtstag von Maria?', 'April'), ('Wann ist der Zahnarzt?', 'Zahnarzt'),
    ('Merk dir den Geburtstag von Paul am 3. März', 'Paul'),
    ('Trag Zahnarzt am zwölften April um Viertel nach acht ein', 'event=2026-04-12;08:15;0;Zahnarzt'),
    ('Trag am 31. um 3 Uhr Klempner in den Kalender ein', 'event=2026-03-31;15:00;0;Klempner'),
    ('Lösche den Zahnarzt aus dem Kalender', 'order=unevent='),
    ('Spiel 20 Minuten lang Regen', 'app=Relax;3;20'), ('Spiel die Wellen', 'app=Relax;5;30'),
    ('Atemübung', 'play==respire'), ('Was kannst du?', 'Das kann ich'), ('Synchronisiere meinen Google Kalender', 'sync=google'),
    ('Was läuft heute Abend im Fernsehen?', NOTHING), ('Gib mir mein Briefing', 'think=Gib das Morgenbriefing'),
    ('Mein Horoskop für Löwe', 'think=Hier sind'), ('Was heißt danke auf Japanisch?', 'think=Übersetze »danke«'),
    ('Erzähl mir eine Geschichte', 'think=Wunsch'), ('Erzähl mir eine Gutenachtgeschichte', 'play=sommeil'),
    ('Sei mein Dolmetscher', 'Sag mir die Sprache'), ('Dolmetscher Französisch', 'Deutsch und Französisch'),
    # Des questions ordinaires
    ('Warum ist der Himmel blau?', NOTHING), ('Hallo', NOTHING), ('Wie spät ist es?', NOTHING),
    ('Was hältst du von Robotern?', NOTHING), ('Warum gähnen wir?', NOTHING), ('Warum weinen Menschen?', NOTHING),
    ('Was ist heute in den Nachrichten?', NOTHING), ('Was gibt es heute Abend zum Essen?', NOTHING),
    ('Träumen Hunde?', NOTHING), ('Wie lange dauert ein Marathon?', NOTHING), ('Welche Geräusche macht eine Katze?', NOTHING),
    ('Bist du traurig?', NOTHING), ('Wie macht man Reis?', NOTHING), ('Guten Morgen', NOTHING),
    ('Mach dir keine Sorgen', NOTHING),
]]
CASES += [
    [('Lass uns Schere Stein Papier spielen', 'Du bist dran'), ('Stein', 'play=suspense')],
    [('Zahlenraten', 'zwischen 1 und 100'), ('fünfzig', 'follow'), ('stopp', 'Die Zahl war')],
    [('Merk dir, dass das Auto auf Ebene 2 steht', 'merke es mir'), ('Wo ist das Auto?', 'Ebene 2'),
     ('Was hast du dir gemerkt?', 'Ebene 2'), ('Vergiss das Auto', 'Vergessen')],
    [('Welche Klänge gibt es?', 'Ich kann abspielen'), ('den Regen', 'app=Relax;3;')],
    [('Starte einen Pomodoro', '25 Minuten'), ('Wie lange noch beim Pomodoro?', 'Arbeit'),
     ('Stoppe den Pomodoro', 'gestoppt'), ('Stoppe den Pomodoro', 'Es läuft kein Pomodoro')],
]

CALENDAR = ('1;2026-03-12;14:30;0;Zahnarzt\n2;2026-04-03;;1;Geburtstag von Maria\n'
            '3;2026-03-20;09:00;0;Elternabend\n4;2026-05-02;;0;Flohmarkt')
RPS = ('Schere Stein Papier', 'Schere Stein Papier', ['Schere', 'Stein', 'Papier'], 'schönes Wetter')
GUESS = ('Zahlenraten', 'eine Zahl', ['fünfzig', 'einundzwanzig', '42'], 'vielleicht')
POMODORO = (['ja', 'nein'], 'was für ein Tag')
ADVENTURE = ('Erzähl mir ein Abenteuer mit Piraten', ['Ich öffne die Tür', 'die zweite', 'stopp'], 'schönes Wetter')
SAID = ['Stell einen Timer auf 5 Minuten', 'Schlaf ein', 'Öffne das Metronom', 'Weck mich um 7 Uhr', 'Zeig deine Animationen',
        'Was kannst du', 'Schere Stein Papier', 'Zahlenraten', 'Kopf oder Zahl', 'Erzähl mir einen Witz', 'Mein Horoskop',
        'Erinnere mich um 19 Uhr', 'Setz Milch auf die Liste', 'Starte einen Pomodoro', 'Sprich leiser', '15 Prozent von 80',
        'Erzähl mir eine Geschichte', 'Spiel 20 Minuten lang Regen', 'Atemübung', 'Lies meine Notizen',
        'Dolmetscher Französisch', 'Sprich wie ein Roboter', 'Normale Stimme', 'Gib mir mein Briefing', 'Rülps',
        'Was habe ich morgen', 'Erinnere mich um drei an Paul', 'Weck mich um halb acht', 'Mach das Radio an']

# Les exemples affichés par le Cardputer (firmware/i18n/assistant.txt)
SCREEN = ['Timer auf 5 Minuten', 'Schlaf ein', 'Öffne das Metronom', 'Weck mich um 7 Uhr', 'Zeig deine Animationen', 'Was kannst du', 'Schere Stein Papier', 'Zahlenraten', 'Soll ich...', 'Würfle', 'Kopf oder Zahl', 'Erzähl einen Witz', 'Mein Horoskop', 'Rülps', 'Erinnere mich um 19 Uhr', 'Setz Milch auf die Liste', 'Wie heißt hallo auf Latein', 'Starte einen Pomodoro', 'Notiere, dass...', 'Merk dir, dass...', 'Wo ist das Auto', 'Mein Briefing', 'Sprich leiser', '15 Prozent von 80', 'Erzähl eine Geschichte', 'Spiel 20 Minuten Regen', 'Welche Klänge gibt es ?', 'Atemübung', 'Was habe ich morgen ?', 'Merk dir den Geburtstag...', 'Lies meine Notizen', 'Sei Dolmetscher', 'Sprich wie ein Roboter', 'Normale Stimme', 'Mach mir ein Kompliment', 'Wie ist das Wetter', 'Wer ist...', 'Such im Internet', 'Die Nachrichten']

# Cas trouvés à la relecture : heures, durées, mots courants, questions ordinaires
CASES += [[case] for case in [
    ('Weck mich um halb eins', 'app=Alarm;750'), ('Weck mich um Viertel vor eins', 'app=Alarm;765'),
    ('Weck mich um 3 Uhr nachts', 'app=Alarm;180'), ('Weck mich um 12 Uhr nachts', 'app=Alarm;0'),
    ('Weck mich um 1 Uhr mittags', 'app=Alarm;780'), ('Weck mich um zehn nach acht', 'app=Alarm;490'),
    ('Weck mich um fünf vor halb acht', 'app=Alarm;445'), ('Erinnere mich heute Nacht um 3 an Paul', 'um 3 Uhr.'),
    ('Trag morgen 15 Uhr Zahnarzt in den Kalender ein', 'event=2026-03-12;15:00;0;Zahnarzt'),
    ('Erinnere mich in einer halben Stunde', 'timer=1800;'), ('Stell einen 5-Minuten-Timer', 'timer=300;'),
    ('Timer zweieinhalb Minuten', 'timer=150;'), ('Timer zweieinhalb Stunden', 'timer=9000;'),
    ('Starte noch einen Pomodoro', '25 Minuten'),
    ('Was ist heute für ein Tag?', NOTHING), ('Welcher Tag ist heute?', NOTHING), ('Was habe ich gerade gesagt?', NOTHING),
]]
SCREEN_MODEL = ['Notiere, dass...', 'Wo ist das Auto', 'Wie ist das Wetter', 'Wer ist...', 'Such im Internet', 'Die Nachrichten']
OPEN = 'Öffne'

# Tel que la reconnaissance vocale l'a écrit
CASES += [[case] for case in [('Weckt mich um halb 8', 'app=Alarm;450'), ('Stell ein Time auf 5 Minuten', 'timer=300;'), ('Spiel 20 Minuten Langregen', 'app=Relax;3;20'), ('Atomübung', 'play==respire')]]
CASES += [[case] for case in [('Sprich leise', 'volume=-15'), ('Macht das Radio an', 'order=app=Web Radio'),
                               ('Spiel 20 Minuten langer Regen', 'app=Relax;3;20')]]

# Caractères
CASES += [[case] for case in [('Sei grummelig', 'mürrisch'), ('Pixel, sei ein Pirat', 'Pirat'), ('Sprich wie ein Butler', 'Diensten'), ('Sei derb', 'endlich'), ('Sei technisch', 'Register'), ('Sei wieder normal', 'der Alte'), ('Was ist ein Butler?', None), ('Erkläre mir diese Technik', None), ('Coach-Modus', 'Champion')]]

# les flux de l'appli News
CASES += [[('Lies meine Nachrichten vor', 'order=app=News;read')]]
