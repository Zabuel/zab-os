# Serveur MCP de zab-os (stdio, sans dependance) : lister les applications, compiler une selection et
# mesurer le firmware. Il n'installe rien : l'envoi au Cardputer reste demande a l'utilisateur
import json, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import zab_builder as zab

PACKS = zab.ROOT / 'packs'
NAMES = {'type': 'array', 'items': {'type': 'string'}, 'description': 'Noms exacts du menu (voir list_apps)'}


def pack(name):
    file = PACKS / (name + '.json')
    if file.parent != PACKS or not file.is_file():
        raise ValueError('Pack inconnu : ' + name)
    return json.loads(file.read_text(encoding='utf-8-sig'))


def list_apps(args):
    keys = ('name', 'folder', 'wifi', 'required', 'needs', 'links')
    return [{k: a[k] for k in keys} for a in zab.catalogue()]


def list_packs(args):
    return {f.stem: pack(f.stem) for f in sorted(PACKS.glob('*.json'))} if PACKS.is_dir() else {}


def build(args):
    apps = zab.catalogue()
    if sum(bool(args.get(k)) for k in ('apps', 'pack', 'all')) != 1:
        raise ValueError('Donner exactement un de : apps, pack, all')
    saved = pack(args['pack']) if args.get('pack') else {}
    names = args.get('apps') or saved.get('apps') or [a['name'] for a in apps]
    usb_only = bool(args.get('usb_only') or saved.get('usb_only'))
    return zab.build(zab.select(apps, names), apps, usb_only=usb_only)


def check_apps(args):
    """Chaque application compilee seule (avec les obligatoires) : environ 30 s chacune."""
    apps = zab.catalogue()
    result = {}
    for name in args['apps']:
        done = zab.build(zab.select(apps, [name]), apps)
        result[name] = done['size'] if done['ok'] else done['errors'][:5]
    return result


TOOLS = {
    'list_apps': (list_apps, 'Les applications de zab-os et leurs liens.', {}, []),
    'list_packs': (list_packs, 'Les packs (selections enregistrees par Zab-OS Installer).', {}, []),
    'build': (build, 'Compile une selection sans l\'installer et rend la taille du firmware.',
              {'apps': NAMES, 'pack': {'type': 'string'}, 'all': {'type': 'boolean'}, 'usb_only': {'type': 'boolean'}}, []),
    'check_apps': (check_apps, 'Compile chaque application seule ; 8 au plus par appel.',
                   {'apps': dict(NAMES, maxItems=8)}, ['apps']),
}


def answer(method, params):
    if method == 'initialize':
        return {'protocolVersion': params.get('protocolVersion', '2025-06-18'), 'capabilities': {'tools': {}},
                'serverInfo': {'name': 'zab-os', 'version': '1.0'}}
    if method == 'ping':
        return {}
    if method == 'tools/list':
        return {'tools': [{'name': n, 'description': d, 'inputSchema': {'type': 'object', 'properties': p, 'required': r}}
                          for n, (_, d, p, r) in TOOLS.items()]}
    if method == 'tools/call':
        try:
            run = TOOLS[params['name']][0]
            text, failed = json.dumps(run(params.get('arguments') or {}), ensure_ascii=False), False
        except (Exception, SystemExit) as error:  # zab_builder sort par sys.exit sur une erreur d'usage
            text, failed = str(error), True
        return {'content': [{'type': 'text', 'text': text}], 'isError': failed}
    return None


def main():
    sys.stdin.reconfigure(encoding='utf-8')
    sys.stdout.reconfigure(encoding='utf-8', newline='\n')
    for line in sys.stdin:
        try:
            message = json.loads(line)
        except ValueError:
            continue
        if 'id' not in message:  # une notification n'attend pas de reponse
            continue
        result = answer(message.get('method'), message.get('params') or {})
        reply = {'jsonrpc': '2.0', 'id': message['id']}
        if result is None:
            reply['error'] = {'code': -32601, 'message': 'Method not found'}
        else:
            reply['result'] = result
        print(json.dumps(reply, ensure_ascii=False), flush=True)


if __name__ == '__main__':
    main()
