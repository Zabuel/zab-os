# Sons d'ambiance de Car Travel : calcules ici, puis lus sur la carte SD (/zab/car) par le Cardputer.
#   python tools/car_sounds.py      (numpy, scipy, soundfile)
import numpy as np
from scipy.signal import lfilter
r = 22050
g = np.random.default_rng(5)
t_ = lambda d: np.arange(int(d * r)) / r
noise = lambda n: g.uniform(-1, 1, n)
def lp(x, fc, n=1):
    k = 1 - np.exp(-2 * np.pi * fc / r)
    for _ in range(n): x = lfilter([k], [1, k - 1], x)
    return x
def reson(x, f, bw):
    p = np.exp(-np.pi * bw / r); c = 2 * p * np.cos(2 * np.pi * f / r)
    return lfilter([1 - p], [1, -c, p * p], x)
def tone(freq, partials):
    ph = 2 * np.pi * np.cumsum(freq) / r
    return sum(a * np.sin(k * ph) for k, a in enumerate(partials, 1))
def fade(x, a=0.01, b=0.01):
    e = np.ones(len(x)); na, nb = max(1, int(a * r)), max(1, int(b * r))
    e[:na] = np.linspace(0, 1, na); e[-nb:] *= np.linspace(1, 0, nb); return x * e
def passing(d, peak):
    """proximite (0 a 1) d'une source qui arrive puis s'eloigne, et son effet Doppler"""
    x = (t_(d) - peak) / (d / 5)
    return 1 / (1 + x * x), 1 - 0.035 * x / np.sqrt(1 + x * x)

def siren(notes, step, d=11.0):
    near, dop = passing(d, d * 0.55)
    f = np.array(notes)[(t_(d) / step).astype(int) % len(notes)]
    y = tone(lp(f.astype(float), 60) * dop, [1, 0.55, 0.35, 0.2, 0.1]) * (np.array(notes)[(t_(d)/step).astype(int) % len(notes)] > 0)
    return fade(y * (0.15 + 0.85 * near), 0.8, 1.2)
pompiers = lambda: siren([435, 488], 0.55)
police = lambda: siren([435, 580], 0.55)
samu = lambda: siren([420, 516, 420, 0], 0.36)

def travaux(d=9.0):
    n = int(d * r); y = np.zeros(n)
    hit = fade(noise(int(0.022 * r)), 0.001, 0.02)
    for start, length in ((0.3, 1.6), (2.3, 1.1)):
        at = start
        while at < start + length:
            i = int(at * r); y[i:i + len(hit)] += hit * g.uniform(0.7, 1.0); at += 1 / g.uniform(19, 22)
    y = reson(y, 140, 90) * 2 + reson(y, 700, 350) * 4 + reson(y, 1700, 700) * 3 + y * 0.2
    beep = tone(np.full(n, 1150.0), [1]) * lp(((t_(d) % 0.8) < 0.4).astype(float), 200) * ((t_(d) > 3.8) & (t_(d) < 8.6))  # camion qui recule
    y += beep * 0.4 * np.abs(y).max() / 3
    return fade(y, 0.2, 0.5)

def reverb(x, wet=0.35, tail=0.0, decay=0.8):
    y = np.concatenate([x, np.zeros(int(tail * r))]); w = np.zeros(len(y))
    for ms in (29.7, 37.1, 41.1, 43.7):                          # quatre peignes, deux passe-tout
        n = int(ms * r / 1000); a = np.zeros(n + 1); a[0] = 1; a[n] = -10 ** (-3 * ms / 1000 / decay)
        w += lfilter([1], a, y) / 4
    for ms in (5.0, 1.7):
        n = int(ms * r / 1000); b = np.zeros(n + 1); a = np.zeros(n + 1); b[0], b[n], a[0], a[n] = -0.7, 1, 1, -0.7
        w = lfilter(b, a, w)
    return y * (1 - wet) + w * wet * 1.6

