"""Vérifie que les réponses françaises n'ont pas changé.
  python tests/snapshot_fr.py save     enregistre la référence (tests/reference_fr.json)
  python tests/snapshot_fr.py          compare avec la référence"""
import json
import random
import sys

import harness as h
import phrases_fr as p

try:
    import lang
    lang.use('fr')
except ImportError:  # avant les fichiers de langue
    pass
h.freeze()
sys.stdout.reconfigure(encoding='utf-8')


def turn(question, extra={}):
    random.seed(1)
    h.CALLS.clear()
    h.freeze()
    result = h.skills.handle(question, h.state(**extra))
    return {'q': question, 'result': h.shown(result), 'calls': list(h.CALLS)}


def run():
    found = []
    for question in p.ALONE:
        h.reset()
        found.append(turn(question))
    h.reset()
    found.append(turn('Combien de temps reste-t-il ?', {'timer': 125}))
    found.append(turn('Annule le minuteur', {'timer': 125}))
    found.append(turn('Ajoute du lait à la liste', {'courses': None}))
    found.append(turn('Mon planning', {'calendar': None}))
    for talk in p.TALKS:
        h.reset()
        for question in talk:
            found.append(turn(question))
            found[-1]['expects'] = h.skills.expects(question)
            found[-1]['hint'] = h.skills.hint()
            h.clock[0] += 5
    h.reset()
    for request in p.SAY:
        random.seed(1)
        found.append({'say': request, 'text': h.skills.say(request)})
    for request in p.OPTIONS:
        found.append({'options': request, 'text': h.skills.voix.options(request)})
    # ce qui est dit sans qu'on demande : rappels et pomodoro
    h.reset()
    turn('Lance un pomodoro')
    turn('Rappelle-moi à 10 h 30 de boire')
    for step in (26 * 60, 6 * 60, 70, 70, 70, 70, 70):
        h.clock[0] += step
        random.seed(1)
        said = h.skills.due()
        found.append({'due': step, 'result': h.shown(said)})
    return json.loads(json.dumps(found, ensure_ascii=False, default=str).replace(str(h.ROOT).replace('\\', '\\\\'), '.'))


if __name__ == '__main__':
    path = h.ROOT / 'tests' / 'reference_fr.json'
    now = run()
    if 'save' in sys.argv:
        path.write_text(json.dumps(now, ensure_ascii=False, indent=0), encoding='utf-8')
        print(len(now), 'réponses enregistrées')
    else:
        before = json.loads(path.read_text(encoding='utf-8'))
        differences = [(a, b) for a, b in zip(before, now) if a != b]
        for a, b in differences[:12]:
            print('AVANT', json.dumps(a, ensure_ascii=False)[:300], '\nAPRES', json.dumps(b, ensure_ascii=False)[:300])
        print(f'{len(before)} / {len(now)} réponses, {len(differences)} différences')
        sys.exit(1 if differences or len(before) != len(now) else 0)
