"""Views other parts of the repository add to the page: tools/<name>/view.py, and those the
configuration names ("views", for work not merged yet). See "Adding a view" in README.md."""
import importlib.util
import json
import os
import re
import sys
import traceback

KINDS = {'.js': 'text/javascript', '.css': 'text/css', '.svg': 'image/svg+xml', '.png': 'image/png'}


def load(path):
    """One view.py -> {id, label, routes, static}. Raises when it keeps to no agreement."""
    path = os.path.abspath(path)
    folder = os.path.dirname(path)
    name = 'mission_view_' + re.sub(r'\W', '_', os.path.basename(folder))
    if folder not in sys.path:
        sys.path.append(folder)                     # last, so that it hides nothing of ours
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    was = sys.modules.get(name)
    sys.modules[name] = module                      # dataclasses look their module up while it runs
    try:
        spec.loader.exec_module(module)
    except BaseException:
        if was is None:
            del sys.modules[name]
        else:
            sys.modules[name] = was
        raise
    known = module.ID
    if not re.fullmatch(r'[a-z][a-z0-9_]{1,20}', known):
        raise ValueError(f'ID {known!r}: small letters and digits only')
    routes, static = dict(getattr(module, 'ROUTES', {})), {}
    for route in routes:
        if not (route == f'/api/{known}' or route.startswith(f'/api/{known}/')):
            raise ValueError(f'{route} is not below /api/{known}')
    for url, file in dict(getattr(module, 'STATIC', {})).items():
        file = os.path.realpath(os.path.join(folder, file))
        if os.path.splitext(file)[1] not in KINDS or not re.fullmatch(rf'/{known}[\w./-]*', url) or '..' in url \
                or os.path.commonpath([file, os.path.realpath(folder)]) != os.path.realpath(folder):
            raise ValueError(f'{url}: a file of its own folder, served below /{known}')
        static[url] = (file, KINDS[os.path.splitext(file)[1]])
    return {'id': known, 'label': str(module.LABEL)[:20], 'routes': routes, 'static': static}


def find(config, taken=()):
    """All of them; one that cannot be loaded is said in the log and left out."""
    if getattr(config, 'telemetry', None):          # a view that asks the store itself finds the login here
        os.environ.setdefault('OPENBC_TELEMETRY_STORE', config.telemetry)
    if getattr(config, 'real_games', None):
        os.environ.setdefault('OPENBC_REAL_GAMES', os.pathsep.join(config.real_games))
        os.environ.setdefault('OPENBC_REAL_GAMES_QUIET', json.dumps(config.real_games_quiet))
        os.environ.setdefault('OPENBC_MISSION_STATE', config.state)
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    paths = list(config.views) + [os.path.join(here, d, 'view.py') for d in sorted(os.listdir(here))]
    out = {}
    for path in paths:
        if not os.path.isfile(path):
            continue
        try:
            view = load(path)
            if view['id'] in taken:
                raise ValueError(f'{view["id"]} is one of the page\'s own')
            out.setdefault(view['id'], view)        # the configured one goes before the merged one
        except Exception:
            print('cannot load a view:', path, flush=True)
            traceback.print_exc()
    return out
