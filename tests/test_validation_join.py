"""tools/validation_join.py on a small repository: two branches that both add to the
records, one of which also gives runs.csv a new column."""
import json
import os
import subprocess
import sys
import tempfile
import unittest

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools",
                    "validation_join.py")
RUNS, CHECKS, SCENES = ("docs/validation/" + n for n in ("runs.csv", "checks.csv",
                                                         "scenes.json"))


def scenes(**of):
    return "{\n" + ",\n".join(f'  "{n}": {json.dumps(v)}' for n, v in of.items()) + "\n}\n"


class Join(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "t")
        self.git("config", "user.email", "t@example.invalid")
        self.git("config", "core.autocrlf", "false")
        self.git("config", "commit.gpgsign", "false")   # a signing user's key is not asked for
        self.put(**{RUNS: "case_id,variant,run_id,status\nA,,r1,Matched\n",
                    CHECKS: "id,status,evidence\nA,Open,Seen.\nB,Open,\n",
                    SCENES: scenes(one=[1])})
        self.commit("base")

    def git(self, *words):
        return subprocess.run(["git", "-C", self.root, *words], capture_output=True, text=True)

    def put(self, **files):
        for path, text in files.items():
            full = os.path.join(self.root, path)
            os.makedirs(os.path.dirname(full), exist_ok=True)
            with open(full, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)

    def read(self, path):
        with open(os.path.join(self.root, path), encoding="utf-8") as f:
            return f.read()

    def commit(self, message):
        self.git("add", "-A")
        self.assertEqual(self.git("commit", "-qm", message).returncode, 0)

    def merge(self, ours, theirs):
        self.git("checkout", "-q", "-b", "side")
        self.put(**theirs)
        self.commit("theirs")
        self.git("checkout", "-q", "main")
        self.put(**ours)
        self.commit("ours")
        self.git("merge", "--no-ff", "--no-commit", "side")
        return subprocess.run([sys.executable, TOOL, "--root", self.root],
                              capture_output=True, text=True)

    def test_both_sides_kept_once_and_a_new_column_does_not_double_the_table(self):
        done = self.merge(
            {RUNS: "case_id,variant,run_id,status\nA,,r1,Matched\nA,,r2,Matched\n",
             CHECKS: "id,status,evidence\nA,Open,Seen. Here too.\nB,Matched,\n",
             SCENES: scenes(one=[1], mine=[2])},
            {RUNS: "case_id,variant,run_id,status,screen\nA,,r1,Matched,drawn\n"
                   "B,,r3,Matched,undrawn\n",
             CHECKS: "id,status,evidence\nA,Open,Seen. And there.\nB,Open,\nC,Open,\n",
             SCENES: scenes(one=[1], yours=[3])})
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertEqual(self.read(RUNS),
                         "case_id,variant,run_id,status,screen\nA,,r1,Matched,drawn\n"
                         "A,,r2,Matched,\nB,,r3,Matched,undrawn\n")
        self.assertEqual(self.read(CHECKS),
                         "id,status,evidence\nA,Open,Seen. Here too. And there.\n"
                         "B,Matched,\nC,Open,\n")
        self.assertEqual(json.loads(self.read(SCENES)),
                         {"one": [1], "mine": [2], "yours": [3]})
        self.assertEqual(self.git("diff", "--name-only", "--diff-filter=U").stdout, "")

    def test_what_both_changed_is_named_and_fails(self):
        done = self.merge(
            {RUNS: "case_id,variant,run_id,status\nA,,r1,Different\n",
             CHECKS: "id,status,evidence\nA,Matched,Seen.\nB,Open,\n",
             SCENES: scenes(one=[2])},
            {RUNS: "case_id,variant,run_id,status\nA,,r1,Inconclusive\n",
             CHECKS: "id,status,evidence\nA,Different,Seen.\nB,Open,\n",
             SCENES: scenes(one=[3])})
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        for said in ("run A r1", "A, status", "scenes.json: one"):
            self.assertIn(said, done.stdout)

    def test_a_status_edit_on_one_side_keeps_the_screen_filled_on_the_other(self):
        done = self.merge(
            {RUNS: "case_id,variant,run_id,status\nA,,r1,Different\n"},
            {RUNS: "case_id,variant,run_id,status,screen\nA,,r1,Matched,undrawn\n"})
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertEqual(self.read(RUNS),
                         "case_id,variant,run_id,status,screen\nA,,r1,Different,undrawn\n")

    def test_two_different_screens_are_named(self):
        done = self.merge(
            {RUNS: "case_id,variant,run_id,status,screen\nA,,r1,Matched,drawn\n"},
            {RUNS: "case_id,variant,run_id,status,screen\nA,,r1,Matched,undrawn\n"})
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.assertIn("run A r1, screen: here 'drawn', there 'undrawn'", done.stdout)

    def test_a_run_edited_here_and_removed_there_is_named_and_kept(self):
        done = self.merge({RUNS: "case_id,variant,run_id,status\nA,,r1,Different\n"},
                          {RUNS: "case_id,variant,run_id,status\n"})
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.assertIn("run A r1 was changed here and removed there", done.stdout)
        self.assertIn("A,,r1,Different", self.read(RUNS))

    def test_a_run_removed_here_and_edited_there_is_named(self):
        done = self.merge({RUNS: "case_id,variant,run_id,status\n"},
                          {RUNS: "case_id,variant,run_id,status\nA,,r1,Different\n"})
        self.assertEqual(done.returncode, 1, done.stdout + done.stderr)
        self.assertIn("run A r1 was removed here and changed there", done.stdout)


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    raise SystemExit(bool(bad))
