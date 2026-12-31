"""Installe tout ce qu'il faut au serveur de l'assistant. Rejouable : ce qui est déjà là est gardé.

Lancer install.bat (qui installe Python au besoin), ou :
  python setup.py                       installe, en proposant chaque langue absente (o/n)
  python setup.py --defaults            installe sans rien demander
  python setup.py --check               dit seulement ce qui est prêt, sans rien changer
  python setup.py --langues anglais,japonais   ajoute des langues à l'interprète
  python setup.py --questions           pour choisir les réglages
  --carte E           lettre de la carte SD (sinon elle est cherchée)
  --sans-parefeu, --sans-raccourci, --sans-carte
"""
import argparse
import ctypes
import json
import os
import secrets
import shutil
import socket
import string
import subprocess
import sys
import time
import urllib.parse
import urllib.request
from pathlib import Path

import settings

ROOT = settings.ROOT
VENV = ROOT / '.venv' / ('Scripts/python.exe' if os.name == 'nt' else 'bin/python')
WINDOWS = os.name == 'nt'
PORT = 8737
RULE = 'Assistant Cardputer'
VOICES = 'https://huggingface.co/rhasspy/piper-voices/resolve/main/'
# Langues de l'interprète et leur voix (le chinois demande des bibliothèques en plus, il n'y est pas)
LANGUAGES = {'anglais': 'en_US-lessac-medium', 'espagnol': 'es_ES-davefx-medium', 'allemand': 'de_DE-thorsten-medium',
             'italien': 'it_IT-paola-medium', 'portugais': 'pt_BR-faber-medium', 'néerlandais': 'nl_NL-alex-medium',
             'japonais': 'ja_JP-kokoro-medium'}
SPOKEN = {'espagnol', 'allemand', 'japonais'}  # en plus de l'anglais et du français, l'assistant les parle
REPORT = []  # (état, élément, détail, indispensable)


def report(ok, name, detail='', essential=True):
    REPORT.append((ok, name, detail, essential))
    print(f"  [{'ok' if ok else 'MANQUE'}] {name}" + (f' : {detail}' if detail else ''), flush=True)
    return ok


def run(*command, **options):
    subprocess.run([str(part) for part in command], check=True, **options)


def output(*command, timeout=600):
    """(réussi, texte) sans rien afficher."""
    try:
        done = subprocess.run([str(part) for part in command], capture_output=True, text=True, encoding='utf-8',
                              errors='replace', timeout=timeout)
    except (OSError, subprocess.TimeoutExpired) as error:
        return False, str(error)
    return done.returncode == 0, (done.stdout + done.stderr).strip()


def listening(port):
    with socket.socket() as probe:
        probe.settimeout(1)
        return probe.connect_ex(('127.0.0.1', port)) == 0


def nvidia():
    program = shutil.which('nvidia-smi')
    return bool(program) and output(program, '-L', timeout=30)[0]


# ------------------------------------------------------------ Réglages

def offer(languages, ask=input):
    """Propose chaque langue absente, une par une ; Entrée vaut non."""
    absent = [name for name in LANGUAGES if name != 'anglais' and name not in languages]  # l'anglais est toujours installé
    if absent:
        print('  Langues en plus (une voix de 60 Mo ou plus chacune) :')
    for name in absent:
        use = 'assistant et interprète' if name in SPOKEN else 'interprète seulement'
        try:
            answer = ask(f'  Installer {name} ({use}) ? (o/n) [n] : ')
        except EOFError:  # personne pour répondre
            return
        if answer.strip().lower().startswith(('o', 'y')):
            languages.append(name)


