# Compile zab-os avec les seules applications choisies. Sert a la main, a Zab-OS Installer et au MCP.
#   python tools/zab_builder.py list [--json]
#   python tools/zab_builder.py build --apps "Dice,Weather" | --profile choix.json | --all  [--install]
# Les noms sont ceux du menu. "--install" envoie au Cardputer (jamais M5Launcher) par la skill zab-deploy
import argparse, ast, json, os, re, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAIN = ROOT / 'firmware' / 'src' / 'main.cpp'
FLAGS = ROOT / 'firmware' / 'src' / 'appflags.h'
SELECTION = ROOT / 'firmware' / 'src' / 'selection.h'
BINARY = ROOT / 'firmware' / '.pio' / 'build' / 'cardputer' / 'firmware.bin'
DEPLOY = ROOT / '.claude' / 'skills' / 'zab-deploy' / 'scripts' / 'zab.py'
PARTITION = 0x2E0000  # la partition zabos du Cardputer ADV


def catalogue():
    """Les applications, lues dans le menu de main.cpp : la seule liste a tenir a jour."""
    source = MAIN.read_text(encoding='utf-8')
    arrays = {m[1]: m[2] for m in re.finditer(r'^Node (\w+)\[\] = \{\n(.*?)^\};', source, re.M | re.S)}
    extra = json.loads((ROOT / 'catalog' / 'extra.json').read_text(encoding='utf-8'))
    tree = ast.parse((ROOT / 'assistant-server' / 'lang' / 'fr' / 'fiches.py').read_text(encoding='utf-8'))
    described = {}
    for node in ast.walk(tree):
        if isinstance(node, ast.Dict):
            for k, v in zip(node.keys, node.values):
                if isinstance(k, ast.Constant) and isinstance(v, ast.Constant):
                    described[k.value] = v.value
    french = {}
    for table in (ROOT / 'firmware' / 'i18n').glob('*.txt'):
        for line in table.read_text(encoding='utf-8').splitlines():
            parts = line.split('|')
            if len(parts) == 5:
                french.setdefault(parts[0], parts[1])
    apps = []

    def walk(name, path):
        for line in arrays[name].splitlines():
            folder = re.match(r'\s*folder\("([^"]+)", \w+, (\w+)\)', line)
            if folder:
                walk(folder[2], path + [french.get(folder[1], folder[1])])
                continue
            found = re.match(r'\s*(app|online)\("([^"]+)", \w+, (.*)\),\s*$', line)
            if not found:
                continue
            title = found[2]
            flag = re.match(r'ONLY\((\w+),', found[3])
            apps.append({
                'name': title, 'title': french.get(title, title), 'folder': ' > '.join(path),
                'flag': flag[1] if flag else None, 'wifi': found[1] == 'online',
                'description': described.get(title, ''),
                'required': title in extra['required'], 'recommended': title in extra['recommended'],
                'needs': [k for k, names in extra['needs'].items() if title in names],
                'links': extra['links'].get(title, []),
            })

    walk('TOP', [])
    return apps


def select(apps, names):
    """La selection complete : les noms demandes, les obligatoires et ceux qu'ils entrainent."""
    known = {a['name']: a for a in apps}
    # les anciens packs peuvent citer des applications fondues dans une autre
    renamed = json.loads((ROOT / 'catalog' / 'extra.json').read_text(encoding='utf-8'))['renamed']
    names = [renamed.get(n, n) for n in names]
    wrong = [n for n in names if n not in known]
    if wrong:
        sys.exit('Applications inconnues : ' + ', '.join(wrong))
    chosen = set(names) | {a['name'] for a in apps if a['required']}
    for name in list(chosen):
        chosen.update(known[name]['links'])
    return chosen


def build(chosen, apps, install=False, usb_only=False):
    """Une compilation a la fois : l'installeur et le MCP ecrivent le meme selection.h."""
    lock = ROOT / 'firmware' / 'src' / 'selection.lock'
    try:
        if time.time() - lock.stat().st_mtime > 1800:
            lock.unlink()  # reste d'une compilation interrompue
    except FileNotFoundError:
        pass
    try:
        lock.touch(exist_ok=False)
    except FileExistsError:
        sys.exit('Une compilation est deja en cours (%s).' % lock)
    try:
        return compile_selection(chosen, apps, install, usb_only)
    finally:
        lock.unlink(missing_ok=True)


