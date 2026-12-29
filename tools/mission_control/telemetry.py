"""The telemetry store: does it still take rows, and how full is it.

Read with the store's read-only account, whose file (url, user, password) the
configuration names. Nothing of that file may reach a log or the page, so what
goes wrong is told without the address.
"""
import json
import time
import urllib.error
import urllib.request

QUERY = ('SELECT room_bytes, ours_bytes, stopped, '
         '(SELECT cap_bytes FROM openbc.store_health ORDER BY ts DESC LIMIT 1) AS cap_bytes '
         'FROM openbc.store_now FORMAT JSON')
BUILDS = ('SELECT toUnixTimestamp(ts) AS at, machine, build, kind, name, ok, seconds, said '
          'FROM openbc.builds ORDER BY ts DESC LIMIT 60 FORMAT JSON')


def look(path, ask=urllib.request.urlopen):
    try:
        with open(path, encoding='utf-8-sig') as f:
            reader = json.load(f)

        def rows(query):
            request = urllib.request.Request(reader['url'], data=query.encode(), headers={
                'X-ClickHouse-User': reader['user'], 'X-ClickHouse-Key': reader['password']})
            with ask(request, timeout=10) as answer:
                return json.load(answer)['data']
        row = rows(QUERY)[0]
        # ClickHouse gives 64-bit numbers as strings.
        out = {k: int(row[k] or 0) for k in ('room_bytes', 'ours_bytes', 'cap_bytes')}
        out['full'] = bool(int(row['stopped']))
        out['builds'] = [dict(b, at=int(b['at']), ok=bool(int(b['ok']))) for b in rows(BUILDS) if 'build' in b]
    except urllib.error.HTTPError as e:
        raise RuntimeError(f'the store answered {e.code}') from None
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        raise RuntimeError(f'no answer from the store ({type(e).__name__})') from None
    out['at'] = time.time()
    return out