def configure(args):
    print('\n== Réglages ==')
    saved = json.loads(settings.FILE.read_text(encoding='utf-8')) if settings.FILE.exists() else {}
    config = {**settings.DEFAULTS, 'languages': [], **saved}
    chosen = saved.get('device') if saved.get('device') in ('cuda', 'cpu') else None
    config['device'] = chosen or ('cuda' if nvidia() else 'cpu')
    if args.questions:
        for key, question in (('model', 'Modèle Ollama'), ('device', 'Calcul : cuda (carte NVIDIA) ou cpu'),
                              ('whisper', 'Modèle de reconnaissance vocale'), ('voice', 'Voix Piper'),
                              ('pitch', 'Hauteur de la voix (1 = normale)'), ('city', 'Ville pour la météo'),
                              ('web', 'Recherche sur internet (o/n)')):
            default = config[key]
            answer = input(f'{question} [{default}] : ').strip()
            if answer:
                config[key] = (answer.lower().startswith(('o', 'y')) if isinstance(default, bool)
                               else float(answer.replace(',', '.')) if isinstance(default, float) else answer)
                if key == 'device':
                    chosen = config[key]
    wanted = [name.strip().lower() for name in (args.langues or '').split(',') if name.strip()]
    if 'toutes' in wanted:
        wanted = list(LANGUAGES)
    for name in wanted:
        if name not in LANGUAGES:
            report(False, f'langue {name}', 'inconnue ; choix : ' + ', '.join(LANGUAGES), False)
        elif name not in config['languages']:
            config['languages'].append(name)
    # Les voix déjà présentes comptent, même installées à la main
    for name, voice in LANGUAGES.items():
        if (ROOT / 'models' / 'piper' / f'{voice}.onnx').exists() and name not in config['languages']:
            config['languages'].append(name)
    # Rien n'est demandé si les langues sont déjà dites (--langues) ou s'il n'y a personne devant l'écran
    if not (args.check or args.defaults or args.langues) and sys.stdin and sys.stdin.isatty():
        offer(config['languages'])
    if not args.check:
        kept = {**config, 'device': chosen or 'auto'}  # « auto » : revu à chaque installation
        settings.FILE.write_text(json.dumps(kept, indent=2, ensure_ascii=False), encoding='utf-8')
    print(f"  modèle {config['model']}, calcul {config['device']}, "
          f"interprète : {', '.join(config['languages']) or 'aucune langue (relancer pour en ajouter)'}")
    return config


# ------------------------------------------------------------ Bibliothèques Python

def venv_works():
    return VENV.exists() and output(VENV, '-c', 'import sys')[0]


def satisfied(files):
    """Les versions demandées sont-elles déjà installées ? (sans réseau)"""
    code = ('import sys\nfrom importlib.metadata import version\n'
            'for path in sys.argv[1:]:\n'
            '    for line in open(path, encoding="utf-8"):\n'
            '        name, _, wanted = line.split("#")[0].strip().partition("==")\n'
            '        if name and wanted and version(name) != wanted: sys.exit(1)\n'
            '        if name: version(name)\n')
    return output(VENV, '-c', code, *files)[0]


def libraries(config, check):
    print('\n== Bibliothèques Python (assistant, internet, voix) ==')
    files = [ROOT / 'requirements.txt']
    if config['device'] == 'cuda':
        files.append(ROOT / 'requirements-cuda.txt')
    if 'japonais' in config['languages']:
        files.append(ROOT / 'requirements-ja.txt')
    if venv_works() and satisfied(files):
        return report(True, 'bibliothèques', 'déjà installées')
    if check:
        return report(False, 'bibliothèques', 'à installer')
    if listening(PORT):
        return report(False, 'bibliothèques', 'le serveur tourne : ferme sa fenêtre puis relance')
    if not venv_works():
        run(sys.executable, '-m', 'venv', '--clear', ROOT / '.venv')
    options = []
    for path in files:
        options += ['-r', path]
    run(VENV, '-m', 'pip', 'install', '--disable-pip-version-check', *options)
    return report(satisfied(files), 'bibliothèques', 'installées')


# ------------------------------------------------------------ Voix

