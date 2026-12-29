"""A bot seat is proven only by runs that hold something: python tests/test_bot_proof.py"""
import json
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import bot_proof  # noqa: E402
import group_judge  # noqa: E402


class BotProof(unittest.TestCase):
    def setUp(self):
        self.top = tempfile.TemporaryDirectory()
        self.addCleanup(self.top.cleanup)

    def runs(self, kind, valid, many=16):
        """Folders of made-up runs, the first `valid` of them good."""
        out = []
        for i in range(many):
            folder = os.path.join(self.top.name, f"{kind}{i}")
            os.mkdir(folder)
            with open(os.path.join(folder, "run.json"), "w", encoding="utf-8") as f:
                json.dump({"other": kind, "good": i < valid, "own": f"{kind}{i}"}, f)
            out.append(folder)
        return out

    def judge(self, client, bot):
        def values(folder):
            path = os.path.join(folder, "run.json")
            if not os.path.exists(path):
                return None
            with open(path, encoding="utf-8") as f:
                about = json.load(f)
            return ({"the run is valid": ("", "yes" if about["good"] else "no")},
                    dict(about, scene="s"), {})
        with mock.patch.object(bot_proof, "values", values):
            return bot_proof.judge(client, bot)

    def test_good_runs_match(self):
        verdict, lines = self.judge(self.runs("client", 16), self.runs("bot", 16))
        self.assertEqual(verdict, group_judge.MATCHED, lines)

    def test_without_the_starbase_nothing_is_matched(self):
        client, bot = self.runs("client", 16), self.runs("bot", 16)

        def blind(folder):
            own = {"the run is valid": ("", "yes")}
            if folder == bot[0]:
                own[group_judge.NO_BASE] = ("", "yes")
            return own, {"other": os.path.basename(folder).rstrip("0123456789"), "scene": "s"}, {}
        with mock.patch.object(bot_proof, "values", blind):
            verdict, lines = bot_proof.judge(client, bot)
        self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)
        self.assertIn(group_judge.NO_BASE, lines[-1])

    def test_invalid_on_both_sides(self):
        verdict, lines = self.judge(self.runs("client", 0), self.runs("bot", 0))
        self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)

    def test_invalid_clients_only(self):
        verdict, lines = self.judge(self.runs("client", 3), self.runs("bot", 16))
        self.assertEqual(verdict, group_judge.TOO_FEW, lines)

    def test_invalid_bots_are_never_matched(self):
        verdict, lines = self.judge(self.runs("client", 16), self.runs("bot", 0))
        self.assertNotEqual(verdict, group_judge.MATCHED, lines)

    def test_empty_folders_do_not_count(self):
        empty = [os.path.join(self.top.name, f"empty{i}") for i in range(12)]
        for folder in empty:
            os.mkdir(folder)
        with mock.patch.object(group_judge, "twice", lambda f: None):
            verdict, lines = self.judge(empty, self.runs("bot", 16))
        self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)

    def test_a_spoiled_run_has_no_values(self):
        about = {"scene": "s", "spoiled": "its game was ended from outside"}
        with mock.patch.object(bot_proof.grader, "load", lambda f: ([{}], about)):
            self.assertIsNone(bot_proof.values("anywhere"))

    def test_a_run_outside_its_limit_has_no_values(self):
        about = {"scene": "s", "speed": 4}
        with mock.patch.object(bot_proof.grader, "load", lambda f: ([{}], about)), \
                mock.patch.object(bot_proof.grader, "outside_limit", lambda a: "halted"):
            self.assertIsNone(bot_proof.values("anywhere"))

    def test_one_folder_twice(self):
        client, bot = self.runs("client", 16), self.runs("bot", 16)
        verdict, lines = self.judge(client + client[:1], bot)
        self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)
        self.assertIn("twice", lines[0])

    def test_one_recording_copied(self):
        client, bot = self.runs("client", 16), self.runs("bot", 16)
        copy = os.path.join(self.top.name, "copy")
        shutil.copytree(client[0], copy)
        verdict, lines = self.judge(client, bot + [copy])
        self.assertEqual(verdict, group_judge.NO_COMPARISON, lines)
        self.assertIn("twice", lines[0])


if __name__ == "__main__":
    done = unittest.main(exit=False).result
    bad = len(done.failures) + len(done.errors)
    print(f"{done.testsRun - bad}/{done.testsRun} passed")
    sys.exit(1 if bad else 0)