VOWELS = [(730, 1090), (270, 2290), (390, 1990), (570, 840), (440, 1020), (300, 870), (530, 1840)]
def syllable(length, f_from, f_to, v_from, v_to):
    n = int(length * r); f0 = np.linspace(f_from, f_to, n) * (1 + 0.012 * lp(noise(n), 25) * 6)
    ph = np.cumsum(f0) / r % 1
    src = np.where(ph < 0.6, 0.5 - 0.5 * np.cos(2 * np.pi * ph / 0.6), 0.0)    # souffle de glotte arrondi
    src = np.diff(src, prepend=0) * 14 + noise(n) * 0.04
    y = np.zeros(n); step = n // 3 + 1
    for k in range(3):                                           # la bouche passe d'une voyelle a l'autre
        i, j = k * step, min(n, (k + 1) * step)
        f1, f2 = [a + (b - a) * k / 2 for a, b in zip(v_from, v_to)]
        seg = src[max(0, i - 300):j]
        y[i:j] = (reson(seg, f1, 90) + 0.5 * reson(seg, f2, 130) + 0.15 * reson(seg, 2600, 250))[-(j - i):]
    e = np.minimum(1, np.minimum(np.arange(n) / (0.025 * r), np.arange(n)[::-1] / (0.05 * r)))
    return y * e
def phrase(base, question):
    out = [np.zeros(1)]; count = int(g.integers(4, 11)); v = VOWELS[g.integers(7)]; f = base * 1.15
    for k in range(count):
        nxt = VOWELS[g.integers(7)]
        target = base * (1.15 - 0.3 * k / count) * g.uniform(0.9, 1.12)
        if question and k >= count - 2: target = base * (1.1 + 0.25 * (k - count + 3))
        if g.random() < 0.6:                                     # consonne : silence puis petit bruit
            out.append(np.zeros(int(g.uniform(0.015, 0.05) * r)))
            out.append(fade(lp(noise(int(0.02 * r)), g.choice([900, 2500, 5000])), 0.002, 0.012) * g.uniform(0.02, 0.09))
        length = g.uniform(0.09, 0.2) * (1.8 if k == count - 1 else 1)
        out.append(syllable(length, f, target, v, nxt) * g.uniform(0.55, 1.0))
        f, v = target, nxt
    return np.concatenate(out)
def passants(d=9.0):
    n = int(d * r); y = np.zeros(n)
    at, who = 0.4, 0
    while at < d - 1.2:                                          # ils se repondent
        p = phrase((112, 195)[who], g.random() < 0.25)
        i = int(at * r); m = min(len(p), n - i); y[i:i + m] += p[:m] * (1.0, 0.8)[who]
        at += len(p) / r + g.uniform(-0.1, 0.45); who = 1 - who
        if g.random() < 0.18:                                    # un petit rire
            for k in range(int(g.integers(3, 6))):
                i = int(at * r); p = syllable(0.09, 260 - 12 * k, 230 - 12 * k, VOWELS[0], VOWELS[0]) * (0.8 - 0.1 * k)
                m = max(0, min(len(p), n - i)); y[i:i + m] += p[:m]; at += 0.15
    y = lp(y, 1500, 2)
    y /= np.sqrt(np.mean(y ** 2))
    at = 0.2
    while at < d - 0.3:                                          # leurs pas
        i = int(at * r); k = int(0.06 * r)
        step = reson(noise(k) * np.exp(-t_(0.06)[:k] * 90), g.uniform(900, 1400), 500)
        y[i:i + k] += step / np.abs(step).max() * g.uniform(1.2, 2.0); at += g.uniform(0.24, 0.31)
    near, _ = passing(d, d / 2)
    return fade(reverb(y, 0.3, 0.0, 0.5) * (0.35 + 0.65 * near), 0.6, 1.0)

def klaxon(d=2.0):
    y = tone(np.full(int(d * r), 415.0), [1, .6, .45, .3]) + tone(np.full(int(d * r), 522.0), [1, .6, .45, .3])
    gate = ((t_(d) > 0.2) & (t_(d) < 0.45)) | ((t_(d) > 0.6) & (t_(d) < 1.35))
    return y * lp(gate.astype(float), 40)
def scooter(d=4.0):
    x = (t_(d) - 1.8) / 0.55
    near = 1 / (1 + (x * np.where(x < 0, 1.0, 0.75)) ** 2)
    dop = 1 - 0.07 * x / np.sqrt(1 + x * x)
    ph = np.cumsum(96.0 * dop) / r % 1
    y = (ph < 0.18) * 1.0 - 0.18 + noise(len(ph)) * 0.18 * (ph < 0.4)
    return fade(lp(y, 700) * (1 - near) * near + lp(y, 2400) * near ** 1.5, 0.3, 0.5)
def bell(f, d, decay, partials=((0.5, .5), (1, 1), (1.19, .6), (1.5, .45), (2, .6), (2.51, .3), (3.0, .2))):
    t = t_(d)
    return sum(a * np.sin(2 * np.pi * f * k * t) * np.exp(-t * decay * (0.6 + k * 0.4)) for k, a in partials)