def fetch(url, target, size=None):
    """Télécharge sous un nom provisoire, en reprenant un début déjà reçu."""
    part = target.with_name(target.name + '.part')
    have = part.stat().st_size if part.exists() else 0
    if size is None or have != size:
        headers = {'User-Agent': 'zab-os-setup'}
        if have and size and have < size:
            headers['Range'] = f'bytes={have}-'
        with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=60) as answer:
            with open(part, 'ab' if answer.status == 206 else 'wb') as file:
                shutil.copyfileobj(answer, file, 1 << 20)
    if size is not None and part.stat().st_size != size:
        raise OSError(f'{target.name} incomplet : relance pour reprendre')
    os.replace(part, target)


def voice_loads(path):
    return path.exists() and output(VENV, '-c', 'import sys; from piper import PiperVoice; PiperVoice.load(sys.argv[1])',
                                    path)[0]


def voices(config, check):
    print('\n== Voix ==')
    folder = ROOT / 'models' / 'piper'
    wanted = [(config['voice'], 'voix française', True)]
    # zab-os est en anglais par défaut : l'assistant a besoin de cette voix, sinon il répond en français
    wanted.append((LANGUAGES['anglais'], 'voix anglaise', False))
    wanted += [(LANGUAGES[name], f'voix {name}', False) for name in config['languages']
               if name in LANGUAGES and name != 'anglais']
    try:
        request = urllib.request.Request(VOICES + 'voices.json', headers={'User-Agent': 'zab-os-setup'})
        with urllib.request.urlopen(request, timeout=30) as answer:
            catalog = json.load(answer)
    except (OSError, ValueError):
        catalog = None  # sans réseau : une voix qui se charge suffit
    for voice, label, essential in wanted:
        try:
            files = {path: info['size_bytes'] for path, info in (catalog or {}).get(voice, {}).get('files', {}).items()
                     if path.endswith(('.onnx', '.onnx.json'))}
            bad = [(path, size) for path, size in files.items()
                   if not (folder / Path(path).name).exists() or (folder / Path(path).name).stat().st_size != size]
            if files and not bad or not files and voice_loads(folder / f'{voice}.onnx'):
                report(True, label, voice, essential)
            elif check or not files:
                report(False, label, f'{voice} à télécharger' if files else f'{voice} absente et catalogue injoignable',
                       essential)
            else:
                folder.mkdir(parents=True, exist_ok=True)
                for path, size in bad:
                    print(f'  téléchargement de {Path(path).name} ({size / 1e6:.0f} Mo)...', flush=True)
                    fetch(VOICES + urllib.parse.quote(path), folder / Path(path).name, size)
                report(True, label, f'{voice} téléchargée', essential)
        except OSError as error:
            report(False, label, str(error), essential)


# ------------------------------------------------------------ Reconnaissance vocale

def hears(device):
    """Charge le modèle et écoute une seconde : une bibliothèque NVIDIA absente ne se voit qu'alors."""
    code = ('import sys; sys.path.insert(0, sys.argv[1]); import server, numpy as np\n'
            'model = server.WhisperModel(str(server.ROOT / "models" / "whisper"), device=sys.argv[2], '
            'compute_type="int8_float16" if sys.argv[2] == "cuda" else "int8")\n'
            'list(model.transcribe(np.zeros(16000, dtype=np.float32), language="fr")[0])')
    ok, text = output(VENV, '-c', code, ROOT, device)
    if not ok:
        print(f"  essai sur {device} : {(text.splitlines() or ['sans message'])[-1]}")
    return ok


