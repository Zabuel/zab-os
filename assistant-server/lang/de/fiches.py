import re

ABOUT = 'Anleitung: wie funktioniert die Soundbox, wie füge ich Geschichten hinzu.'
ASKS = re.compile(
    r"(?:wie (?:funktionieren|funktioniert|benutze ich|benutzt man|verwende ich|passe ich|füge ich|ändere ich)|"
    r"wozu (?:ist|dient)|erkläre? mir|erklär|was braucht|welche dateien braucht)"
    r"\s*(.+?)(?: (?:an|hinzu|gut))?\W*$")
BEFORE, AFTER = r"(?<![\w-])", r"(?=(?:[- ]app)?\s*$)"
APP = re.compile(r"\b(app|anwendung|spiel)\b|-app\b")
GENERIC = re.compile(r"maus|wetter|musik|würfel|echo|radio|wecker|tastatur|notizen|übertragung|auto|rechner|hintergrund")
MORE = [('Language', r'sprachwahl|sprache'), ('Wallpaper', r'hintergrundbild(?:er)?|wallpaper'),
        ('Assistant', r'assistent|pixel'), ('Stories', r'(?:gutenacht)?geschichten?')]
CARDS = {
    'Web Radio': "Das Webradio spielt Internetsender. Seine Listen sind die Dateien zab-radio-name.json in /zab/radio auf der Karte. Für eine neue kopierst du eine Datei und gibst jedem Sender Name und http-Adresse an, höchstens 64 Kilobit.",
    'Music Player': "Der Musikplayer spielt MP3, FLAC und MIDI aus dem Ordner, den du mit L wählst. Kopiere einfach deine Lieder auf die Karte. Für MIDI legst du eine sf2-Klangbank von etwa 3 Megabyte in /zab/soundfont.",
    'Voice Memo': "Das Diktiergerät nimmt mit R auf, L öffnet die Liste zum Hören oder Löschen. Nichts vorzubereiten: die Memos sind WAV-Dateien in /zab/notes.",
    'Sound Meter': "Der Schallpegelmesser zeigt den Mikrofonpegel mit Minimum und Maximum. Hoch und runter stellen die Verstärkung, links und rechts die Eichung. Keine Datei nötig.",
    'Morse': "Tippe eine Nachricht und drücke Enter: sie wird gemorst, mit Ton, LED und Bildschirm. Links und rechts ändern das Tempo. Keine Datei nötig.",
    'Sound Box': "Die Soundbox spielt pro Taste einen Ton. Sie liest 16-Bit-WAV aus /zab/soundbox. Der Anfang des Namens nennt die Taste: 'a - Sirene.wav' für A oder 'space - Hupe.wav' für die Leertaste. Ersetze oder ergänze eigene.",
    'Moo Box': "Die Muhbox ruft, wenn du sie eine Vierteldrehung kippst. Sie liest cow.wav, duck.wav und pig.wav in /zab/moobox. Ersetze sie durch eigene 16-Bit-WAV, am besten mono, mit denselben Namen.",
    'Guitar Tuner': "Das Stimmgerät hört zu und zeigt den Ton, zu tief, richtig oder zu hoch. Spiele eine Saite nach der anderen. Keine Datei nötig.",
    'Metronome': "Das Metronom schlägt 30 bis 260 Mal pro Minute: links und rechts stellen das Tempo, P pausiert. Keine Datei nötig.",
    'Relax': "Relax berechnet ruhige Klänge: Regen, Gewitter, Wellen, Wind, Lagerfeuer und Rauschen. Links und rechts wechseln, T stellt den Stopp ein. Keine Datei nötig.",
    'Car Travel': "Eine zufällige Autofahrt zum Zuhören. Die Umgebungsgeräusche sind die WAV in /zab/car: ohne sie fehlen sie einfach. Du kannst sie unter gleichem Namen ersetzen. Gespeicherte Fahrten liegen in /zab/car/trips.",
    'Fireworks': "Ein Feuerwerk über der Stadt. Die Leertaste startet eine Rakete, J die Fontänen. Keine Datei nötig.",
    'Spirit Level': "Die Blase steigt zur höheren Seite. Enter nimmt die aktuelle Lage als Null. Keine Datei nötig.",
    'TV Remote': "Eine Infrarot-Fernbedienung. Jeder Fernseher ist eine json-Datei in /zab/remote, zwei TCL-Modelle entstehen von selbst. Für deinen kopierst du eine und änderst Name, Protokoll rca oder nec, Adresse und Codes.",
    'Keyboard': "Der Cardputer wird zur Tastatur für PC oder Handy, per USB oder Bluetooth als ZAB Input. Fn und L wechseln das Layout. Keine Datei nötig.",
    'Air Mouse': "Eine Maus per USB oder Bluetooth: kippe den Cardputer für den Zeiger oder lass ihn sich allein bewegen, damit der PC wach bleibt. M wechselt den Modus. Keine Datei nötig.",
    'ShortCut': "Kurzbefehle für den PC per USB oder Bluetooth: Wiedergabe, Lautstärke, Mikrofon, Sperren, Bildschirmfoto und Folien. Keine Datei nötig.",
    'Gamepad': "Der Cardputer wird zum Gamepad per USB oder Bluetooth, Kippen bewegt den Stick. Manche Spiele brauchen eine Zuordnung, etwa mit Steam. Keine Datei nötig.",
    'QR Code': "Zeigt einen QR-Code für Text, Link oder ein gespeichertes WLAN, nach der PIN. Keine Datei nötig: die letzten Texte liegen in /zab/config.",
    'Notepad': "Textnotizen in /zab/notepad. N legt eine an. Du kannst auch txt-Dateien am PC schreiben und dorthin kopieren.",
    'Calculator': "Der Rechner löst, was du tippst, mit Klammern, Potenzen und Wurzeln. Keine Datei nötig.",
    'Converter': "Rechnet Längen, Gewichte, Temperaturen, Währungen und mehr um. Die Kurse kommen per WLAN aus dem Internet, R aktualisiert. Keine Datei nötig.",
    'Dice': "Ein bis sechs Würfel: hoch und runter für die Zahl, Enter oder Leertaste würfelt. Keine Datei nötig.",
    'PassBomb': "Eine Lunte unbekannter Länge brennt: gebt den Cardputer weiter, wer ihn beim Knall hält, verliert. Fn und Opt stellen die Dauer. Der Knall nutzt die Töne aus /zab/soundbox, falls vorhanden.",
    'Marble Maze': "Kippe die Kugel zum Schachfeld, ohne in die Löcher zu fallen. Liegt der Ton „Magic“ in /zab/soundbox, erklingt er am Ziel.",
    'Tightrope': "Kippe nach links oder rechts, damit der Seiltänzer trotz Wind oben bleibt. Liegt „Sad trombone“ in /zab/soundbox, erklingt er beim Sturz.",
    'Brick Breaker': "Zehn Level Steine brechen: Pfeile, Strg, Leertaste oder Kippen bewegen den Schläger, mit fallenden Boni. Keine Datei nötig.",
    'Echo': "Wiederhole die wachsende Folge aus Farben oder Buchstaben. Keine Datei nötig.",
    'Vocalize': "Höre Töne und singe sie nach: du bekommst eine Note von 20. Keine Datei nötig.",
    'Reflex Duel': "Zwei Spieler auf Strg und Leertaste: wer zuerst nach dem Signal drückt, punktet. Zu früh verschenkt den Punkt. Keine Datei nötig.",
    'Word Rain': "Wörter fallen: tippe sie, bevor sie unten sind. Drei Tempi, keine Datei nötig.",
    'Alarm': "Stelle die Zeit und drücke Enter. Lass den Cardputer in dieser App an. Die Zeit kommt aus dem Internet. Keine Datei nötig.",
    'Countdown': "Die Pfeile stellen die Dauer, Enter startet, am Ende klingelt es. Keine Datei nötig.",
    'Stopwatch': "Enter startet und stoppt, Leertaste merkt eine Zeit, L zeigt sie. Keine Datei nötig.",
    'Pomodoro': "Arbeitsblöcke von 50, 25, 10 oder 5 Minuten mit den Tasten 1 bis 4, dann Enter. Keine Datei nötig.",
    'World Clock': "Die Uhrzeit weltweit: links und rechts wechseln das Land, hoch und runter den Kontinent. Braucht WLAN.",
    'Days Left': "Zählt die Tage bis zu deinen Terminen: L öffnet die Liste, N fügt hinzu. Gespeichert in /zab/config/zab-days.json.",
    'Calendar': "Zeigt Monat und Termine, gespeichert in /zab/config/zab-calendar.json. Du kannst sie mir diktieren oder Google Kalender abgleichen.",
    'Language': "Language im Menü System wählt die Sprache von zab-os und meine: Französisch, Englisch, Spanisch, Deutsch oder Japanisch.",
    'Wallpaper': "Wallpaper im Menü System wählt den Hintergrund: links und rechts zur Vorschau, Enter behält ihn. Sie sind eingebaut, es gibt keine Datei hinzuzufügen.",
    'Wi-Fi Setup': "Wi-Fi Setup speichert deine Netze, mit PIN geschützt, in /zab/config: ändere diese Datei nicht von Hand.",
    'Wi-Fi Transfer': "Zeigt eine Adresse und einen Code: öffne sie im Browser im selben Netz, Benutzer zab, um Dateien der Karte zu senden oder zu holen.",
    'USB Drive': "Zeigt die SD-Karte dem PC als USB-Stick. Wirf sie vor dem Verlassen aus.",
    'Charge': "Der Lademodus schaltet WLAN und Bildschirm ab, um schneller zu laden. Kabel an, Schalter auf ON.",
    'Weather': "Wetter heute und an den drei folgenden Tagen. Braucht WLAN. S fügt eine Stadt hinzu, gespeichert in /zab/config.",
    'Assistant': "Ich arbeite mit dem Server auf deinem PC: starte start.bat in assistant-server, im selben Netz. Halte R zum Sprechen. Auf der Karte brauche ich /zab/assistant mit dem Code aus der Installation.",
    'Stories': "Meine Geschichten liegen auf dem PC, nicht auf der Karte: eine Textdatei je Geschichte in assistant-server/stories, der Titel in der ersten Zeile. Deutsche kommen in stories/de. Ohne Datei erfinde ich eine.",
}
