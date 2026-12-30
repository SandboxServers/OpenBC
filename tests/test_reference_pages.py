"""The pages of docs/reference against the code: each option, settings key, console
command and environment variable is there and no other, and the defaults are the code's."""
import json
import os
import re
import unittest

from test_options import between, keys, read, server_table, strings

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def page(name):
    return read("docs", "reference", name)


def rows(text):
    """The cells of each table row, without heads and rules."""
    found, head = [], True
    for line in text.splitlines():
        if not line.startswith("|"):
            head = True
        elif head:
            head = False
        elif not set(line) <= set("|-: "):
            found.append([cell.strip() for cell in line.strip("|").split("|")])
    return found


def ticked(text):
    return re.findall(r"`([^`]*)`", text)


def section(text, heading, level="## "):
    part = text.split(f"\n{level}{heading}\n", 1)[1]
    return re.split(rf"\n{level}", part)[0]


def options(text):
    """option -> (takes a value, default cell)."""
    found = {}
    for cells in rows(text):
        if not cells[0].startswith("`-"):
            continue                                   # another table
        for word in ticked(cells[0]):
            name = word.split()[0]
            assert name not in found, f"{name} is listed twice"
            found[name] = ("<" in word, cells[1])
    return found


def config_defaults():
    """(section, key) -> default as server.toml writes it, from obc_config_defaults()."""
    body = between(read("src", "server", "config.c"), "void obc_config_defaults(", "\n}")
    fields = dict(re.findall(r"cfg->(\w+)\s*=\s*([^;]+);", body))
    fields.update(re.findall(
        r'str_copy\(cfg->(\w+),\s*sizeof\(cfg->\w+\),\s*("[^"]*")\)', body))
    types = dict(((s, k), t) for s, k, t in re.findall(
        r'\{ "(\w+)", "(\w+)", KEY_(\w+) \}', read("src", "server", "config.c")))
    renamed = {"manifest": "manifest_path", "master": "masters", "enabled": "gamespy_enabled",
               "public": "gamespy_public"}
    seats = re.search(r"#define BC_DEFAULT_SEATS\s+(\d+)", read("include", "openbc", "opcodes.h"))[1]
    fields["map_order"] = '"listed"'                   # maps_shuffled is false from the memset
    fields = {name: seats if value == "BC_DEFAULT_SEATS" else value for name, value in fields.items()}
    empty = {"NUMBER": "0", "TEXT": '""', "BOOL": "false", "LIST": "[]", "TABLE": "{}"}
    out = {}
    for (sect, key), kind in types.items():
        field = f"{sect}_{key}" if sect in ("telemetry", "rcon") else renamed.get(key, key)
        if sect == "modules":
            out[sect, key] = empty[kind]
        else:
            out[sect, key] = fields.get(field, empty.get(kind))
    return out