def recognition(config, check):
    print('\n== Reconnaissance vocale ==')
    folder = ROOT / 'models' / 'whisper'
    marker = folder / 'name.txt'
    same = not marker.exists() or marker.read_text(encoding='utf-8').strip() == config['whisper']
    present = (folder / 'model.bin').exists() and same
    order = list(dict.fromkeys([config['device'], 'cpu']))
    usable = next((d for d in order if hears(d)), None) if present else None
    if not usable:
        if check:
            return report(False, 'reconnaissance vocale', 'le modèle ne se charge pas' if present else
                          f"{config['whisper']} à télécharger")
        print('  téléchargement ou vérification (environ 1,6 Go pour large-v3-turbo)...', flush=True)
        if not same:  # un autre modèle a été demandé
            (folder / 'model.bin').unlink(missing_ok=True)
        run(VENV, '-c', 'import sys; from faster_whisper import download_model; '
            'download_model(sys.argv[1], output_dir=sys.argv[2])', config['whisper'], folder)
        usable = next((d for d in order if hears(d)), None)
        if not usable:
            return report(False, 'reconnaissance vocale',
                          f'le modèle ne se charge pas ; s\'il est abîmé, supprime {folder} et relance')
    if usable != config['device']:
        print('  la carte graphique ne répond pas : la reconnaissance se fera sur le processeur')
        config['device'] = usable  # pour cette fois seulement : rien n'est retenu
    if not check:
        marker.write_text(config['whisper'], encoding='utf-8')
    return report(True, 'reconnaissance vocale', f"{config['whisper']} sur {usable}")


# ------------------------------------------------------------ Ollama

def ollama_folder():
    return Path(os.environ.get('LOCALAPPDATA', '')) / 'Programs' / 'Ollama'


def ollama_program():
    local = ollama_folder() / 'ollama.exe'
    return shutil.which('ollama') or (str(local) if local.exists() else None)


def installed_models():
    try:
        with urllib.request.urlopen('http://127.0.0.1:11434/api/tags', timeout=10) as answer:
            return [model['name'] for model in json.load(answer)['models']]
    except (OSError, ValueError, KeyError):
        return None


