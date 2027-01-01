"""What --help and the documents say, against what the server and the bot read."""
import os
import re
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def read(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return f.read()


def between(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at + len(start))]


def strings(c):
    """The text of C's adjacent string literals, joined."""
    return "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', c)).replace("\\n", "\n").replace('\\"', '"')


def named(text):
    """Every option a help text names."""
    return set(re.findall(r"(?<![\w-])(-{1,2}[a-zA-Z][a-zA-Z-]*)", text))


def server_table():
    table = between(read("src", "server", "main.c"), "bool value; } OPTIONS[] = {", "};")
    return {name: value == "true"
            for name, value in re.findall(r'\{ "([^"]+)", (true|false) \}', table)}


def server_reads():
    main = read("src", "server", "main.c")
    loop = between(main, "    /* Parse args */", "    /* The command line wins")
    reads = {}
    for branch in re.split(r"\bif \(", loop):
        condition = branch.split("{")[0]
        for name in re.findall(r'strcmp\(argv\[i\], "([^"]+)"\)', condition):
            reads[name] = "i + 1 < argc" in condition
    return reads


def keys():
    table = between(read("src", "server", "config.c"), "static const known_key_t KEYS[] = {", "};")
    return set(re.findall(r'\{ "(\w+)", "(\w+)", KEY_\w+ \}', table))


class Server(unittest.TestCase):
    def test_the_list_holds_what_is_read(self):
        self.assertEqual(server_table(), server_reads())

    def test_help_names_every_option_and_no_other(self):
        # In pieces, as a compiler takes only so long a string
        usage = strings(between(read("src", "server", "main.c"),
                                "static void usage(", "\n}"))
        self.assertEqual(named(usage), set(server_table()))

    def test_readme_names_no_option_that_is_not_read(self):
        block = between(read("README.md"), "./build/openbc-server [options]\n\nOptions:", "```")
        self.assertEqual(named(block) - set(server_table()), set())


class Bot(unittest.TestCase):
    def test_list_help_and_reading_agree(self):
        main = read("src", "bot", "main.c")
        listed = set(re.findall(r'"([^"]+)"', between(main, "*const OPTIONS[] = {", "};")))
        loop = between(main, "        const char *opt = argv[i];", "    if (!join)")
        self.assertEqual(listed, set(re.findall(r'strcmp\(opt, "([^"]+)"\)', loop)))
        usage = strings(between(main, "static void usage(", "BC_DEFAULT_PORT, MAX_BOTS"))
        self.assertEqual(named(usage), listed - {"-h", "--help"})


class ServerToml(unittest.TestCase):
    def test_every_section_with_keys_is_known_as_one(self):
        config = read("src", "server", "config.c")
        listed = set(re.findall(r'"(\w+)"', between(config, "const sections[] = {", "};")))
        used = set(re.findall(r'\{ "(\w+)", "\w+", KEY_', config))
        self.assertEqual(used - listed, set(), "a server with these would call them no section")

    def test_the_list_holds_the_keys_that_are_read(self):
        config = read("src", "server", "config.c")
        reads = set()
        for section in ("server", "game", "data", "gamespy", "master", "rcon", "telemetry"):
            body = between(config, f"static void process_{section}_section(", "\n}")
            reads |= {(section, k) for k in re.findall(
                r'(?:module_text\(cfg, \w+, |toml_table_\w+\(\w+, |TEXT\(|"%s", )"(\w+)"' % section, body)}
            reads.discard((section, section))
        maps = between(config, "static void take_maps(", "\n}")          # a list of its own
        reads |= {("game", k) for k in re.findall(r'toml_table_\w+\(game, "(\w+)"', maps)}
        reads |= {tuple(k) for k in re.findall(
            r'"\[(\w+)\]\.(\w+)",\s+cfg->captain_ships', config)}
        ships = between(config, "static void take_team_ships(", "\n}")
        reads |= {("game", k) for k in re.findall(r'toml_table_array\(game, "(\w+)"', ships)}
        module = between(config, "static void process_module_table(", "\n}")
        reads |= {("modules", k)
                  for k in re.findall(r'(?:module_text\(cfg, |toml_table_\w+\()module, "(\w+)"', module)}
        self.assertEqual(keys(), reads)

    def test_every_section_of_a_key_is_a_known_section(self):
        body = between(read("src", "server", "config.c"), "static void check_known(", "};")
        self.assertEqual(set(re.findall(r'"(\w+)"', body)), {s for s, _ in keys()})

    def in_sections(self, text):
        section, found = "", set()
        for line in text.splitlines():
            header = re.match(r"\s*\[\[?([\w.]+)\]\]?", line)
            if header:
                section = header.group(1)
            key = re.match(r"(\w+)\s*=", line)
            if key and section and section != "modules.config":
                found.add((section, key.group(1)))
        return found

    def test_the_shipped_file_holds_known_keys(self):
        self.assertEqual(self.in_sections(read("server.toml")) - keys(), set())

    def test_the_shipped_file_names_every_key(self):
        """As a setting or as one commented out. That what it sets are the defaults is
        test_config's."""
        uncommented = re.sub(r"(?m)^# (?=(\[\w+\]$|\w+\s*=))", "", read("server.toml"))
        missing = {k for k in keys() - self.in_sections(uncommented) if k[0] != "modules"}
        # friendly_fire cannot switch anything off, so the file does not offer it
        self.assertEqual(missing, {("game", "friendly_fire")})

    def test_the_documents_hold_every_key_and_no_other(self):
        reference = between(read("docs", "modding", "toml-reference.md"),
                            "```toml\n[server]", "```")
        told = self.in_sections(reference.replace("```toml\n", ""))
        telemetry = read("docs", "telemetry", "README.md")
        block = between(telemetry, "    [telemetry]", "\n\n")
        told |= self.in_sections("\n".join(line[4:] for line in block.splitlines()))
        self.assertEqual(told, {k for k in keys() if k[0] != "modules"})


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    raise SystemExit(bool(bad))
