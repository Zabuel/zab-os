import re

ABOUT = 'Apps: open the metronome, turn on the radio.'
APPS = [('Web Radio', r'web ?radio|radio', 'the radio'), ('Music Player', r'music player|mp3 player|music', 'the music player'),
        ('Voice Memo', r'voice (?:memo|recorder)|dictaphone', 'the voice recorder'),
        ('Sound Meter', r'sound (?:level )?meter', 'the sound meter'), ('Morse', r'morse(?: code)?', 'the Morse code'),
        ('Sound Box', r'sound ?box', 'the sound box'), ('Guitar Tuner', r'(?:guitar )?tuner', 'the tuner'),
        ('Metronome', r'metronome', 'the metronome'), ('Relax', r'relax(?:ation)?', 'the relaxation app'),
        ('Car Travel', r'car travel|car (?:trip|ride)(?: simulator)?', 'the car trip'), ('Keyboard', r'keyboard', 'the keyboard'),
        ('Air Mouse', r'(?:air )?mouse', 'the air mouse'), ('ShortCut', r'shortcuts?', 'the shortcuts'),
        ('Gamepad', r'game ?pad|controller', 'the gamepad'), ('Spirit Level', r'spirit level|level', 'the spirit level'),
        ('TV Remote', r'(?:tv )?remote(?: control)?', 'the remote'), ('QR Code', r'qr ?code', 'the QR code'),
        ('Notepad', r'note ?pad|notes', 'the notepad'), ('Calculator', r'calculator', 'the calculator'),
        ('Converter', r'converter', 'the converter'), ('Dice', r'dice', 'the dice'), ('Alarm', r'alarm(?: clock)?', 'the alarm'),
        ('Countdown', r'timer|countdown', 'the timer'), ('Stopwatch', r'stop ?watch', 'the stopwatch'),
        ('Pomodoro', r'pomodoro', 'the pomodoro'), ('World Clock', r'world clock', 'the world clock'),
        ('Days Left', r'days left|day counter', 'the day counter'), ('Calendar', r'calendar|agenda', 'the calendar'),
        ('Wi-Fi Setup', r'wi-?fi (?:setup|settings)', 'the Wi-Fi settings'),
        ('Wi-Fi Transfer', r'(?:wi-?fi |file )?transfer', 'the file transfer'), ('USB Drive', r'usb (?:drive|stick)', 'the USB drive'),
        ('Charge', r'charg(?:e|ing)(?: mode)?', 'the charging mode'), ('PassBomb', r'pass ?bomb|hot potato', 'PassBomb'),
        ('Marble Maze', r'(?:marble )?maze', 'the maze'), ('Tightrope', r'tight ?rope', 'the tightrope'),
        ('Brick Breaker', r'brick ?breaker|breakout', 'Brick Breaker'), ('Echo', r'(?:echo|simon)(?: game)?', 'the Echo game'),
        ('Vocalize', r'vocalize|singing game', 'Vocalize'), ('Reflex Duel', r'reflex(?: duel)?', 'the reflex duel'),
        ('Word Rain', r'word rain|typing game', 'Word Rain'), ('Moo Box', r'moo ?box', 'the moo box'),
        ('Fireworks', r'fire ?works?', 'the fireworks'), ('Weather', r'weather', 'the weather')]
STRICT = {'Dice', 'Pomodoro'}
START = (r"^\W*(?:(?:ok|okay|pixel|please|can you|could you|let's)\W+)*(?P<verb>open|launch|start|show|turn on|switch on|"
         r"put on|play|go to|switch to)(?: me)?\s+(?:up )?(?:(?:the|a|an|my|some) )?")
END = r"(?P<app> app(?:lication)?)?(?:\W+please)?\W*$"


def command(text, said):
    found = re.search(f'{START}(?:{said}){END}', text)
    if found:
        verb = found['verb']
        return verb in ('open', 'show'), verb in ('put on', 'play', 'turn on', 'switch on'), bool(found['app'])


def opening(answer):
    return f'Opening {answer}.'