def compile_selection(chosen, apps, install, usb_only):
    flags = set(re.findall(r'^#ifndef HAS_(\w+)', FLAGS.read_text(encoding='utf-8'), re.M))
    missing = flags - {a['flag'] for a in apps}
    if missing:
        sys.exit('Applications de appflags.h absentes du menu lu : ' + ', '.join(sorted(missing)))
    lines = ['// Ecrit par tools/zab_builder.py, efface apres la compilation']
    lines += ['#define HAS_%s %d' % (a['flag'], a['name'] in chosen) for a in apps if a['flag']]
    lines.append('#define ZAB_USB_ONLY %d' % usb_only)
    SELECTION.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    try:
        if install:
            command = [sys.executable, str(DEPLOY), 'deploy']
        else:
            pio = Path.home() / '.platformio' / 'penv' / ('Scripts/pio.exe' if os.name == 'nt' else 'bin/pio')
            command = [str(pio), 'run', '-d', str(ROOT / 'firmware')]
        done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, errors='replace', stdin=subprocess.DEVNULL,
                              env=dict(os.environ, PYTHONUTF8='1', MSYS_NO_PATHCONV='1'))
        output = done.stdout + done.stderr
        card = None
        # Juste apres le redemarrage, la copie de zab-os.bin sur la carte echoue souvent : zab-os est
        # alors bien installe, seule la copie est a refaire
        if install and 'installe et demarre' in output and done.returncode:
            for _ in range(2):
                time.sleep(8)
                copy = subprocess.run(
                    [sys.executable, str(DEPLOY), 'sd', 'put', 'zab-os.bin', '/_favFirmware/Zabuel/zab-os.bin'],
                    cwd=ROOT, capture_output=True, text=True, errors='replace',
                    env=dict(os.environ, PYTHONUTF8='1', MSYS_NO_PATHCONV='1'))
                card = not copy.returncode
                if card:
                    break
            done.returncode = 0
        if done.returncode:
            errors = [l for l in output.splitlines() if 'error' in l.lower()]
            return {'ok': False, 'errors': errors[:20] or output.splitlines()[-20:]}
        size = BINARY.stat().st_size
        result = {'ok': True, 'apps': len(chosen), 'size': size, 'partition': PARTITION,
                  'fits': size <= PARTITION}
        if install:
            result['install'] = [l for l in output.splitlines() if re.match(r'(installe|ERREUR|zab-os)', l)]
            if card is not None:
                result['card'] = card  # la copie de secours sur la carte a-t-elle reussi ?
        return result
    finally:
        SELECTION.unlink(missing_ok=True)  # une compilation ordinaire redonne tout


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('list').add_argument('--json', action='store_true')
    maker = commands.add_parser('build')
    what = maker.add_mutually_exclusive_group(required=True)
    what.add_argument('--apps', help='noms du menu, separes par des virgules')
    what.add_argument('--profile', help='fichier JSON : {"apps": [...]}')
    what.add_argument('--all', action='store_true')
    maker.add_argument('--install', action='store_true')
    maker.add_argument('--usb-only', action='store_true', help='clavier, souris, manette, raccourcis sans Bluetooth')
    args = parser.parse_args()
    apps = catalogue()
    if args.command == 'list':
        if args.json:
            print(json.dumps(apps, ensure_ascii=False, indent=1))
        else:
            for a in apps:
                print('%-18s %s' % (a['name'], a['folder']))
            print(len(apps), 'applications')
        return
    usb_only = args.usb_only
    if args.all:
        names = [a['name'] for a in apps]
    elif args.profile:
        profile = json.loads(Path(args.profile).read_text(encoding='utf-8-sig'))
        names = profile['apps']
        usb_only = usb_only or bool(profile.get('usb_only'))
    else:
        names = [n.strip() for n in args.apps.split(',') if n.strip()]
    result = build(select(apps, names), apps, args.install, usb_only)
    print(json.dumps(result, ensure_ascii=False))
    sys.exit(0 if result['ok'] and result.get('fits', False) else 1)


if __name__ == '__main__':
    main()