def ollama(config, check):
    print('\n== Ollama et son modèle ==')
    program = ollama_program()
    if not program and not check:
        if not shutil.which('winget'):
            return report(False, 'Ollama', 'installe-le depuis https://ollama.com/download puis relance')
        output_ok = subprocess.run(['winget', 'install', '-e', '--id', 'Ollama.Ollama', '--silent',
                                    '--accept-package-agreements', '--accept-source-agreements']).returncode == 0
        program = ollama_program()  # winget n'est pas cru sur parole
        if not program:
            return report(False, 'Ollama', 'installation refusée ou ratée' if not output_ok else 'introuvable après installation')
    if not program:
        return report(False, 'Ollama', 'à installer')
    report(True, 'Ollama')
    if installed_models() is None and not check:
        app = ollama_folder() / 'ollama app.exe'
        command = [str(app), '--hide'] if app.exists() else [program, 'serve']
        subprocess.Popen(command, creationflags=getattr(subprocess, 'DETACHED_PROCESS', 0),
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(60):
            if installed_models() is not None:
                break
            time.sleep(1)
    present = installed_models()
    if present is None:
        return report(False, f"modèle {config['model']}", 'Ollama ne répond pas')
    full = config['model'] if ':' in config['model'] else config['model'] + ':latest'
    if full in present:
        return report(True, f"modèle {config['model']}", 'déjà là')
    if check:
        return report(False, f"modèle {config['model']}", 'à télécharger')
    print('  téléchargement (plusieurs Go)...', flush=True)
    run(program, 'pull', config['model'])
    return report(full in (installed_models() or []), f"modèle {config['model']}", 'téléchargé')


# ------------------------------------------------------------ Code secret et carte

def cards():
    """Les lecteurs amovibles qui portent un dossier zab."""
    if not WINDOWS:
        return []
    found = []
    mask = ctypes.windll.kernel32.GetLogicalDrives()
    for index, letter in enumerate(string.ascii_uppercase):
        root = f'{letter}:\\'
        if mask >> index & 1 and ctypes.windll.kernel32.GetDriveTypeW(root) == 2 and Path(root, 'zab').is_dir():
            found.append(Path(root))
    return found


def card(args):
    """Le même code secret sur le PC et sur la carte. Il n'est jamais affiché."""
    print('\n== Code secret et carte SD ==')
    token = ROOT / 'token.txt'
    if not token.exists():
        if args.check:
            return report(False, 'code secret', 'à créer')
        token.write_text(secrets.token_hex(16), encoding='ascii')
    report(True, 'code secret')
    if args.sans_carte:
        return
    if args.carte:
        found = [root for root in [Path(args.carte.rstrip(':\\/') + ':/')] if root.exists()]
    else:
        found = cards()
    if len(found) != 1:
        why = ('plusieurs cartes possibles : précise --carte LETTRE' if found else
               'branche la carte SD (ou le Cardputer en USB Drive) puis relance')
        return report(False, 'code sur la carte', why, False)
    target = found[0] / 'zab' / 'assistant' / 'token.txt'
    if target.exists() and target.read_bytes() == token.read_bytes():
        return report(True, 'code sur la carte', f'déjà sur {found[0]}', False)
    if args.check:
        return report(False, 'code sur la carte', f'à copier sur {found[0]}', False)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(token, target)
    report(True, 'code sur la carte', f'copié sur {found[0]}', False)


# ------------------------------------------------------------ Pare-feu et raccourci

def powershell(command, timeout=120):
    return output('powershell', '-NoProfile', '-Command', command, timeout=timeout)


def rule_exists():
    return powershell(f"if (Get-NetFirewallRule -DisplayName '{RULE}*' -ErrorAction SilentlyContinue) {{ 'oui' }}")[1] == 'oui'


def firewall(check):
    print('\n== Pare-feu Windows ==')
    if not rule_exists() and not check:
        print('  Windows va demander une autorisation d\'administrateur pour ouvrir le port 8737.')
        script = str(ROOT / 'firewall.ps1').replace("'", "''")
        powershell("Start-Process powershell -Verb RunAs -Wait -ArgumentList "
                   f"'-NoProfile -ExecutionPolicy Bypass -File \"{script}\"'", timeout=300)
    if rule_exists():
        report(True, 'port 8737 ouvert', 'réseau privé, appareils du réseau local', False)
    else:
        report(False, 'port 8737', 'à ouvrir' if check else 'autorisation refusée ; Windows le proposera au premier lancement',
               False)
    # Deux choses qui empêcheraient quand même le Cardputer d'arriver : on les signale sans y toucher
    blocked = powershell("Get-NetFirewallRule -Direction Inbound -Action Block -Enabled True -ErrorAction "
                         "SilentlyContinue | Get-NetFirewallApplicationFilter | Where-Object Program -like "
                         "'*python*' | ForEach-Object Program")[1]
    if blocked:
        report(False, 'pare-feu', 'une règle bloque Python, à retirer dans le pare-feu Windows', False)
    public = powershell("(Get-NetConnectionProfile | Where-Object NetworkCategory -eq 'Public').Name")[1]
    if public:
        report(False, 'réseau', 'Windows le considère comme public ; passe-le en réseau privé', False)


def shortcut(check):
    if not WINDOWS:
        return
    print('\n== Raccourci ==')
    where = "[Environment]::GetFolderPath('Desktop') + '\\Serveur Assistant Cardputer.lnk'"
    exists = powershell(f'Test-Path ({where})')[1] == 'True'
    if not exists and not check:
        subprocess.run(['powershell', '-NoProfile', '-Command',
                        f"$s = (New-Object -ComObject WScript.Shell).CreateShortcut({where}); "
                        "$s.TargetPath = $env:ZAB_BAT; $s.WorkingDirectory = $env:ZAB_DIR; $s.Save()"],
                       env={**os.environ, 'ZAB_BAT': str(ROOT / 'start.bat'), 'ZAB_DIR': str(ROOT)})
        exists = powershell(f'Test-Path ({where})')[1] == 'True'
    report(exists, 'raccourci sur le bureau', '' if exists else 'à créer', False)


# ------------------------------------------------------------ Essai réel

def selftest():
    """Lancé dans le venv : une vraie question, de la voix jusqu'à la réponse, sur un port à part."""
    import threading

    import server
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        server.PORT = probe.getsockname()[1]
    assistant = server.Assistant()
    threading.Thread(target=server.serve, args=(assistant,), daemon=True).start()
    time.sleep(3)
    secret = (server.ROOT / 'token.txt').read_text().strip().encode()
    body = server.to_pcm16k(assistant.speak('Raconte-moi quelque chose sur la lune, en une phrase.'))
    request = urllib.request.Request(f'http://127.0.0.1:{server.PORT}/ask', body, {'X-Sign': server.sign(secret, body)})
    with urllib.request.urlopen(request, timeout=240) as answer:
        reply = urllib.parse.unquote(answer.headers.get('X-Reply', ''))
        print(reply)
        sys.exit(0 if 'lune' in reply.lower() and len(answer.read()) > 1000 else 1)


def essay():
    print('\n== Essai complet ==')
    if any(not ok and essential for ok, _, _, essential in REPORT):
        return report(False, 'essai', 'pas fait : il manque un élément plus haut')
    print('  chargement des modèles puis une vraie question...', flush=True)
    ok, text = output(VENV, '-W', 'ignore', ROOT / 'setup.py', '--essai', timeout=600)
    report(ok, 'essai voix, écoute, réflexion, réponse', '' if ok else (text.splitlines() or ['sans message'])[-1])


# ------------------------------------------------------------

def step(name, essential, action, *arguments):
    """Une étape ratée n'empêche pas les suivantes."""
    try:
        action(*arguments)
    except KeyboardInterrupt:
        raise
    except Exception as error:
        report(False, name, f'{type(error).__name__} : {error}', essential)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for flag in ('--check', '--questions', '--defaults', '--sans-parefeu', '--sans-raccourci', '--sans-carte', '--essai'):
        parser.add_argument(flag, action='store_true', help=argparse.SUPPRESS)
    parser.add_argument('--langues', help=argparse.SUPPRESS)
    parser.add_argument('--carte', help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.essai:
        selftest()
    if sys.version_info < (3, 10):
        sys.exit('Python 3.10 ou plus récent est nécessaire.')
    if listening(PORT) and not args.check:
        sys.exit('Le serveur de l\'assistant tourne : ferme sa fenêtre puis relance. Rien n\'a été changé.')
    config = configure(args)
    step('bibliothèques', True, libraries, config, args.check)
    ready = venv_works() and not any(not ok and name == 'bibliothèques' for ok, name, _, _ in REPORT)
    if ready:
        step('voix', True, voices, config, args.check)
        if args.check and listening(PORT):
            print('\n  serveur ouvert : reconnaissance vocale non vérifiée')
        else:
            step('reconnaissance vocale', True, recognition, config, args.check)
    step('Ollama', True, ollama, config, args.check)
    step('code secret', True, card, args)
    if WINDOWS and not args.sans_parefeu:
        step('pare-feu', False, firewall, args.check)
    if not args.sans_raccourci:
        step('raccourci', False, shortcut, args.check)
    step('essai', True, essay)

    print('\n== Bilan ==')
    missing = [(name, detail, essential) for ok, name, detail, essential in REPORT if not ok]
    for name, detail, essential in missing:
        print(f"  {'INDISPENSABLE' if essential else 'à voir'} : {name}" + (f' ({detail})' if detail else ''))
    if any(essential for _, _, essential in missing):
        print('Le serveur n\'est pas prêt. Corrige puis relance : ce qui est fait ne sera pas refait.')
        sys.exit(1)
    print('Prêt. Lance start.bat (ou le raccourci), puis ouvre Assistant sur le Cardputer.')


if __name__ == '__main__':
    main()
