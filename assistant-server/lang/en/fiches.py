import re

ABOUT = 'User guide: how does the sound box work, how to add stories.'
ASKS = re.compile(
    r"(?:how (?:does|do) (.+?) works?\W*$|(?:how (?:do i|can i|to) (?:use|customi[sz]e|add|change|edit)|what is|what's|"
    r"explain(?: to me)?|what files? (?:does|do)|which files? (?:does|do|for)|what does) (.+?)(?: (?:need|do|for|work))?\W*$)")
BEFORE, AFTER = r"(?<![\w-])", r"(?=(?: (?:app|application|game))?\s*$)"
APP = re.compile(r"\b(app|application|game)\b")
GENERIC = re.compile(r"mouse|level|echo|music|weather|keyboard|dice|transfer|notes|timer|alarm|calendar|remote|radio|controller")
MORE = [('Language', r'language (?:setting|menu)'), ('Wallpaper', r'wallpapers?|backgrounds?'),
        ('Assistant', r'assistant|pixel'), ('Stories', r'(?:bedtime )?stor(?:y|ies)')]
CARDS = {
    'Web Radio': "Web Radio plays internet stations. Its lists are the zab-radio-name.json files in /zab/radio on the card. To add one, copy a file and give each station a name and an http address, 64 kilobits at most.",
    'Music Player': "The music player plays MP3, FLAC and MIDI from the card folder you pick with L. Just copy your songs to the card. For MIDI, add an sf2 sound bank of about 3 megabytes to /zab/soundfont.",
    'Voice Memo': "The voice recorder records with R, and L opens the list to play or delete. Nothing to prepare: memos are WAV files in /zab/notes.",
    'Sound Meter': "The sound meter shows the microphone level with minimum and maximum. Up and down set the gain, left and right the calibration. No file needed.",
    'Morse': "Type a message and press Enter: it is played in Morse with sound, LED and screen. Left and right set the speed. No file needed.",
    'Sound Box': "The sound box plays one sound per key. It reads 16 bit WAV files in /zab/soundbox. The start of the name gives the key: 'a - Siren.wav' for A, or 'space - Horn.wav' for the space bar. Replace or add your own.",
    'Moo Box': "The moo box calls when you tilt it a quarter turn. It reads cow.wav, duck.wav and pig.wav in /zab/moobox. Replace them with your 16 bit WAV files, mono preferably, with the same names.",
    'Guitar Tuner': "The tuner listens to the microphone and shows the note, flat, in tune or sharp. Play one string at a time. No file needed.",
    'Metronome': "The metronome runs from 30 to 260 beats per minute: left and right set the tempo, P pauses. No file needed.",
    'Relax': "Relax computes calm sounds: rain, storm, waves, wind, campfire and noise. Left and right change the sound, T sets auto stop. No file needed.",
    'Car Travel': "A random car trip to listen to. Its ambient sounds are the WAV files in /zab/car: without them they are simply missing. You can replace them, keeping the same names. Saved trips go to /zab/car/trips.",
    'Fireworks': "Fireworks over the city, computed by the Cardputer. Space launches a rocket and J the fountains. No file needed.",
    'Spirit Level': "The bubble moves to the higher side. Enter takes the current position as level. No file needed.",
    'TV Remote': "An infrared TV remote. Each TV is a json file in /zab/remote, two TCL models are created automatically. For yours, copy one and change the name, the rca or nec protocol, the address and the key codes.",
    'Keyboard': "The Cardputer becomes a keyboard for a PC or phone, over USB or Bluetooth as ZAB Input. Fn and L switch the layout. No file needed.",
    'Air Mouse': "A USB or Bluetooth mouse: tilt the Cardputer to move the pointer, or let it move on its own to keep the PC awake. M changes mode. No file needed.",
    'ShortCut': "PC shortcuts over USB or Bluetooth: playback, volume, microphone, lock, screenshot and slides. No file needed.",
    'Gamepad': "The Cardputer becomes a gamepad over USB or Bluetooth, and tilting it moves the stick. Some games need mapping, with Steam for instance. No file needed.",
    'QR Code': "Shows a QR code for a text, a link or a saved Wi-Fi, after the PIN. No file needed: the last texts are kept in /zab/config.",
    'Notepad': "Notes as text files in /zab/notepad. N creates one. You can also write txt files on the PC and copy them into that folder.",
    'Calculator': "The calculator solves what you type, with parentheses, powers and roots. No file needed.",
    'Converter': "Converts lengths, weights, temperatures, currencies and more. Exchange rates come from the internet over Wi-Fi, R refreshes them. No file needed.",
    'Dice': "One to six dice: up and down set the number, Enter or Space rolls. No file needed.",
    'PassBomb': "A fuse of secret length burns: pass the Cardputer around, whoever holds it at the bang loses. Fn and Opt set the duration. The blast uses the sounds of /zab/soundbox if present.",
    'Marble Maze': "Tilt to lead the marble to the checkered square without falling into holes. If /zab/soundbox holds the Magic sound, it plays on arrival.",
    'Tightrope': "Tilt left or right to keep the walker up despite the wind. If /zab/soundbox holds Sad trombone, it plays on a fall.",
    'Brick Breaker': "Ten levels of brick breaking: arrows, Ctrl, Space or tilting move the paddle, with falling bonuses. No file needed.",
    'Echo': "Repeat the growing sequence of colors or letters. No file needed.",
    'Vocalize': "Listen to notes then sing them: you get a mark out of 20. No file needed.",
    'Reflex Duel': "Two players on Ctrl and Space: first on the signal scores, too early gives the point away. No file needed.",
    'Word Rain': "Words fall: type them before they land. Three speeds, no file needed.",
    'Alarm': "Set the time and press Enter to arm. Leave the Cardputer on in this app. It gets the time from the internet. No file needed.",
    'Countdown': "Arrows set the duration, Enter starts, and it rings at the end. No file needed.",
    'Stopwatch': "Enter starts and stops, Space records a lap, L lists them. No file needed.",
    'Pomodoro': "Work sessions of 50, 25, 10 or 5 minutes with keys 1 to 4, then Enter. No file needed.",
    'World Clock': "Time around the world: left and right change country, up and down continent. It needs Wi-Fi. No file needed.",
    'Days Left': "Counts the days before your events: L opens the list, N adds one. They are kept in /zab/config/zab-days.json.",
    'Calendar': "Shows the month and your events, kept in /zab/config/zab-calendar.json. You can dictate them to me, or sync Google Calendar.",
    'Language': "Language, in the System menu, sets the language of zab-os and mine: French, English, Spanish, German or Japanese.",
    'Wallpaper': "Wallpaper, in the System menu, picks the background behind the tiles: left and right to preview, Enter to keep. They are built in, there is no file to add.",
    'Wi-Fi Setup': "Wi-Fi Setup saves your networks, protected by a PIN. Everything goes to /zab/config: do not edit that file by hand.",
    'Wi-Fi Transfer': "Shows an address and a code: open it in a browser on the same network, user zab, to send or get files from the card.",
    'USB Drive': "Shows the SD card to the PC as a USB stick to copy files. Eject it before leaving.",
    'Charge': "Charging mode turns Wi-Fi and screen off to charge faster. Plug the cable, switch ON.",
    'Weather': "Today's weather and the next three days. It needs Wi-Fi. S adds a city, kept in /zab/config.",
    'Assistant': "I work with the server on your PC: run start.bat in assistant-server, on the same network. Hold R to talk. On the card I need the /zab/assistant folder, with the code written by the installer.",
    'Stories': "My stories are on the PC, not on the card: one text file per story in assistant-server/stories, the title on the first line. English ones go in stories/en. With no file, I make one up.",
}
