#!/usr/bin/env python3
"""The messages of a packet are told apart, also around the one-byte "nothing"."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import read_trace                                            # noqa: E402

ACK = b"\x01\x05\x00\x00"
CHAT = b"\x32\x05\x00\x2c\x01"                               # not numbered: [32][length:2][body]
WHO = b"\x00\x05\xc0\x00\x00"


def main():
    results = []
    for name, messages, want in (
            ("nothing, alone", [b"\x02"], [(2, b"")]),
            ("nothing, last", [CHAT, b"\x02"], [(0x32, b"\x2c\x01"), (2, b"")]),
            ("nothing, in the middle", [WHO, b"\x02", CHAT],
             [(0, b"\xc0\x00\x00"), (2, b""), (0x32, b"\x2c\x01")]),
            ("an acknowledgement is passed over", [ACK, b"\x02"], [(2, b"")])):
        packet = bytes([1, len(messages)]) + b"".join(messages)
        got = [(kind, body) for kind, _, _, _, body in read_trace.parts(packet)]
        results.append(got == want)
        print("ok  " if results[-1] else f"FAIL {got}", name)
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