class CommandLine(unittest.TestCase):
    def setUp(self):
        text = page("command-line-options.md")
        self.server = options(section(text, "openbc-server"))
        self.bot = options(section(text, "openbc-bot"))

    def test_every_server_option_and_no_other(self):
        self.assertEqual({n: v for n, (v, _) in self.server.items()}, server_table())

    def test_every_bot_option_and_no_other(self):
        main = read("src", "bot", "main.c")
        listed = set(re.findall(r'"([^"]+)"', between(main, "*const OPTIONS[] = {", "};")))
        self.assertEqual(set(self.bot), listed)
        flags = {"-h", "--help", "-v", "--deck", "--finish", "--telemetry-personal", "--captain", "--teams"}
        self.assertEqual({n for n, (v, _) in self.bot.items() if not v}, flags)

    def told(self, table, name, value):
        self.assertIn(f"`{value}`", table[name][1], name)

    def test_server_defaults(self):
        main = read("src", "server", "main.c")
        config = config_defaults()
        for option, key in (("-p", ("server", "port")), ("-n", ("server", "name")),
                            ("--max", ("server", "max_players")),
                            ("--log-level", ("server", "log_level")),
                            ("-m", ("game", "map")), ("--system", ("game", "system")),
                            ("--restart-after", ("game", "restart_after"))):
            self.told(self.server, option, config[key].strip('"'))
        for option, key in (("--password", ("server", "password")),
                            ("--time-limit", ("game", "time_limit")),
                            ("--frag-limit", ("game", "frag_limit"))):
            self.assertIn(config[key], ('""', "-1"))
            self.assertEqual(self.server[option][1], "none", option)
        self.told(self.server, "--config",
                  re.search(r'config_path = "([^"]+)"', main)[1])
        self.told(self.server, "--banlist", re.search(
            r'BC_BANLIST_DEFAULT "([^"]+)"', read("include", "openbc", "access.h"))[1])
        self.told(self.server, "--lan-port", re.search(
            r"BC_GAMESPY_QUERY_PORT\s+(\d+)", read("include", "openbc", "gamespy.h"))[1])

    def test_bot_defaults(self):
        main = read("src", "bot", "main.c")

        def value(pattern):
            return re.search(pattern, main)[1]

        for option, pattern in (
                ("--count", r"g_bot_count = (\d+)"), ("--name", r'\*name = "([^"]*)"'),
                ("--ship", r'ship_list = "([^"]*)"'),
                ("--behavior", r'behaviors = "([^"]*)"'),
                ("--weapons", r'weapons = "([^"]*)"'), ("--power", r'powers = "([^"]*)"'),
                ("--contacts", r"g_contacts = (\d+)"), ("--spacing", r"g_spacing = (\d+)"),
                ("--respawn", r"g_respawn_sec = (\d+)"),
                ("--rate", r"g_rate = (\d+)\.0f"), ("--data", r'g_data = "([^"]*)"'),
                ("--answers", r'answers = "([^"]*)"')):
            self.told(self.bot, option, value(pattern))
        place = value(r"places\[MAX_BOTS\] = \{ \{ ([^}]+) \}")
        self.told(self.bot, "--pos", ",".join(str(int(float(x.strip().rstrip("f"))))
                                              for x in place.split(",")))

    def test_every_environment_variable_and_no_other(self):
        used = set()
        for path, _, names in os.walk(os.path.join(ROOT, "src")):
            for name in names:
                if name.endswith(".c"):
                    used |= set(re.findall(r'"(OPENBC_[A-Z_]+)"', read(path, name)))
        text = section(page("command-line-options.md"), "Environment variables")
        self.assertEqual({ticked(c[0])[0] for c in rows(text)}, used)


class ServerToml(unittest.TestCase):
    def test_every_key_and_default_and_no_other(self):
        told, sect = {}, None
        for line in page("server-toml.md").splitlines():
            if line.startswith("## "):
                head = re.fullmatch(r"## `\[\[?(\w+)\]\]?`", line)
                sect = head and head[1]
            elif sect and line.startswith("| `"):
                key, default = [c.strip() for c in line.strip("|").split("|")][:2]
                self.assertNotIn((sect, ticked(key)[0]), told)
                told[sect, ticked(key)[0]] = ticked(default)[0]
        self.assertEqual(set(told), keys())
        self.assertEqual(told, config_defaults())


