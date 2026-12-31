# Fabrique les bruitages de la Sound Box par synthese (aucun enregistrement) :
#   python tools/make_sounds.py
# Les fichiers "<touche> - <nom>.wav" sont ecrits a cote de ce script.
import math, os, random, struct, wave

PI2 = 2 * math.pi
HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sdcard', 'zab', 'soundbox')
random.seed(7)  # memes fichiers a chaque fois


class Sound:
    def __init__(self, seconds, rate=22050):
        self.rate = rate
        self.data = [0.0] * int(seconds * rate)

    def add(self, start, samples, gain=1.0):
        at = int(start * self.rate)
        for i, v in enumerate(samples):
            if 0 <= at + i < len(self.data):
                self.data[at + i] += v * gain
        return self

    def tone(self, start, length, freq, gain=0.5, shape='sine', attack=0.005, release=0.02, decay=0.0):
        """freq : nombre ou fonction du temps (Hz)"""
        phase, out = 0.0, []
        n = int(length * self.rate)
        for i in range(n):
            t = i / self.rate
            f = freq(t) if callable(freq) else freq
            phase += f / self.rate
            p = phase % 1.0
            if shape == 'sine':
                v = math.sin(PI2 * p)
            elif shape == 'square':
                v = 0.6 if p < 0.5 else -0.6
            elif shape == 'saw':
                v = 2 * p - 1
            else:  # triangle
                v = 4 * abs(p - 0.5) - 1
            env = min(1.0, t / attack if attack else 1.0, (length - t) / release if release else 1.0)
            if decay:
                env *= math.exp(-t / decay)
            out.append(v * env)
        return self.add(start, out, gain)

    def noise(self, start, length, gain=0.5, low=None, high=0.0, attack=0.002, release=0.02, decay=0.0):
        """bruit ; low / high : coupures (Hz) passe-bas et passe-haut"""
        a = 1 - math.exp(-PI2 * low / self.rate) if low else 1.0
        b = 1 - math.exp(-PI2 * high / self.rate) if high else 0.0
        lp = hp = 0.0
        raw = []
        for i in range(int(length * self.rate)):
            lp += a * (random.uniform(-1, 1) - lp)
            v = lp
            if b:
                hp += b * (lp - hp)
                v = lp - hp
            raw.append(v)
        peak = max(map(abs, raw), default=1) or 1
        out = []
        for i, v in enumerate(raw):
            t = i / self.rate
            env = min(1.0, t / attack if attack else 1.0, (length - t) / release if release else 1.0)
            if decay:
                env *= math.exp(-t / decay)
            out.append(v / peak * env)
        return self.add(start, out, gain)

    def voice(self, start, length, pitch, formants, gain=0.7, attack=0.02, release=0.06, breath=0.0):
        """source en dents de scie filtree par des resonances : cris d'animaux"""
        phase, src = 0.0, []
        for i in range(int(length * self.rate)):
            t = i / self.rate
            phase += pitch(t) / self.rate
            src.append(2 * (phase % 1.0) - 1 + random.uniform(-1, 1) * breath)
        out = [0.0] * len(src)
        for center, width, level in formants:
            y1 = y2 = 0.0
            r = math.exp(-math.pi * width / self.rate)
            for i, x in enumerate(src):
                f = center(i / self.rate) if callable(center) else center
                y = (1 - r) * x + 2 * r * math.cos(PI2 * f / self.rate) * y1 - r * r * y2
                y2, y1 = y1, y
                out[i] += y * level
        peak = max(map(abs, out), default=1) or 1
        env = [min(1.0, i / self.rate / attack, (length - i / self.rate) / release) for i in range(len(out))]
        return self.add(start, [v / peak * e for v, e in zip(out, env)], gain)

    def save(self, name, db=0.0):
        target = TARGET * 10 ** (db / 20)
        peak = max(map(abs, self.data)) or 1
        unit = [v / peak for v in self.data]
        # Gain qui donne a tous le meme volume percu ; les pointes qui depassent
        # sont arrondies (tanh) au lieu d'etre ecretees
        low, high = 0.02, 60.0
        for _ in range(16):
            gain = math.sqrt(low * high)
            if loudness([math.tanh(gain * v) for v in unit], self.rate) < target:
                low = gain
            else:
                high = gain
        with wave.open(os.path.join(HERE, name + '.wav'), 'wb') as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(self.rate)
            w.writeframes(b''.join(struct.pack('<h', int(math.tanh(gain * v) * 30000)) for v in unit))


