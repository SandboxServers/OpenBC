"""Who may act and read what sessions write. One passcode, kept only as a hash in the state
folder; a signed-in browser holds a cookie other sites cannot send, and every action also
needs the token of that sign-in and our own Origin."""
import hashlib
import hmac
import json
import os
import secrets
import threading
import time

DAYS = 30
TRIES, WINDOW = 5, 300
COOKIE = 'openbc_mc'
ROUNDS = 200_000        # what a guess costs; another number makes every passcode kept so far wrong


def digest(code, salt):
    return hashlib.pbkdf2_hmac('sha256', code.encode(), bytes.fromhex(salt), ROUNDS).hex()


def private(path):
    """path opened for writing, readable by its owner alone, also if it was there before.
    (On Windows the folder's own rights decide; the mode changes nothing there.)"""
    f = os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT, 0o600), 'w', encoding='utf-8')
    os.chmod(path, 0o600)           # before anything is written into it
    f.truncate(0)
    return f


class Auth:
    def __init__(self, state):
        os.makedirs(state, exist_ok=True)
        self.code_path = os.path.join(state, 'passcode.json')
        self.sessions_path = os.path.join(state, 'signed-in.json')
        self.lock = threading.Lock()
        self.fails = {}
        self.signed, self.read_at = {}, None
        self.reload()

    def reload(self):
        """Who is signed in stands in a file; "passcode", another process, empties it."""
        try:
            at = os.stat(self.sessions_path).st_mtime_ns
            if at != self.read_at:
                with open(self.sessions_path, encoding='utf-8') as f:
                    self.signed, self.read_at = json.load(f), at
        except (OSError, ValueError):
            self.signed, self.read_at = {}, None

    def set_code(self, code=None):
        """A new passcode, made up if none is given. Signs everybody out."""
        code = code or '-'.join(secrets.token_hex(2) for _ in range(3))
        salt = secrets.token_hex(16)
        with private(self.code_path) as f:
            json.dump({'salt': salt, 'hash': digest(code, salt)}, f)
        with self.lock:
            self.signed = {}
            self.save()
        return code

    def kept_code(self):
        """The passcode's salt and hash as they stand now, None if there is none."""
        try:
            with open(self.code_path, encoding='utf-8') as f:
                return json.load(f)
        except (OSError, ValueError):
            return None

    def has_code(self):
        return os.path.exists(self.code_path)

    def save(self):
        tmp = self.sessions_path + '.tmp'
        with private(tmp) as f:
            json.dump(self.signed, f)
        os.replace(tmp, self.sessions_path)
        self.read_at = os.stat(self.sessions_path).st_mtime_ns

    def locked(self, who, now=None):
        now = now or time.time()
        self.fails[who] = [t for t in self.fails.get(who, []) if now - t < WINDOW]
        return len(self.fails[who]) >= TRIES

    def sign_in(self, code, who, label=''):
        """(cookie value, token) or None. Too many wrong codes from one address lock it out."""
        with self.lock:
            self.reload()
            if self.locked(who):
                return None
            kept = self.kept_code()
            if kept is None:
                return None
            if not hmac.compare_digest(digest(str(code).strip(), kept['salt']), kept['hash']):
                self.fails.setdefault(who, []).append(time.time())
                return None
            cookie, token = secrets.token_urlsafe(32), secrets.token_urlsafe(32)
            self.signed[hashlib.sha256(cookie.encode()).hexdigest()] = {
                'of': kept['salt'], 'token': token, 'until': time.time() + DAYS * 86400, 'who': who, 'label': label[:80]}
            self.save()
            return cookie, token

    def check(self, cookie_header):
        """The sign-in of a request's Cookie header, or None. It holds only for the passcode it
        was made with: one under way while that is changed may still write the old list back."""
        with self.lock:
            self.reload()
        kept = self.kept_code()
        if kept is None:
            return None
        for part in (cookie_header or '').split(';'):
            name, _, value = part.strip().partition('=')
            if name == COOKIE and value:
                s = self.signed.get(hashlib.sha256(value.encode()).hexdigest())
                if s and s['until'] > time.time() and s.get('of') == kept['salt']:
                    return s
        return None

    def sign_out(self, cookie_header):
        with self.lock:
            for part in (cookie_header or '').split(';'):
                name, _, value = part.strip().partition('=')
                if name == COOKIE:
                    self.signed.pop(hashlib.sha256(value.encode()).hexdigest(), None)
            self.save()
