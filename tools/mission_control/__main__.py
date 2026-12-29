"""python tools/mission_control [--config FILE] [serve [--port N] | passcode [--write FILE] | once]"""
import argparse
import json
import os
import sys

if __package__ in (None, ''):       # run as "python tools/mission_control"
    sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mission_control import actions, auth, board, config, public, web


def main(argv=None):
    ap = argparse.ArgumentParser(prog='mission_control', description=__doc__)
    ap.add_argument('what', nargs='?', default='serve', choices=('serve', 'passcode', 'once'))
    ap.add_argument('--config')
    ap.add_argument('--port', type=int)
    ap.add_argument('--write', help='passcode: put it into this file instead of printing it')
    a = ap.parse_args(argv)
    c = config.load(a.config)
    door = auth.Auth(c.state)
    if a.what == 'passcode':
        code = door.set_code()
        if a.write:
            with auth.private(a.write) as f:
                f.write(code + '\n')
        else:
            print(code)
        return
    if sys.stdout is None:          # pythonw has no console: say it into a file
        os.makedirs(c.state, exist_ok=True)
        sys.stdout = sys.stderr = open(os.path.join(c.state, 'server.log'), 'a', buffering=1, encoding='utf-8')
    b = board.Board(c)
    if a.what == 'once':
        b.once()
        print(json.dumps(b.snapshot(), indent=1, default=str))
        return
    b.start()
    if c.public:
        public.Sender(b, c.public).start()
    web.serve(web.App(c, b, door, actions.Actions(c)), a.port or c.port)


if __name__ == '__main__':
    main()
