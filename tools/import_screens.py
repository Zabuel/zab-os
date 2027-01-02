# Copie les captures de la carte (\zab\screenshot) dans catalog/screens/<application>/, pour le carrousel
# de Zab-OS Installer. Usage : python tools/import_screens.py D:\zab\screenshot
# La carte n'est que lue ; ce qui est personnel est masque sur les copies
import shutil, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'catalog' / 'screens'
DOC = ROOT / 'documentation' / 'screens'   # pour les applications sans capture recente

# application (nom du menu) -> captures du sous-dossier InApp, la plus parlante d'abord
APPS = {
    'Web Radio': 'Web-Radio-2', 'Music Player': 'Mp3-Player', 'Voice Memo': 'Audio-note',
    'Sound Meter': 'Sonometer Sonometer-2', 'Morse': 'Morse',
    'Sound Box': 'Sound-Box SoundBox-2', 'Moo Box': 'Cow-Box Cox-Box-2',
    'Guitar Tuner': 'Guitar-Tuner', 'Metronome': 'Metronome', 'Relax': 'Relax',
    'Car Travel': 'Car-Travel Car-Travel-2', 'Fireworks': 'Fireworks FireWorks-2',
    'Assistant': 'Pixel', 'Spirit Level': 'Niveau-bulle', 'TV Remote': 'Tv-Remote',
    'Keyboard': 'Pc-Keyboard', 'ShortCut': 'Pc-Shortcuts', 'QR Code': 'Qr-Code',
    'Notepad': 'Notepad', 'Calculator': 'Calculator', 'Converter': 'Converter',
    'Dice': 'Dice', 'PassBomb': 'Pass-Bomb', 'Marble Maze': 'Ball-Maze',
    'Tightrope': 'Tight-Line', 'Brick Breaker': 'Breakout Breakout-2', 'Echo': 'Echo',
    'Vocalize': 'Vocalize-play Vocalize-menu Vocalize-note',
    'Reflex Duel': 'Reflex-3 Reflex-5 Reflex-7 Reflex-9 Reflex-11 Reflex-Faux-Depart Reflex-2 Reflex-4 '
                   'Reflex-6 Reflex-8 Reflex-10',
    'Word Rain': 'Word-rain', 'Minesweeper': 'Demineur', 'Hangman': 'Pendu-2 Pendu Pendu-3',
    'Mystery Word': 'Mot-Mystere-2 Mot-Mystere-12 Mot-Mystere-10 Mot-Mystere-1',
    'Numbers & Letters': 'Chiffres-lettres Chiffres-lettres-3 Chiffres-lettres-2 Chiffres-lettres-4 '
                         'Chiffres-lettres-5 Chiffres-lettres-7',
    'Alarm': 'alarm', 'Countdown': 'CountDown', 'Stopwatch': 'Chronometer',
    'Pomodoro': 'Pomodoro', 'World Clock': 'World-clock', 'Days Left': 'DaysLeft',
    'Calendar': 'Calendar', 'Language': 'Settings-Lang', 'Wallpaper': 'Wallpapers',
    'Wi-Fi Setup': 'Wifi-Setup Wifi-Setup-1', 'Wi-Fi Transfer': 'Wifi-Transfert',
    'Charge': 'Battery-Charge', 'Weather': 'Weather Weather-2',
    'News': 'News-Rss-List News-Item News-Item-Detail',
    'GPS': 'Lora-Gps-Radar', 'Sun Clock': 'Lora-Time', 'Zone Alert': 'Lora-Zone',
    'BLE Scanner': 'BLE-Scanner BLE-Tracker BLE-Tracker-3 BLE-Tracker-2 BLE-Reader', 'BLE Radar': 'BLE-Radar',
}
FROM_DOC = {'Air Mouse': 'pc-airmouse', 'Gamepad': 'pc-gamepad'}

# a masquer : capture -> (zone, texte de remplacement, couleur, centre)
HIDE = {
    'Wifi-Setup': [((50, 1, 132, 16), 'MonWiFi', (168, 85, 247), False)],
    'Wifi-Transfert': [((168, 61, 214, 78), '0000', (168, 85, 247), False)],
    'Weather': [((98, 1, 158, 16), 'Paris', (150, 150, 150), False)],
    'Weather-2': [((98, 1, 158, 16), 'Paris', (150, 150, 150), False)],
    'DaysLeft': [((30, 20, 210, 45), 'Vacances', (255, 255, 255), True)],
}


def main(source):
    source = Path(source)
    wanted = [n for names in APPS.values() for n in names.split()]
    missing = [n for n in wanted if not (source / 'InApp' / (n + '.bmp')).is_file()]
    if missing:
        sys.exit('Captures introuvables : ' + ', '.join(missing))
    font = ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf', 13)
    shutil.rmtree(OUT, ignore_errors=True)
    for app, names in APPS.items():
        (OUT / app).mkdir(parents=True)
        for i, name in enumerate(names.split()):
            image = Image.open(source / 'InApp' / (name + '.bmp')).convert('RGB')
            draw = ImageDraw.Draw(image)
            for box, text, color, centred in HIDE.get(name, []):
                draw.rectangle(box, fill=(0, 0, 0))
                x = (box[0] + box[2] - draw.textlength(text, font=font)) / 2 if centred else box[0] + 3
                draw.text((x, box[1] - 2), text, font=font, fill=color)
            image.save(OUT / app / ('%02d.png' % (i + 1)), optimize=True)
    for app, name in FROM_DOC.items():
        (OUT / app).mkdir(parents=True)
        Image.open(DOC / (name + '.png')).convert('RGB').save(OUT / app / '01.png', optimize=True)
    print(len(APPS) + len(FROM_DOC), 'applications,', len(list(OUT.rglob('*.png'))), 'images')


if __name__ == '__main__':
    main(sys.argv[1])
