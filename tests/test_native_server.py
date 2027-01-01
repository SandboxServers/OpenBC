"""tools/native_server.py: the Linux server beside games under Wine.

The script it writes is run by a real shell where there is one; elsewhere only what is
written and what is read back are tried."""
import os
import subprocess
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import native_server  # noqa: E402

FAKE = """#!/bin/sh
trap 'echo stopped; exit 0' TERM INT
echo "options: $*"
while :; do
  sleep 1 &
  wait $!
done
"""


def sh(script):
    subprocess.Popen(["/bin/sh", script])


class NativeServer(unittest.TestCase):
    def build(self, folder, *files):
        os.makedirs(os.path.join(folder, "data"))
        for name in files:
            with open(os.path.join(folder, name), "w", encoding="ascii", newline="\n") as f:
                f.write(FAKE)

    def test_only_a_build_that_asks(self):
        with tempfile.TemporaryDirectory() as folder:
            self.build(folder, "openbc-server")
            self.assertIsNone(native_server.wanted(folder, True))
            open(os.path.join(folder, "data", "server.native"), "w").close()
            self.assertTrue(native_server.wanted(folder, True).endswith("openbc-server"))
            with self.assertRaises(SystemExit):
                native_server.wanted(folder, False)
            os.remove(os.path.join(folder, "openbc-server"))
            with self.assertRaises(SystemExit):
                native_server.wanted(folder, True)

    def test_paths_in_options(self):
        unix = lambda path: "/z/" + path[3:].replace("\\", "/")
        self.assertEqual(native_server.argument("C:\\a\\b.log", unix), "/z/a/b.log")
        self.assertEqual(native_server.argument("file:C:\\a\\t.zst", unix), "file:/z/a/t.zst")
        self.assertEqual(native_server.argument("--port", unix), "--port")
        self.assertEqual(native_server.argument("Multiplayer.Episode", unix),
                         "Multiplayer.Episode")

    def test_the_script(self):
        with tempfile.TemporaryDirectory() as folder:
            def run(script):
                with open(os.path.join(folder, "server.pid"), "w") as f:
                    f.write("123\n")
            server = native_server.Server("/b/openbc-server", ["-p", "1 2"], "/o/out", folder,
                                          "/root dir", unix=lambda p: p, run=run)
            with open(os.path.join(folder, "server.sh"), encoding="utf-8") as f:
                text = f.read()
            self.assertIn("cd '/root dir'", text)
            self.assertIn("-p '1 2' > /o/out 2>&1 &", text)
            self.assertEqual(server.pid, 123)
            self.assertIsNone(server.poll())
            with self.assertRaises(subprocess.TimeoutExpired):
                server.wait(0.2)
            with open(server.done_file, "w") as f:
                f.write("0\n")
            self.assertEqual(server.wait(1), 0)
            self.assertEqual(server.stop(1), "asked")

    @unittest.skipIf(os.name == "nt", "needs /bin/sh")
    def test_started_and_stopped_by_a_real_shell(self):
        with tempfile.TemporaryDirectory() as folder:
            self.build(folder, "openbc-server")
            out = os.path.join(folder, "server.out")
            server = native_server.Server(os.path.join(folder, "openbc-server"), ["-p", "22101"],
                                          out, folder, folder, unix=lambda p: p, run=sh)
            self.assertIsNone(server.poll())
            for _ in range(50):
                if os.path.getsize(out) > 0:
                    break
                time.sleep(0.02)
            self.assertEqual(server.stop(10), "asked")
            self.assertEqual(server.poll(), 0)
            with open(out) as f:
                self.assertEqual(f.read().split("\n")[:2], ["options: -p 22101", "stopped"])

    @unittest.skipIf(os.name == "nt", "needs /bin/sh")
    def test_a_stop_from_elsewhere_is_not_success(self):
        FAKE_FAIL = """#!/bin/sh
echo "options: $*"
while :; do sleep 1 & wait $!; done
"""
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "openbc-server")
            with open(path, "w", encoding="ascii", newline="\n") as f:
                f.write(FAKE_FAIL)
            out = os.path.join(folder, "server.out")
            server = native_server.Server(path, ["-p", "22102"], out, folder, folder,
                                          unix=lambda p: p, run=sh)
            for _ in range(50):
                if os.path.getsize(out) > 0:
                    break
                time.sleep(0.02)
            os.kill(server.pid, 15)
            self.assertEqual(server.wait(10), 143)
            self.assertFalse(os.path.exists(server.asked_file))


if __name__ == "__main__":
    result = unittest.main(exit=False).result
    good = result.testsRun - len(result.failures) - len(result.errors)
    print(f"{good}/{result.testsRun} passed")
    raise SystemExit(not result.wasSuccessful())
