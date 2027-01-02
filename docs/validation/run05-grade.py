"""What each RUN-05 run ended with: python docs/validation/run05-grade.py FOLDER"""
import glob
import json
import os
import re
import sys

for d in sorted(glob.glob(os.path.join(sys.argv[1], "*-client"))):
    if not os.path.exists(os.path.join(d, "run.json")):
        continue
    run = json.load(open(os.path.join(d, "run.json")))
    steps = json.load(open(os.path.join(d, "steps.json")))
    by = {s["what"]: s for s in steps}
    name = re.sub(r"^.*?-run05|-client$", "", os.path.basename(d))
    bad = [f"{s['what']}={s['answer']}" for s in steps
           if s["answer"] not in ("done", "over", "ordered", "sent", "lost")]
    if run.get("games crashed") or run.get("games hung"):
        bad.append(f"crashed={run.get('games crashed')} hung={run.get('games hung')}")
    end = by.get("fight until the round is over") or by.get("until the round is over")
    chat, again, last = by.get("chat after the round"), by.get("restart"), steps[-1]
    print(name, "BAD " + "; ".join(bad) if bad else "")
    for who in ("alpha", "beta"):
        if not (end and chat and again):
            break
        heard = sum(1 for m in chat[who]["messages"] if str(m).startswith("44") or "44" in str(m)[:6])
        print(f"   {who}: end [{end[who]['state']}] {end[who]['scores']} | chat {heard} | "
              f"new [{again[who]['state']}] {again[who]['scores']} ships {sorted(again[who]['ships'])} | "
              f"last {last[who]['scores']}")
