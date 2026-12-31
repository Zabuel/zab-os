"""Chaque phrase d'une langue arrive-t-elle à la bonne skill ? python tests/langue.py en es de"""
import importlib
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import harness as h  # noqa: E402

import lang  # noqa: E402


def seen(result):
    """La réponse et ce qu'elle fait, en une ligne où chercher."""
    if result is None:
        return None
    return ' | '.join(filter(None, [
        result.reply, result.timer and f'timer={result.timer}', result.order and f'order={result.order}',
        result.play and f'play={result.play}', result.think and f'think={result.think}',
        result.follow and 'follow']))


def load(code):
    """Les textes et les phrases d'une langue, la date figée."""
    for path in (Path(__file__).parent.parent / 'lang' / code).glob('*.py'):
        importlib.import_module(f'lang.{code}.{path.stem}')
    h.freeze()  # après les imports : la date du jour est la même pour tous les modules
    lang.use(code)
    return importlib.import_module(f'phrases_{code}')


def state(p, **extra):
    return h.state(calendar=h.skills.agenda.parse(p.CALENDAR), **extra)


def phrases(code, p):
    failures = total = 0
    for talk in p.CASES:
        h.reset()
        lang.use(code)
        for question, wanted, *extra in talk:
            total += 1
            try:
                got = seen(h.skills.handle(question, state(p, **(extra[0] if extra else {}))))
            except Exception as error:
                got = f'ERREUR {type(error).__name__}: {error}'
            if (got is not None if wanted is None else got is None or wanted not in got):
                failures += 1
                print(f'RATE {question!r} : attendu {wanted!r}, obtenu {got[:200] if got else got!r}')
    print(f'{code} : {total - failures} / {total} phrases')
    return failures


def others(code, p):
    """Le point final que met la transcription, chaque application par son nom, les exemples de l'écran."""
    failures = total = 0

    def check(question, wanted):
        nonlocal failures, total
        h.reset()
        lang.use(code)
        total += 1
        got = seen(h.skills.handle(question, state(p)))
        if (got is not None if wanted is None else got is None or wanted not in got):
            failures += 1
            print(f'RATE {question!r} : attendu {wanted!r}, obtenu {got[:200] if got else got!r}')

    for talk in p.CASES:
        if len(talk) == 1 and len(talk[0]) == 2 and talk[0][0][-1] not in '.?!':
            check(talk[0][0] + '.', talk[0][1])
    for name, _, answer in lang.of('applis').APPS:
        check(p.opening(answer) if hasattr(p, 'opening') else f'{p.OPEN} {answer}.', f'order=app={name}')
    for question in getattr(p, 'SCREEN', []):
        if question in p.SCREEN_MODEL:
            check(question, None)
        else:
            total += 1
            h.reset()
            lang.use(code)
            if h.skills.handle(question, state(p)) is None:
                failures += 1
                print(f'RATE écran {question!r} : aucune skill')
    print(f'{code} : {total - failures} / {total} avec point, applications, écran')
    return failures


def replies(code, p):
    """Les réponses acceptées sans redire « Pixel » (expects) et les mots soufflés à la transcription (hint)."""
    wrong = 0

    def check(name, got, wanted):
        nonlocal wrong
        if got != wanted:
            wrong += 1
            print(f'RATE {name} : attendu {wanted!r}, obtenu {got!r}')

    def fresh(question=None):
        h.reset()
        lang.use(code)
        if question:
            h.skills.handle(question, state(p))

    for start, hint, answers, other in (p.RPS, p.GUESS):
        fresh(start)
        check(f'hint {start}', h.skills.hint(), hint)
        for said in answers:
            check(f'expects {said}', h.skills.expects(said), True)
        check(f'expects {other}', h.skills.expects(other), False)
    fresh()
    h.skills.pomodoro.phase = 'waiting'
    for said in p.POMODORO[0]:
        check(f'expects pomodoro {said}', h.skills.expects(said), True)
    check(f'expects pomodoro {p.POMODORO[1]}', h.skills.expects(p.POMODORO[1]), False)
    fresh()
    start, moves, other = p.ADVENTURE
    check('début d aventure', h.skills.aventure.start(start), True)
    for said in moves:
        check(f'expects aventure {said}', h.skills.expects(said), True)
    check(f'expects aventure {other}', h.skills.expects(other), False)
    fresh()
    print(f'{code} : réponses sans « Pixel », {wrong} raté(s)')
    return wrong


def main():
    failures = 0
    for code in sys.argv[1:] or ['en', 'es', 'de', 'ja']:
        p = load(code)
        failures += phrases(code, p) + others(code, p) + replies(code, p)
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
