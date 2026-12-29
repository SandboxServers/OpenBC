"""Whether a run was flown with a mod, for the lab's graders and for telemetry's loaders:
one table of the stock game's marks. A modded run says nothing about the stock game."""

import os

# The stock game's marks, as every recording of it has them: the compiled scripts, and
# stbc.exe of the clients and of the original server.
STOCK_MARKS = {"client_scripts": "f50bcc0f219d", "client_build": "81d884e1922c",
               "reference_build": "81d884e1922c"}


def known(value):
    """Whether a fact of run.json is there: "None" is a digest of nothing."""
    return value not in (None, "") and "None" not in str(value).split()


def modded(about):
    """The mod a run was flown with, None for the stock game: by the "mod" its record names,
    else by a game file that is not the stock one, so that a run nobody labelled is still no
    stock run."""
    if about.get("mod"):
        return str(about["mod"])
    for key, stock in STOCK_MARKS.items():
        value = about.get(key)
        if known(value) and any(x != stock for x in str(value).split()):
            return f"not named (its {key} is {value}, not the stock {stock})"
    return None


def name_of(said):
    """A mod's "name version" as telemetry tells it: one line, no commas (they part tags)."""
    return " ".join(str(said).replace(",", " ").split())[:80]


def tag():
    """The options that tag a program of the lab with the mod it is run for (OPENBC_MOD, as
    run.json takes it), none for the stock game."""
    name = name_of(os.environ.get("OPENBC_MOD", ""))
    return ["--telemetry-tag", "mod=" + name] if name else []
