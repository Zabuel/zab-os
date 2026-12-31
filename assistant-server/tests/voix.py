"""Piper dit les phrases d'une langue, Whisper les écrit, la skill répond-elle ? python tests/voix.py en
Charge Whisper et les voix, pas Ollama. Ne touche pas à state.json."""
import io
import sys
import threading
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import harness as h  # noqa: E402

import lang  # noqa: E402
import langue  # noqa: E402
import server  # noqa: E402

def pcm(sound):
    return server.to_pcm16k(sound)


def main():
    code = sys.argv[1] if len(sys.argv) > 1 else 'en'
    p = langue.load(code)
    pixel = server.Assistant.__new__(server.Assistant)
    pixel.ear = server.WhisperModel(str(server.ROOT / 'models' / 'whisper'), device=server.CONFIG['device'],
                                    compute_type='int8_float16' if server.CONFIG['device'] == 'cuda' else 'int8')
    pixel.voices, pixel.lock = {}, threading.Lock()
    wanted = {q: w for talk in p.CASES for q, w, *_ in talk}
    failures = 0
    for question in p.SAID:
        h.reset()
        lang.use(code)
        heard = pixel.listen(pcm(pixel.speak(f'{p.HEY} {getattr(p, "NAME", "Pixel")}, {question}')), getattr(p, 'NAME', 'Pixel'))
        order = server.after_wake(heard)
        got = langue.seen(h.skills.handle(order, langue.state(p))) if order else None
        expected = wanted.get(question)
        good = order is not None and (expected is None or got is not None and expected in got)
        failures += not good
        if not good:
            print(f'RATE {question!r} : entendu {heard!r}, attendu {expected!r}, obtenu {got[:100] if got else got!r}')
    print(f'{len(p.SAID) - failures} / {len(p.SAID)} phrases dites puis comprises')
    # Les réponses d'un seul mot, pendant une partie (sans « Pixel »)
    for game, answers in (('chifoumi', p.RPS[2]), ('nombre', p.GUESS[2])):
        for answer in answers:
            h.reset()
            lang.use(code)
            h.skills.jeux.keep(game)
            heard = pixel.listen(pcm(pixel.speak(answer)), h.skills.hint())
            if not h.skills.expects(heard):
                failures += 1
                print(f'RATE réponse {answer!r} : entendu {heard!r}')
    # Respiration : un mot par seconde
    lang.use(code)
    long = {}
    for word in lang.of('respiration').BEATS:
        with wave.open(io.BytesIO(pixel.paced_sound([(0, word)]))) as wav:
            seconds = wav.getnframes() / wav.getframerate()
        if seconds > 1:
            long[word] = round(seconds, 2)
    print('mots de respiration de plus d une seconde :', long or 'aucun')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
