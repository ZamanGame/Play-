#!/usr/bin/env python3
"""Pull the diagnostics reports and line up the core's frame fingerprints.

  fpfetch.py                  list every session that has framefp lines
  fpfetch.py --compare A B    compare the fingerprint sets of two sessions

A session is printed as: <index> <version> <game> <n samples> <first hash>.
The self-test is `--compare` of two sessions on the SAME build version: if the
hashes do not line up, frames are not deterministic and no A/B result is valid.
"""

import argparse
import json
import os
import re
import subprocess
import sys

ENDPOINT = "https://zamangames-diagnostics.zamangames-eg.workers.dev/v1/reports?last=50"
TOKEN_FILE = "/home/sandbox/.vault/zaman-diagnostics-read-token-e3875a/password"


def fetch():
    token = open(TOKEN_FILE).read().strip()
    out = subprocess.run(
        ["curl", "-s", "-m", "60", "-H", f"Authorization: Bearer {token}", ENDPOINT],
        check=True, capture_output=True,
    ).stdout
    return json.loads(out)


def sessions(doc):
    """One entry per report that carries framefp lines, oldest last as the API returns them."""
    seen = set()
    out = []
    for r in doc.get("reports", []):
        tail = r.get("log_tail") or ""
        fps = {}
        for line in tail.split("\n"):
            m = re.search(r"framefp idx=(\d+) h=([0-9a-f]{16})", line)
            if m:
                fps[int(m.group(1))] = m.group(2)
        if not fps:
            continue
        key = (r.get("version"), tuple(sorted(fps.items())))
        if key in seen:
            continue
        seen.add(key)
        out.append({
            "version": r.get("version") or r.get("app"),
            "game": r.get("game_file"),
            "at": r.get("at"),
            "fps": fps,
        })
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compare", nargs=2, type=int, metavar=("A", "B"))
    args = ap.parse_args()

    ss = sessions(fetch())
    if not ss:
        print("no framefp lines in the last 50 reports")
        return 0

    if not args.compare:
        for i, s in enumerate(ss):
            first = s["fps"][min(s["fps"])] if s["fps"] else "-"
            print(f"{i:>2}  {s['version']:<16} {str(s['game'])[:22]:<22} "
                  f"samples={len(s['fps']):<3} first={first}")
        return 0

    a, b = ss[args.compare[0]], ss[args.compare[1]]
    print(f"A: {a['version']} {a['game']} samples={len(a['fps'])}")
    print(f"B: {b['version']} {b['game']} samples={len(b['fps'])}")
    if a["version"] != b["version"]:
        print("NOTE: different build versions; a mismatch here is expected and proves nothing")
    common = sorted(set(a["fps"]) & set(b["fps"]))
    if not common:
        print("no common frame indices")
        return 1
    same = [i for i in common if a["fps"][i] == b["fps"][i]]
    print(f"common frames: {len(common)}, identical: {len(same)}")
    for i in common:
        flag = "ok " if a["fps"][i] == b["fps"][i] else "DIFF"
        print(f"  {flag} idx={i:<5} A={a['fps'][i]} B={b['fps'][i]}")
    return 0 if len(same) == len(common) else 1


if __name__ == "__main__":
    sys.exit(main())