TARGET = 0.22  # volume percu vise, 1 = pleine echelle


def loudness(samples, rate):
    """Niveau efficace des moments les plus forts, vu par un petit haut-parleur :
    les graves, qu'il rend mal et que l'oreille percoit moins, comptent peu."""
    a = math.exp(-PI2 * 500 / rate)
    x1 = y1 = 0.0
    window, total, levels = rate // 10, 0.0, []
    for i, x in enumerate(samples):
        y1 = a * (y1 + x - x1)
        x1 = x
        total += y1 * y1
        if i % window == window - 1:
            levels.append(math.sqrt(total / window))
            total = 0.0
    levels.sort(reverse=True)
    top = levels[:max(1, len(levels) // 4)]
    return math.sqrt(sum(v * v for v in top) / len(top))


def ramp(a, b, length):
    return lambda t: a + (b - a) * min(1.0, t / length)


def police():
    s = Sound(3.6)
    s.tone(0, 3.6, lambda t: 650 + 650 * (0.5 - 0.5 * math.cos(PI2 * t / 1.2)), 0.6, 'square', release=0.1)
    return s

def ambulance():
    s = Sound(3.6)
    for i in range(6):
        s.tone(i * 0.6, 0.6, 435 if i % 2 else 580, 0.6, 'square')
    return s

def doorbell():
    s = Sound(2.2)
    for start, f in ((0, 660), (0.6, 523)):
        for mult, g in ((1, 0.6), (2.76, 0.2), (5.4, 0.08)):
            s.tone(start, 1.5, f * mult, g, decay=0.45 / mult ** 0.5)
    return s

def phone():
    s = Sound(3.4)
    for burst in (0.0, 1.9):
        for i in range(24):
            f = 1400 if i % 2 else 1100
            s.tone(burst + i * 0.05, 0.05, f, 0.5, attack=0.002, release=0.004)
    return s

def notification():
    s = Sound(0.9)
    s.tone(0, 0.35, 988, 0.5, decay=0.12)
    s.tone(0.13, 0.7, 1319, 0.5, decay=0.2)
    return s

def machine_gun():
    s = Sound(1.3)
    for i in range(14):
        s.noise(i * 0.085, 0.08, 0.8, low=3500, decay=0.015)
        s.tone(i * 0.085, 0.06, ramp(220, 70, 0.05), 0.5, decay=0.02)
    return s

def bomb():
    s = Sound(3.8, 11025)
    s.tone(0, 1.4, ramp(1800, 350, 1.4), 0.25, release=0.05)
    s.noise(1.45, 2.3, 1.0, low=700, decay=0.6)
    s.noise(1.45, 0.25, 0.7, decay=0.08)
    s.tone(1.45, 1.2, ramp(90, 30, 1.0), 0.8, decay=0.45)
    return s

def dog():
    s = Sound(1.7)
    for start, base, g in ((0.0, 1.0, 1.0), (0.26, 0.92, 0.85), (0.95, 1.05, 1.0), (1.2, 0.95, 0.9)):
        length = 0.17
        arc = lambda t: math.sin(math.pi * min(1.0, t / length))
        s.voice(start, length,
                lambda t, b=base: b * (260 + 330 * arc(t)) + random.uniform(-45, 45),
                [(lambda t: 450 + 500 * arc(t), 180, 1.0), (lambda t: 1000 + 700 * arc(t), 260, 0.9),
                 (2700, 500, 0.35)], gain=g, attack=0.006, release=0.07, breath=0.9)
        s.noise(start, 0.035, 0.35 * g, low=2500, high=500, decay=0.012)
    return s

def cat():
    s = Sound(1.3)
    s.voice(0, 1.2, lambda t: 520 + 260 * math.sin(math.pi * t / 1.2) + 8 * math.sin(PI2 * 6 * t),
            [(lambda t: 500 + 900 * math.sin(math.pi * min(1, t / 0.9)), 200, 1.0),
             (lambda t: 2500 - 900 * t, 350, 0.6)], attack=0.08, release=0.35, breath=0.05)
    return s

def fart():
    s = Sound(1.1)
    s.voice(0, 1.0, lambda t: 140 - 50 * t + 26 * math.sin(PI2 * 9 * t) + random.uniform(-22, 22),
            [(420, 200, 1.0), (900, 350, 0.9), (1800, 600, 0.45)], attack=0.01, release=0.2, breath=0.45)
    return s

def laser():
    s = Sound(1.0)
    for start in (0.0, 0.22, 0.44):
        s.tone(start, 0.2, lambda t: 2600 * math.exp(-t * 14) + 150, 0.5, 'square')
    return s

def cow():
    s = Sound(1.9, 11025)
    s.voice(0, 1.8, lambda t: 110 + 45 * math.sin(math.pi * min(1, t / 1.6)),
            [(lambda t: 250 + 250 * min(1, t / 0.5), 120, 1.0), (900, 200, 0.45), (2300, 400, 0.1)],
            attack=0.2, release=0.4, breath=0.08)
    return s

def knock():
    s = Sound(1.3, 11025)
    for start in (0.0, 0.25, 0.5, 0.95):
        s.noise(start, 0.09, 0.7, low=900, decay=0.012)
        s.tone(start, 0.14, 170, 0.8, decay=0.03)
    return s

def birds():
    s = Sound(2.4)
    at = 0.0
    while at < 2.2:
        base = random.uniform(2400, 3800)
        for i in range(random.randint(2, 4)):
            s.tone(at + i * 0.09, 0.07, ramp(base, base * random.uniform(1.15, 1.5), 0.07), 0.4)
        at += random.uniform(0.35, 0.55)
    return s

def sonar():
    s = Sound(2.6)
    for i, g in enumerate((0.7, 0.25, 0.1)):
        s.tone(i * 0.55, 1.2, 1150, g, decay=0.22)
    return s

def duck():
    s = Sound(1.1)
    for start in (0.0, 0.3, 0.6):
        s.voice(start, 0.24, lambda t: 290 - 320 * t,
                [(1100, 200, 1.0), (1800, 250, 0.8), (3200, 500, 0.3)], attack=0.015, release=0.08, breath=0.2)
    return s

def alarm_clock():
    s = Sound(2.6)
    for group in range(3):
        for i in range(4):
            s.tone(group * 0.85 + i * 0.12, 0.07, 2100, 0.5, 'square', attack=0.002, release=0.005)
    return s

def sad_trombone():
    s = Sound(2.8)
    for i, (f, length) in enumerate(((294, 0.42), (277, 0.42), (262, 0.42), (247, 1.25))):
        wobble = 0.04 if i == 3 else 0.0
        s.voice(i * 0.45, length, lambda t, f=f, w=wobble: f * (1 + w * math.sin(PI2 * 5.5 * t)),
                [(500, 200, 1.0), (1200, 350, 0.6), (2400, 600, 0.2)], attack=0.05, release=0.12)
    return s

def clap(rate, center, width, decay):
    """un claquement de mains : bruit bref qui resonne autour de "center" Hz"""
    r = math.exp(-math.pi * width / rate)
    c, y1, y2, out = 2 * r * math.cos(PI2 * center / rate), 0.0, 0.0, []
    for i in range(int(decay * 6 * rate)):
        x = random.uniform(-1, 1) * math.exp(-i / rate / decay)
        y = x + c * y1 - r * r * y2
        y2, y1 = y1, y
        out.append(y)
    peak = max(map(abs, out))
    return [v / peak for v in out]

def applause():
    s = Sound(3.6)
    # Une vingtaine de personnes, chacune a son rythme et avec ses mains
    for person in range(22):
        near = 1.0 if person < 4 else random.uniform(0.15, 0.55)
        center, width = random.uniform(800, 2400), random.uniform(500, 1200)
        period = random.uniform(0.2, 0.3)
        t = random.uniform(0.0, 0.45)
        while t < 3.3:
            level = near * min(1.0, 0.4 + t / 0.5, max(0.0, (3.5 - t) / 0.9))
            s.add(t, clap(s.rate, center * random.uniform(0.92, 1.08), width, random.uniform(0.003, 0.008)), level)
            t += period * random.uniform(0.85, 1.15)
    return s

def heartbeat():
    s = Sound(2.6)
    for beat in (0.0, 0.85, 1.7):
        for start, g in ((0.0, 1.0), (0.24, 0.75)):
            at = beat + start
            s.tone(at, 0.2, ramp(190, 110, 0.12), g, 'square', attack=0.004, decay=0.05)
            s.tone(at, 0.14, ramp(520, 330, 0.1), 0.5 * g, decay=0.035)
            s.noise(at, 0.07, 0.6 * g, low=900, high=250, decay=0.018)
    return s

def car_horn():
    s = Sound(1.3)
    for start, length in ((0.0, 0.25), (0.35, 0.85)):
        s.tone(start, length, 405, 0.35, 'saw')
        s.tone(start, length, 510, 0.35, 'saw')
    return s

def bike_bell():
    s = Sound(1.4)
    for start in (0.0, 0.22):
        for i in range(8):
            for f, g in ((2350, 0.25), (3760, 0.12)):
                s.tone(start + i * 0.018, 0.5 if i == 7 else 0.03, f, g, attack=0.001, decay=0.15)
    return s

def boing():
    s = Sound(1.2)
    pitch = lambda t: 300 + 520 * t + 190 * math.sin(PI2 * 15 * t) * math.exp(-t * 2.0)
    s.tone(0, 1.1, pitch, 0.6, 'square', decay=0.55)
    s.tone(0, 1.1, lambda t: 2 * pitch(t), 0.3, 'triangle', decay=0.4)
    return s

def coin():
    s = Sound(0.8)
    s.tone(0, 0.07, 1047, 0.4, 'square')
    s.tone(0.07, 0.65, 1568, 0.4, 'square', decay=0.2)
    return s

def mosquito():
    s = Sound(2.0)
    s.tone(0, 2.0, lambda t: 620 + 45 * math.sin(PI2 * 2.3 * t) + 20 * math.sin(PI2 * 7.1 * t), 0.5, 'saw',
           attack=0.6, release=0.3)
    return s

def drum_roll():
    s = Sound(3.2)
    t, n = 0.0, 0
    while t < 1.9:
        s.noise(t, 0.045, 0.2 + 0.4 * t / 1.9 + (0.08 if n % 2 else 0), low=5000, high=300, decay=0.02)
        t += 0.033
        n += 1
    s.noise(1.95, 1.2, 0.9, high=3000, decay=0.4)
    s.tone(1.95, 0.3, ramp(130, 60, 0.2), 0.8, decay=0.09)
    return s

def rimshot():
    s = Sound(1.6)
    for start, f in ((0.0, 190), (0.2, 140)):
        s.tone(start, 0.18, ramp(f, f * 0.6, 0.15), 0.8, decay=0.06)
        s.noise(start, 0.05, 0.3, low=3000, decay=0.02)
    s.noise(0.5, 1.0, 0.7, high=3500, decay=0.3)
    return s

def wrong():
    s = Sound(1.0)
    s.tone(0, 0.9, 140, 0.4, 'square')
    s.tone(0, 0.9, 147, 0.4, 'saw')
    return s

def correct():
    s = Sound(1.3)
    for i, f in enumerate((784, 988, 1175, 1568)):
        s.tone(i * 0.09, 0.9, f, 0.3, decay=0.25)
    return s

def slide_up():
    s = Sound(1.0)
    s.tone(0, 0.95, lambda t: 350 * 4 ** (t / 0.95) * (1 + 0.012 * math.sin(PI2 * 7 * t)), 0.6, attack=0.04, release=0.08)
    return s

def slide_down():
    s = Sound(1.2)
    s.tone(0, 1.15, lambda t: 1500 * 0.22 ** (t / 1.15) * (1 + 0.012 * math.sin(PI2 * 7 * t)), 0.6, attack=0.04, release=0.1)
    return s

def thunder():
    s = Sound(4.0, 11025)
    s.noise(0, 0.3, 0.9, decay=0.09)
    for start, g in ((0.1, 1.0), (0.7, 0.7), (1.4, 0.5), (2.2, 0.35)):
        s.noise(start, 1.7, g, low=220, attack=0.05, decay=0.55)
    return s

def glass():
    s = Sound(1.6)
    s.noise(0, 0.2, 0.9, high=2500, decay=0.06)
    for _ in range(45):
        t = random.uniform(0, 0.6) ** 1.6
        s.tone(t, 0.5, random.uniform(2200, 7800), random.uniform(0.05, 0.2), attack=0.001, decay=random.uniform(0.02, 0.12))
    return s

def creaky_door():
    s = Sound(2.3, 11025)
    s.voice(0, 2.2, lambda t: 45 + 55 * math.sin(math.pi * t / 2.2) + 12 * math.sin(PI2 * 3.3 * t) + random.uniform(-4, 4),
            [(900, 60, 1.0), (1850, 90, 0.8), (3100, 150, 0.4)], attack=0.1, release=0.2)
    return s

def ghost():
    s = Sound(3.2)
    for detune, g in ((1.0, 0.45), (1.015, 0.3), (0.5, 0.15)):
        s.tone(0, 3.1, lambda t, d=detune: d * (430 + 170 * math.sin(math.pi * t / 3.1) + 14 * math.sin(PI2 * 5 * t)),
               g, attack=0.7, release=0.9)
    return s


def air_horn():
    s = Sound(1.7)
    for start, length in ((0.0, 0.18), (0.26, 0.18), (0.52, 1.05)):
        for f in (466, 587, 698):
            s.tone(start, length, lambda t, f=f: f * (1 + 0.006 * math.sin(PI2 * 31 * t)), 0.3, 'saw')
    return s

def whoosh():
    s = Sound(1.0)
    for i in range(18):
        k = math.sin(math.pi * (i + 0.5) / 18)
        s.noise(i * 0.045, 0.1, k, low=600 + 5000 * k, high=300 + 1500 * k, attack=0.04, release=0.05)
    return s

def zap():
    s = Sound(0.7)
    s.tone(0, 0.6, lambda t: 1800 - 2400 * t + 500 * math.sin(PI2 * 55 * t), 0.5, 'saw', decay=0.25)
    s.noise(0, 0.5, 0.3, high=2500, decay=0.12)
    return s

def crumple():
    s = Sound(1.2)
    for _ in range(140):
        s.noise(random.uniform(0, 1.0), random.uniform(0.004, 0.02), random.uniform(0.1, 1.0),
                high=random.uniform(900, 3500), decay=0.006)
    return s

def typewriter():
    s = Sound(2.2)
    t = 0.0
    while t < 1.5:
        s.noise(t, 0.03, 0.8, high=1500, decay=0.006)
        s.tone(t, 0.03, 900, 0.3, decay=0.008)
        t += random.uniform(0.09, 0.18)
    for f, g in ((2090, 0.5), (4180, 0.2)):
        s.tone(1.65, 0.55, f, g, decay=0.18)
    return s

def bubble():
    s = Sound(0.9)
    for start, f in ((0.0, 500), (0.22, 700), (0.4, 420), (0.55, 900)):
        s.tone(start, 0.09, lambda t, f=f: f * (1 + 14 * t), 0.7, attack=0.004, release=0.015)
    return s

def sparkle():
    s = Sound(1.8)
    notes = (1319, 1568, 1976, 2349, 2637, 3136, 3951)
    for i in range(16):
        s.tone(i * 0.06, 0.6, notes[i % 7] * (1 + 0.5 * (i // 14)), 0.25, attack=0.002, decay=0.14)
    return s

def cuckoo():
    s = Sound(2.0)
    for start in (0.0, 0.95):
        for at, f in ((0.0, 784), (0.3, 622)):
            s.tone(start + at, 0.26, f, 0.5, attack=0.02, release=0.08)
            s.tone(start + at, 0.26, f * 2, 0.12, attack=0.02, release=0.08)
    return s

def wolf_whistle():
    s = Sound(1.5)
    s.tone(0, 0.5, lambda t: 900 + 1500 * (t / 0.5) ** 2, 0.6, attack=0.04, release=0.04)
    s.tone(0.65, 0.8, lambda t: 900 + 1500 * math.sin(math.pi * min(1, t / 0.75)), 0.6, attack=0.04, release=0.12)
    return s

def water_drop():
    s = Sound(1.4)
    for start, f, g in ((0.0, 900, 1.0), (0.55, 1100, 0.8), (0.9, 750, 0.9)):
        s.tone(start, 0.14, lambda t, f=f: f * (1 + 9 * t * t * 10), g, attack=0.002, decay=0.05)
    return s

def crickets():
    s = Sound(3.0)
    for chirp in range(5):
        for i in range(5):
            s.tone(0.15 + chirp * 0.56 + i * 0.035, 0.022, 4200, 0.5, attack=0.004, release=0.006)
    return s

def robot():
    s = Sound(1.7)
    t = 0.0
    while t < 1.55:
        length = random.uniform(0.05, 0.14)
        f = random.choice((220, 330, 440, 660, 880, 1320))
        s.tone(t, length, lambda u, f=f: f * (1 if int(u * 40) % 2 else 1.5), 0.45, 'square')
        t += length + 0.02
    return s

def ufo():
    s = Sound(2.6)
    for f, g in ((700, 0.5), (1050, 0.25)):
        s.tone(0, 2.6, lambda t, f=f: f + 280 * math.sin(PI2 * (5 + 2 * t) * t) + 120 * t, g,
               attack=0.4, release=0.6)
    return s

def evil_laugh():
    s = Sound(2.4)
    for i in range(8):
        start = 0.05 + i * 0.24
        base = 270 - i * 17
        s.voice(start, 0.19 if i < 7 else 0.55, lambda t, b=base: b * (1.12 - 0.5 * t),
                [(750, 140, 1.0), (1200, 180, 0.8), (2600, 350, 0.3)], attack=0.03, release=0.07, breath=0.25)
    return s

def snoring():
    s = Sound(3.4)
    for start in (0.0, 1.7):
        s.voice(start, 0.9, lambda t: 85 + 25 * t + random.uniform(-12, 12),
                [(500, 200, 1.0), (1100, 300, 0.7)], attack=0.35, release=0.2, breath=0.8)
        s.tone(start + 1.0, 0.6, ramp(1500, 800, 0.6), 0.2, attack=0.2, release=0.2)
    return s

def train_whistle():
    s = Sound(2.4)
    for start, length in ((0.0, 0.55), (0.75, 1.6)):
        for f in (349, 440, 523, 659):
            s.tone(start, length, lambda t, f=f: f * (1 - 0.04 * math.exp(-t * 14)), 0.22, attack=0.06, release=0.2)
            s.tone(start, length, f * 2, 0.06, 'triangle', attack=0.06, release=0.2)
        s.noise(start, length, 0.12, low=3500, high=900, attack=0.06, release=0.2)
    return s


def gong():
    """partiels non harmoniques a longue resonance, les aigus s'eteignent les premiers"""
    s = Sound(2.2, 22050)
    partials = [(1, 1, 1.1), (1.48, 0.7, 1.4), (2.09, 0.6, 1.7), (2.56, 0.45, 2.2), (3.9, 0.3, 3.0), (5.4, 0.2, 4.0)]
    out = []
    for i in range(int(2.2 * s.rate)):
        t = i / s.rate
        v = sum(a * math.sin(PI2 * 110 * r * t + n) * math.exp(-t * d) for n, (r, a, d) in enumerate(partials))
        out.append(v * min(t / 0.008, 1) * (1 + 0.15 * math.sin(PI2 * 5 * t)))  # leger battement
    return s.add(0, out, 1.0)


SOUNDS = [
    ('a', 'Police siren', police), ('b', 'Ambulance', ambulance), ('c', 'Doorbell', doorbell),
    ('d', 'Phone ringing', phone), ('e', 'Notification', notification), ('f', 'Machine gun', machine_gun),
    ('g', 'Bomb', bomb), ('h', 'Gong', gong), ('i', 'Dog barking', dog), ('j', 'Cat meow', cat), ('k', 'Fart', fart),
    ('l', 'Laser', laser), ('m', 'Cow', cow), ('n', 'Knock knock', knock), ('o', 'Birds', birds),
    ('p', 'Sonar', sonar), ('q', 'Duck', duck), ('r', 'Alarm clock', alarm_clock),
    ('s', 'Sad trombone', sad_trombone), ('t', 'Applause', applause), ('u', 'Heartbeat', heartbeat),
    ('v', 'Car horn', car_horn), ('w', 'Bike bell', bike_bell), ('x', 'Boing', boing), ('y', 'Coin', coin),
    ('z', 'Mosquito', mosquito), ('0', 'Drum roll', drum_roll), ('1', 'Ba dum tss', rimshot),
    ('2', 'Wrong answer', wrong), ('3', 'Right answer', correct), ('4', 'Slide up', slide_up),
    ('5', 'Slide down', slide_down), ('6', 'Thunder', thunder), ('7', 'Broken glass', glass),
    ('8', 'Creaky door', creaky_door), ('9', 'Ghost', ghost),
    # Touches sans lettre ni chiffre : leur nom sert de prefixe
    ('space', 'Air horn', air_horn),
    ('left', 'Whoosh', whoosh), ('right', 'Zap', zap), ('del', 'Paper crumple', crumple),
    ('tab', 'Typewriter', typewriter), ('minus', 'Bubbles', bubble), ('plus', 'Magic', sparkle),
    ('lbracket', 'Cuckoo', cuckoo), ('rbracket', 'Wolf whistle', wolf_whistle),
    ('backslash', 'Water drops', water_drop), ('quote', 'Crickets', crickets), ('ctrl', 'Robot', robot),
    ('alt', 'UFO', ufo), ('opt', 'Evil laugh', evil_laugh), ('fn', 'Snoring', snoring),
    ('aa', 'Train whistle', train_whistle),
]

# Retouches de volume, en dB par rapport aux autres
LEVELS = {'Police siren': -7, 'Ambulance': -7, 'Alarm clock': -7, 'Laser': -4, 'Mosquito': -5,
          'Heartbeat': 3, 'Fart': 3, 'Boing': 3, 'Cow': 2}

for key, name, make in SOUNDS:
    make().save('%s - %s' % (key, name), LEVELS.get(name, 0))
print(len(SOUNDS), 'sounds')