class Others(unittest.TestCase):
    def test_console_commands(self):
        source = between(read("src", "server", "server_admin.c"), "} COMMANDS[] = {", "\n};")
        done = set(re.findall(r'\{ "(\w+)",', source))
        told = {ticked(c[0])[0].split()[0] for c in rows(page("console-commands.md"))}
        self.assertEqual(told, done)

    def test_star_systems(self):
        table = between(read("src", "server", "server_state.c"),
                        "g_system_table[SYSTEM_TABLE_SIZE] = {", "};")
        code = dict(re.findall(r'\[(\d+)\] = \{ "(\w+)"', table))
        text = section(page("game-modes-and-scoring.md"), "Star systems")
        self.assertEqual({ticked(c[0])[0]: ticked(c[1])[0] for c in rows(text)}, code)

    def test_game_modes(self):
        code = dict(re.findall(r'\{ "(Mission\d)", "(\w+)" \}',
                               read("src", "server", "network", "gamespy.c")))
        text = section(page("game-modes-and-scoring.md"), "Game modes")
        told = {ticked(c[0])[0].rsplit(".", 1)[1]: ticked(c[2])[0] for c in rows(text)}
        self.assertEqual(told, code)

    def test_ships_and_projectiles(self):
        def data(*parts):
            return json.loads(read("data", "vanilla-1.1", *parts))

        listed = data("manifest.json")
        ships = []
        for folder in listed["ships"]:
            ship = data("ships", folder, "ship.json")
            ships.append([f"`{folder}`", ship["name"], str(ship["species_id"]),
                          ship["faction"], "no" if ship.get("flyable") is False else "yes"])
        shots = []
        for name in listed["projectiles"]:
            shot = data("projectiles", f"{name}.json")
            shots.append([f"`{name}`", shot["name"], str(shot["net_type_id"])])
        self.assertEqual(rows(section(page("ship-data.md"), "Ships")), ships)
        self.assertEqual(rows(section(page("ship-data.md"), "Projectiles")), shots)

    def test_every_data_key_that_is_read_is_named(self):
        read_keys = set()
        for name in ("ship_data.c", "world.c"):
            read_keys |= set(re.findall(r'json_get\(\w+, "(\w+)"\)',
                                        read("src", "shared", "game", name)))
        self.assertEqual(read_keys - set(ticked(page("ship-data.md"))), set())

    def test_every_message_is_one_the_server_has(self):
        said = []
        for path, _, names in os.walk(os.path.join(ROOT, "src")):
            for name in names:
                if name.endswith(".c"):
                    # one line for each run of adjacent literals, as C joins them
                    for run in re.findall(r'(?:"(?:[^"\\\n]|\\.)*"\s*)+', read(path, name)):
                        said.append(strings(run))
        said = "\n".join(said)
        told = 0
        for cells in rows(page("diagnostics.md")):
            if len(cells) < 4:
                continue                               # the exit codes
            for part in ticked(cells[0])[0].split("..."):
                self.assertIn(part.strip(), said, cells[0])
            told += 1
        self.assertGreater(told, 30)

    def test_files_the_server_needs_to_start(self):
        main = read("src", "server", "main.c")
        stop = between(main, "if (no_list || !data_path) {", "\n    }")
        self.assertIn("return 1;", stop)               # without either it does not start
        missing = {cells[0]: cells[2] for cells in rows(page("files-and-folders.md"))
                   if len(cells) == 5}
        for name in ("`manifests/*.json`", "`data/<set>/`"):
            self.assertIn("doesn't start", missing[name], name)

    def test_a_named_log_file_is_added_to(self):
        self.assertIn('fopen(log_file_path, "a")', read("src", "server", "log.c"))
        row = [c for c in rows(page("files-and-folders.md")) if "`--log-file`" in c[0]]
        self.assertIn("added to", row[0][2])

    def test_links_lead_somewhere(self):
        folder = os.path.join(ROOT, "docs", "reference")
        for name in os.listdir(folder):
            for link in re.findall(r"\]\(([^)]+)\)", page(name)):
                if "://" in link:
                    continue
                target, _, anchor = link.partition("#")
                path = os.path.join(folder, target or name)
                self.assertTrue(os.path.exists(path), f"{name}: {link}")
                if anchor:
                    slugs = {re.sub(r"[^\w\- ]", "", h.lower()).replace(" ", "-")
                             for h in re.findall(r"^#+ (.+)$", read(path), re.M)}
                    self.assertIn(anchor, slugs, f"{name}: {link}")


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    raise SystemExit(bool(bad))
