"""The clock of the games under test, which may run faster than the PC's.

OPENBC_GAME_SPEED=N has every second last N seconds for the games, our server and our
bots (all started through the launcher, see steady_clock/clock_dll.c), and for the
runner that orders them about and times what they report. It needs games that draw
nothing (OPENBC_NO_DRAW), which hand over N times as many pictures, so that each
still covers the same game time. Importing this sets the start of the game's clock
for every program started from here."""
import os
import time

SPEED = int(os.environ.get("OPENBC_GAME_SPEED") or 1)
if SPEED != 1:
    os.environ.setdefault("OPENBC_GAME_EPOCH", str(int(time.time() * 1000)))
EPOCH = int(os.environ.get("OPENBC_GAME_EPOCH") or 0) / 1000


def now():
    """time.time() as the games have it."""
    real = time.time()
    return real if SPEED == 1 else EPOCH + (real - EPOCH) * SPEED


def sleep(seconds):
    """Sleep for that much of the games' time."""
    time.sleep(seconds / SPEED)
