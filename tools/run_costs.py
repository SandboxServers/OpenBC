#!/usr/bin/env python3
"""What one flight costs this PC, per class: drawn, undrawn, accelerated. Windows only.

    python tools/run_costs.py sample FILE --minutes 30     watches the flights of anybody
    python tools/run_costs.py report FILE                  adds them up

A flight is a stock_controls.py process and everything it started. Sampling asks Windows
for the processes every few seconds and touches nothing. Its class is read from the run's
own run.json, so a flight counts only once it has ended with one. Processor time of a
program that ends between two samples is lost after its last sample, so the figures are a
little low. The card's share is the busiest engine each of its programs used.
"""
import argparse
import collections
import json
import os
import statistics
import subprocess
import sys

SCRIPT = r"""
$until = (Get-Date).AddMinutes(%d)
$gpuat = 0
while ((Get-Date) -lt $until) {
  $p = Get-CimInstance Win32_Process | ForEach-Object {
    ,@($_.ProcessId, $_.ParentProcessId, ($_.KernelModeTime + $_.UserModeTime),
       $_.PrivatePageCount, $_.WorkingSetSize, $_.WriteTransferCount,
       $(if ($_.CommandLine -match 'stock_controls\.py') { $_.CommandLine } else { '' })) }
  $g = @{}
  if (([DateTimeOffset]::Now.ToUnixTimeSeconds() - $gpuat) -ge 30) {
    $gpuat = [DateTimeOffset]::Now.ToUnixTimeSeconds()
    try { (Get-Counter '\GPU Engine(*)\Utilization Percentage' -ErrorAction Stop).CounterSamples |
      Where-Object CookedValue -gt 0 | ForEach-Object {
        if ($_.InstanceName -match 'pid_(\d+)') {
          if ($_.CookedValue -gt $g[$Matches[1]]) { $g[$Matches[1]] = $_.CookedValue } } } } catch {}
  } else { $g = $null }
  $os = Get-CimInstance Win32_OperatingSystem
  $cpu = (Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'").PercentProcessorTime
  $disk = Get-CimInstance Win32_PerfFormattedData_PerfDisk_LogicalDisk |
    Where-Object { $_.Name -in 'B:','C:' } | ForEach-Object { ,@($_.Name, $_.AvgDiskQueueLength) }
  @{ t = [DateTimeOffset]::Now.ToUnixTimeMilliseconds() / 1000.0; p = @($p); g = $g;
     free = $os.FreePhysicalMemory * 1KB; cpu = $cpu; disk = @($disk) } |
    ConvertTo-Json -Depth 4 -Compress
  [Console]::Out.Flush()
  Start-Sleep -Seconds 3
}
"""


def option(words, name):
    return words[words.index(name) + 1].strip('"') if name in words else None


def flights(path):
    """{out folder: facts}, and the whole PC's samples."""
    out, pc, seen = {}, [], {}
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        for line in f:
            if not line.startswith("{"):
                continue
            s = json.loads(line)
            children = collections.defaultdict(list)
            rows = {r[0]: r for r in s["p"]}
            for r in s["p"]:
                children[r[1]].append(r[0])
            drawn = 0
            for pid, r in rows.items():
                folder = option(r[6].split(), "--out") if r[6] else None
                if not folder:
                    continue
                tree, todo = [], [pid]
                while todo:
                    one = todo.pop()
                    tree.append(one)
                    todo += children.get(one, [])
                folder = os.path.normpath(folder)
                x = out.setdefault(folder, {"first": s["t"], "cpu": {}, "wrote": {},
                                            "mem": [], "card": [], "beside": []})
                x["last"] = s["t"]
                x["beside"].append(sum(1 for o in rows.values() if "--out" in o[6]))
                x["mem"].append(sum(rows[p][3] for p in tree))
                for p in tree:
                    x["cpu"][p] = max(x["cpu"].get(p, 0), rows[p][2] / 1e7)
                    x["wrote"][p] = max(x["wrote"].get(p, 0), rows[p][5])
                if s.get("g") is not None:
                    x["card"].append(sum(s["g"].get(str(p), 0) for p in tree))
                drawn += 1
            pc.append((s["t"], drawn, s["cpu"], s["free"], dict((s.get("disk") or []))))
    return out, pc


def klass(folder):
    path = os.path.join(folder, "run.json")
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as f:
        about = json.load(f)
    if not about.get("no_draw"):
        return "drawn"
    speed = about.get("speed")
    return f"undrawn x{speed}" if speed else "undrawn x1"


def report(path):
    found, pc = flights(path)
    by = collections.defaultdict(list)
    began = pc[0][0] if pc else 0
    for folder, x in found.items():
        k = klass(folder)
        # Only flights seen from start to end: the first and last samples cut some.
        if not k or x["first"] - began < 6 or pc[-1][0] - x["last"] < 6:
            continue
        seconds = x["last"] - x["first"]
        by[k].append({"seconds": seconds, "cpu": sum(x["cpu"].values()),
                      "cores": sum(x["cpu"].values()) / max(seconds, 1),
                      "mem": max(x["mem"]) / 1e6,
                      "card": statistics.mean(x["card"]) if x["card"] else 0,
                      "disk": sum(os.path.getsize(os.path.join(folder, n))
                                  for n in os.listdir(folder)) / 1e6})
    print("class | flights | seconds | processor s | cores | memory MB (peak) | card % | "
          "recording MB   (medians)")
    for k, rows in sorted(by.items()):
        m = {key: statistics.median(r[key] for r in rows) for key in rows[0]}
        print(f"{k} | {len(rows)} | {m['seconds']:.0f} | {m['cpu']:.1f} | {m['cores']:.2f} | "
              f"{m['mem']:.0f} | {m['card']:.1f} | {m['disk']:.2f}")
    if pc:
        print(f"the PC over {(pc[-1][0] - began) / 60:.0f} min: flights at once median "
              f"{statistics.median(r[1] for r in pc)}, most {max(r[1] for r in pc)}; processor "
              f"median {statistics.median(r[2] for r in pc)} %, most {max(r[2] for r in pc)} %; "
              f"least memory free {min(r[3] for r in pc) / 1e9:.1f} GB; longest disk queue "
              + ", ".join(f"{d} {max(r[4].get(d, 0) for r in pc)}" for d in ("B:", "C:")))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("do", choices=("sample", "report"))
    ap.add_argument("file")
    ap.add_argument("--minutes", type=int, default=30)
    a = ap.parse_args()
    if a.do == "report":
        report(a.file)
        return 0
    with open(a.file, "a", encoding="utf-8") as f:
        return subprocess.run(["pwsh", "-NoProfile", "-NonInteractive", "-Command",
                               SCRIPT % a.minutes], stdout=f, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