def stamp(total, events):
    y = np.zeros(int(total * r))
    for at, s in events:
        i = int(at * r); m = min(len(s), len(y) - i); y[i:i + m] += s[:m]
    return y
def eglise(d=9.0): return fade(reverb(stamp(d, [(0.2 + 2.1 * i, bell(330, 4.0, 0.9)) for i in range(4)]), 0.45, 2.0, 2.8), 0.01, 1.5)
def tram(d=4.0):
    ding = bell(1180, 0.9, 5.5, ((1, 1), (1.51, .6), (2.0, .35), (2.76, .2)))
    return stamp(d, [(0.3, ding), (0.75, ding), (2.2, ding), (2.65, ding)])
def chirp(f0, f1, d):
    return tone(np.linspace(f0, f1, int(d * r)), [1, .15]) * np.hanning(int(d * r))
def oiseaux(d=9.0):
    ev = []
    for _ in range(11):                                           # quelques phrases de deux ou trois oiseaux
        at = g.uniform(0.2, d - 1.2); base = g.choice([2300, 3100, 3900]); level = g.uniform(0.4, 1.0)
        for i in range(g.integers(3, 8)):
            ev.append((at, chirp(base * g.uniform(0.9, 1.15), base * g.uniform(1.0, 1.5), g.uniform(0.04, 0.09)) * level)); at += g.uniform(0.08, 0.15)
    return stamp(d, ev)
def vaches(d=9.0):
    ev = []
    for at, base, level, count in ((0.4, 520, 1.0, 2), (2.6, 640, 0.6, 1), (4.3, 455, 0.45, 2), (7.0, 520, 0.8, 1)):
        for k in range(count):
            ev.append((at + 0.42 * k + g.uniform(0, 0.08), bell(base, 0.9, 5.0, ((1, 1), (1.47, .8), (2.09, .5), (2.56, .3))) * level * (1.0 - 0.3 * k)))
    return fade(stamp(d, ev), 0.3, 0.8)
def tracteur(d=10.0):
    near, dop = passing(d, 5.0)
    ph = np.cumsum(27 * dop) / r % 1
    pulse = np.exp(-ph * 14)
    y = reson(pulse * (1 + 0.6 * noise(len(ph))), 190, 90) + reson(pulse * noise(len(ph)), 900, 600) * 7 + reson(pulse, 480, 160) * 4 + reson(pulse * noise(len(ph)), 2100, 800) * 3
    return fade(y * (0.35 + 0.65 * near), 0.8, 1.2)

# nom affiche, fonction, niveau efficace vise, filtre des parois
SOUNDS = {
    'Pompiers': (pompiers, 0.060, 1700), 'Ambulance (SAMU)': (samu, 0.060, 1700), 'Police': (police, 0.060, 1700),
    'Travaux': (travaux, 0.085, 3000), 'Passants': (passants, 0.075, 1500), 'Klaxon': (klaxon, 0.055, 1600),
    'Scooter': (scooter, 0.065, 1700), "Cloches d'eglise": (eglise, 0.040, 1800),
    'Sonnette de tramway': (tram, 0.035, 2200), 'Oiseaux': (oiseaux, 0.013, 5000), 'Cloches de vaches': (vaches, 0.065, 3000),
    'Tracteur': (tracteur, 0.220, 2600),
}
def make(name):
    fn, level, cut = SOUNDS[name]
    y = lp(fn(), cut, 2)
    loud = y[np.abs(y) > np.abs(y).max() * 0.05]
    y *= level / np.sqrt(np.mean(loud ** 2))
    return np.clip(y, -0.65, 0.65)

# L'ordre des appels fixe les tirages au hasard : c'est celui des exemples valides a l'ecoute
FILES = (('Passants', 'passers'), ('Scooter', 'scooter'), ('Travaux', 'works'), ('Pompiers', 'firemen'), ('Klaxon', 'horn'),
         ("Cloches d'eglise", 'bells'), ('Oiseaux', 'birds'), ('Cloches de vaches', 'cowbells'), ('Tracteur', 'tractor'),
         (None, None), ('Ambulance (SAMU)', 'ambulance'), ('Police', 'police'), ('Sonnette de tramway', 'tram'))

if __name__ == '__main__':
    import os, soundfile as sf
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sdcard', 'zab', 'car')
    os.makedirs(out, exist_ok=True)
    for name, file in FILES:
        if name is None:
            make("Cloches d'eglise")
            continue
        y = make(name)
        sf.write(os.path.join(out, file + '.wav'), y, r, subtype='PCM_16')
        print(f'{file:10s} {len(y) / r:5.1f} s')
