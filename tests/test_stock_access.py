#!/usr/bin/env python3
"""A run of the door scenes that cannot start leaves no ban list behind, with no game."""
import argparse
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import stock_access                                          # noqa: E402
import stock_lab                                             # noqa: E402


def main():
    def fails(*_, **__):
        raise OSError("no game here")

    real, stock_lab.dedi = stock_lab.dedi, fails
    results = []
    try:
        with tempfile.TemporaryDirectory() as folder:
            os.mkdir(os.path.join(folder, "dedi"))
            a = argparse.Namespace(out=os.path.join(folder, "out"), port=22101, lane=0,
                                   lab=folder, launcher=None, server="stock", scene="ban")
            listed = os.path.join(folder, "dedi", "banlist.txt")
            for attempt in ("a start that fails says so", "and a second one gets as far"):
                try:
                    with stock_access.Door(a, 3):
                        pass
                    came = "started"
                except OSError:
                    came = "no game"
                except SystemExit:
                    came = "refused"
                results.append(came == "no game" and not os.path.exists(listed))
                print("ok  " if results[-1] else f"FAIL ({came})", attempt)
                a.out += "-again"

            class Game:                 # one that is interrupted while it starts
                open = False

                def __enter__(self):
                    Game.open = True
                    return self

                def __exit__(self, *_):
                    Game.open = False

                def state(self, *_):
                    raise KeyboardInterrupt

            stock_lab.dedi = lambda *_, **__: Game()
            try:
                with stock_access.Door(a, 3):
                    came = "started"
            except KeyboardInterrupt:
                came = "interrupted"
            results.append(came == "interrupted" and not Game.open
                           and not os.path.exists(listed))
            print("ok  " if results[-1] else f"FAIL ({came}, {Game.open})",
                  "an interrupted start closes its game")
    finally:
        stock_lab.dedi = real
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
