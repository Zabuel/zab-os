"""L'arbre du menu de zab-os (firmware/src/main.cpp, les Node ROOT / TOP / ... : meme ordre, memes noms,
memes dossiers), tenu a jour a la main a chaque application ajoutee ou deplacee dans le menu. Un dossier
est un tuple (nom, [enfants]) ; une appli est juste son nom.

Importe par tools/capture_apps.py (pilotage du Cardputer) et tools/build_menu_views.py (icones et pages a
partir des captures) : une seule liste a corriger, sans dependance externe (pas de pyserial ni de Pillow)
pour que les deux outils, qui tournent chacun avec son propre Python, puissent l'importer.

installer/ZabOSInstaller.cs (MenuTree) en garde sa propre copie, en C# : pas d'import possible depuis
Python. A verifier et completer a la main, dans le meme ordre, des qu'une entree change ici.
"""

MENU = [
    ('Audio', [
        ('Player', ['Web Radio', 'Music Player']),
        ('Tools', ['Voice Memo', 'Sound Meter']),
        ('Fun', ['Sound Box', 'Moo Box']),
        ('Guitar', ['Guitar Tuner', 'Metronome']),
        ('Relaxation', ['Relax', 'Car Travel', 'Fireworks']),
    ]),
    'Assistant',
    ('Tools', [
        'Torch', 'Spirit Level', 'Calculator', 'Converter', 'QR Code', 'TV Remote', 'Morse',
        ('PC', ['Keyboard', 'Air Mouse', 'ShortCut', 'Vault', 'Gamepad']),
    ]),
    ('Organizer', ['TaskList', 'Calendar', 'Days Left', 'Notepad']),
    ('Clock', ['Alarm', 'Countdown', 'Stopwatch', 'Pomodoro', 'World Clock']),
    ('Game', [
        ('Brain', ['Mystery Word', 'Hangman', 'Numbers & Letters', 'Minesweeper', 'Echo']),
        ('Action', ['Marble Maze', 'Tightrope', 'Brick Breaker', 'Reflex Duel', 'Word Rain', 'Vocalize']),
        ('Party', ['Dice', 'PassBomb']),
    ]),
    ('Modules', [
        ('BLE', ['BLE Scanner', 'BLE Radar']),
        ('Cap LoRa', ['GPS', 'Speedometer', 'GPS Track', 'Find Back', 'Geocaching', 'Zone Alert', 'Sun Clock',
                      'Radio Analyzer']),
        'MeshChat',
    ]),
    ('Internet', ['Weather', 'News']),
    ('System', ['Language', 'Wallpaper', 'Wi-Fi Setup', 'Wi-Fi Transfer', 'USB Drive', 'Charge']),
]

# Jamais pilotees/capturees automatiquement : MeshChat depend d'un programme installe a part (plante si
# absent). USB Drive, elle, se capture normalement en version de capture (ZAB_CAPTURE, voir usbdrive.cpp) :
# son vrai firmware coupe les captures et la liaison serie, celui-la non
SKIPPED = {'MeshChat'}
