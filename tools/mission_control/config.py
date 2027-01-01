"""Where things lie on this PC. Everything private (addresses, names, paths) comes from a
JSON file outside the repository; see README.md. What it leaves out has a default that works
from a worktree beside OBC-wt-lab."""
import json
import os
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
HOME = os.path.expanduser('~')


def default_path():
    return os.environ.get('OPENBC_MISSION_CONFIG') or os.path.join(HOME, '.openbc', 'mission-control.json')


class Config:
    def __init__(self, data=None):
        d = dict(data or {})
        trees = d.get('trees') or os.path.dirname(REPO)
        self.repo = d.get('repo') or REPO
        self.trees = trees                                          # the folder of the worktrees
        self.shared = d.get('shared') or os.path.join(trees, 'OBC-wt-lab', 'build-win', 'shared')
        self.farm = d.get('farm', '')                               # the scheduler's folder
        self.claude = d.get('claude') or os.path.join(HOME, '.claude')
        self.state = d.get('state') or os.path.join(HOME, '.openbc', 'mission-control')
        self.port = int(d.get('port', 8791))
        # Networks, besides this PC itself, that may watch. Empty: only this PC.
        self.networks = list(d.get('networks', []))
        # Which sessions belong to the project: a word in the folder they run in.
        self.session_folders = list(d.get('session_folders', ['OBC-wt-', 'OpenBC']))
        self.session_names = d.get('session_names', 'OpenBC')       # and a word in their name
        self.coordinator = d.get('coordinator', 'takeover')         # that session's stream
        # What a session may call the person who owns the project, when it waits for them.
        self.owner_names = list(d.get('owner_names', []))
        self.records_refs = list(d.get('records_refs', ['origin/work/pr-*', 'origin/work/next*']))
        self.disk = list(d.get('disks', [os.path.splitdrive(trees)[0] + os.sep if os.name == 'nt' else '/']))
        self.slot_max = int(d.get('slot_max', 16))
        # The campaign's scoreboard: {machine: [ssh name or null, its results folder]}.
        self.campaign_hosts = dict(d.get('campaign_hosts', {}))
        self.campaign_live = d.get('campaign_live') or os.path.join(self.state, 'campaign-live')
        # The folder of the public games' logs, and nothing else in it; none: no such scoreboard.
        self.public_games = d.get('public_games', '')
        self.scp = d.get('scp') or shutil.which('scp') or 'scp'
        # view.py files of work that is not merged yet; those under tools/ are found by themselves.
        self.views = list(d.get('views', []))
        # Folders of recordings whose original games are shown one by one (tools/real_games).
        self.real_games = list(d.get('real_games', []))
        # {folder: whether shots were sent the quieter way}, by the testers' word, where the recording does not say.
        self.real_games_quiet = dict(d.get('real_games_quiet', {}))
        # The file with the telemetry store's read-only account; none: the store is not watched.
        self.telemetry = d.get('telemetry')
        # The page for everybody (public.py): {"command": [...], "every": seconds}; none: nothing leaves.
        self.public = d.get('public')
        self.python = d.get('python', '')                           # for the farm's commands
        # For the reckoning of the evidence, which needs more memory than a 32-bit Python can have.
        self.evidence_python = d.get('evidence_python', '')
        # True: the reckoning is not started, and its last answer stays, with its time. For when it costs too much.
        self.evidence_paused = d.get('evidence_paused') is True
        self.farm_tools = d.get('farm_tools', '')                   # the tools/farm to call


def load(path=None):
    path = path or default_path()
    try:
        with open(path, encoding='utf-8') as f:
            return Config(json.load(f))
    except FileNotFoundError:
        return Config()
