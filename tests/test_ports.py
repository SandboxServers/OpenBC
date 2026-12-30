"""The ports of the C tests, which run side by side (tools/run_tests.py): each test claims
its own, and two claims of one port are found before anything runs."""
import os
import sys
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))

from run_tests import port_faults, port_sources  # noqa: E402

ONE = "/* ports: 29870-29881 */\n#define JF_PORT 29870\nstart(JF_PORT + 11);\n"
TWO = "/* ports: 29881-29889 */\n#define SD_PORT       29881\n"


class Ports(unittest.TestCase):
    def test_the_tests_in_the_tree_are_apart(self):
        sources = port_sources(os.path.join(ROOT, "tests"))
        self.assertGreater(len(sources), 30)
        self.assertEqual(port_faults(sources), [])

    def test_two_claims_of_one_port_are_named(self):
        self.assertEqual(port_faults({"a": ONE, "b": TWO}),
                         ["b and a both claim port 29881"])

    def test_an_offset_past_the_claim_is_named(self):
        short = ONE.replace("-29881", "-29880")
        self.assertEqual(port_faults({"a": short}),
                         ["a: JF_PORT + 11 is port 29881, which its first line does not claim"])

    def test_a_later_part_of_a_split_test_is_counted(self):
        self.assertEqual(port_faults({"a": "/* ports: 29570 */\n", "b": "/* ports: 29870 */\n"},
                                     parts={"a": 2}),
                         ["b and a both claim port 29870"])

    def test_a_test_that_opens_ports_has_to_claim_them(self):
        self.assertEqual(len(port_faults({"a": "test_server_start(&srv, 29000, m);"})), 1)


if __name__ == "__main__":
    ran = unittest.main(exit=False).result
    bad = len(ran.failures) + len(ran.errors)
    print(f"{ran.testsRun - bad}/{ran.testsRun} passed")
    raise SystemExit(bool(bad))
