#!/usr/bin/env python3
"""The scenes of the lab: what is done, what has to happen, and how it is graded.

A new scene gets a file of its own, docs/validation/scenes/NAME.json, holding the list of
its versions, so that two branches that add a scene do not collide. The scenes from before
are in docs/validation/scenes.json and stay there. A name is in one of the two, never both.

Each scene is a list of its versions, the newest last. A version that has been run is not
changed any more: add another one. "SCENE VERSION MARK" names one, and the mark, made from
its contents, gives away a change.

A step has what is done ("do"), how many seconds to watch, the answer the order must get,
what has to be the same on both servers ("look") and what must have happened ("events").
  look: gear (settings), scores, messages, hurt (health, and which shields fell), place
    (each player's ship is seen where its own game has it), lost (which ships are there),
    round (whether it is over), players (who is in the game, and their numbers)
  events, against the step before:
    NAME hull falls|holds          NAME shield N falls|holds
    NAME kills|deaths +N           NAME points rise|fall
    NAME here|gone                 NAME hears|misses MESSAGE_TYPE
    NAME new ship|alive|moves      round over|on
    NAME SETTING=VALUE or NAME power[N]=VALUE, on that player's own screen
Tolerances are points of a percentage for hull and shields, and points of the score.
A step may name measured numbers as "groups" (so far "points"): the original's fall in
groups there, and being like a run of any group will do once each was seen twice.
"""
import glob
import hashlib
import json
import os

DOCS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "docs", "validation")


def files(docs=DOCS):
    """Every file the scenes are in: scenes.json first, then those with a file of their own."""
    return [os.path.join(docs, "scenes.json"), *sorted(glob.glob(os.path.join(docs, "scenes", "*.json")))]


def read(docs=DOCS):
    """The scenes by name, and the names that are both in scenes.json and in a file of
    their own (scenes.json's is taken; validation.py reports them)."""
    shared, *own = files(docs)
    with open(shared, encoding="utf-8") as f:
        scenes = json.load(f)
    twice = []
    for path in own:
        name = os.path.splitext(os.path.basename(path))[0]
        if name in scenes:
            twice.append(name)
            continue
        with open(path, encoding="utf-8") as f:
            scenes[name] = json.load(f)
    return scenes, twice


SCENES, TWICE = read()


def name_of(scene, version):
    """How runs and records refer to a version of a scene."""
    mark = hashlib.sha256(json.dumps(version, sort_keys=True).encode()).hexdigest()[:8]
    return f"{scene} {version['version']} {mark}"


def shared_addresses(version):
    """Why this scene cannot be flown: two who are in the game on one address. An original
    server tells players apart by their address alone, so they throw each other out, and
    it may crash. Alpha is on 127.0.0.1, Beta (and who knocks) on .2, a Gamma game on .3;
    "crowd" and "captains" take one address a bot, from .3 or the one the crowd names on.
    A crowd's addresses are free again after a step "wait for the bot(s) to go". A scene
    flown on ours only, which tells games apart by address and port, may say "kill frees
    address": a killed player's address can then be asked from."""
    seats = {"Alpha": 1, "Beta": 2, "Gamma": 3}
    held = {seats[who]: who for who in version["players"]}      # who has which address
    crowds, wrong = set(), []

    def take(who, first, count=1):
        for n in range(first, first + count):
            if n in held and (held[n] != who or who not in seats):
                wrong.append(f"127.0.0.{n}: {held[n]} and {who}")
            held[n] = who

    for step in version["steps"]:
        words = step["do"].split()
        if words[0] == "crowd":     # crowd COUNT SECONDS [SHIP X,Y,Z [TEAM NAME FROM]]
            first = int(words[7].rsplit(".", 1)[1]) if len(words) > 7 else 3
            take(step["do"], first, int(words[1]))
            crowds.add(step["do"])
        elif words[0] == "captains":
            take(step["do"], 3, int(words[1]))
            crowds.add(step["do"])
        elif words[0] == "join" and words[1] in seats:
            take(words[1], seats[words[1]])
        elif (words[0] in ("leave", "drop", "close") or words[:2] == ["host", "boot"]
              or words[0] == "kill" and version.get("kill frees address")):
            held = {n: who for n, who in held.items() if who != words[-1]}
        elif step["do"].startswith("wait for the bot"):
            held = {n: who for n, who in held.items() if who not in crowds}
    return wrong


def find(name):
    """The version of a scene that a run or a record refers to."""
    for version in SCENES.get(name.partition(" ")[0], []):
        if name_of(name.partition(" ")[0], version) == name:
            return version
    raise ValueError(f"no scene {name!r} among the scenes, or it was changed since")
