"""Which flights a record names: python tests/test_flights_behind.py"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import flights_behind  # noqa: E402

FOUND = {f"{a}-{side}-client": ["p"] for side in ("stock", "ours")
         for a in ("te1-towhold", "te2-towhold", "rfm1-restartffa", "rfm2-restartffa", "z1-nebula")}


def main():
    results = []
    for text, want in (
            ("farm: fights-combat/TE[1-2]-towhold-stock-client and -ours-client",
             {n for n in FOUND if "towhold" in n}),
            ("lab: rfm1..2-restartffa-stock-client and -ours-client",
             {n for n in FOUND if "restart" in n}),
            ("lab: fights-x/z1-nebula-stock and -ours", {n for n in FOUND if "nebula" in n})):
        hits, missed = flights_behind.named(text, FOUND)
        results.append((text, hits == want and not missed, (sorted(hits), sorted(missed))))
    hits, missed = flights_behind.named("x: gone-ours-client", FOUND)
    results.append(("a folder that is not there is told", not hits and missed, (hits, missed)))
    with __import__("tempfile").TemporaryDirectory() as tmp:
        listing = os.path.join(tmp, "packets-audit.txt").replace("\\", "/")
        with open(listing, "w", encoding="utf-8") as f:
            f.write("z1-nebula-ours-client\ngone-ours-client\n")
        hits, missed = flights_behind.audited(f"listing {listing}", FOUND)
        results.append(("an audit's missing names are told",
                        hits == {"z1-nebula-ours-client"} and missed == {"gone-ours-client"},
                        (hits, missed)))
    for name, ok, found in results:
        print("ok  " if ok else "FAIL", name, "" if ok else found)
    good = sum(bool(ok) for _, ok, _ in results)
    print(f"{good}/{len(results)} passed")
    return 0 if good == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
