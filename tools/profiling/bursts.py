#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Finds the stretches a thread stayed busy, from perf's samples.

A stall is a burst, not an average: a thread at 3 % of a core can still
hold one frame for 40 ms. This reads the samples of one thread (perf
script with the time and the call stack) and joins those closer than
--gap-ms into one stretch; every stretch of --min-ms or more is printed,
longest first, with the functions matching --match that were on its
stacks most often.

The user, 2026-12-14: "Principalmente os engasgos que o app da".

Usage:
  perf record -F 499 -g --call-graph dwarf -p PID -o run.data -- sleep 30
  perf script -i run.data --tid PID -F time,ip,sym,dso > gui.txt
  bursts.py gui.txt --match 'owl::'
"""
import argparse
import collections
import re


def read_samples(path):
    """[(time in seconds, [frame lines])] in perf script's order."""
    samples = []
    current = None
    for line in open(path):
        if not line.strip():
            if current:
                samples.append(current)
            current = None
            continue
        header = re.match(r"\s*(\d+\.\d+):\s*$", line)
        if header:
            current = (float(header.group(1)), [])
        elif current is not None:
            current[1].append(line.strip())
    if current:
        samples.append(current)
    return samples


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("script", help="perf script -F time,ip,sym,dso output")
    ap.add_argument("--gap-ms", type=float, default=6,
                    help="samples closer than this are one stretch (about "
                         "three sample periods: 6 ms at 499 Hz)")
    ap.add_argument("--min-ms", type=float, default=16,
                    help="the shortest stretch shown (a 60 Hz frame)")
    ap.add_argument("--match", default=".",
                    help="a regex for the frames worth naming")
    ap.add_argument("--top", type=int, default=12)
    args = ap.parse_args()
    match = re.compile(args.match)

    samples = read_samples(args.script)
    if not samples:
        print("no samples")
        return
    stretches = []
    start = previous = None
    members = []
    for when, stack in samples:
        if previous is not None and when - previous < args.gap_ms / 1000:
            members.append(stack)
        else:
            if members and (previous - start) * 1000 >= args.min_ms:
                stretches.append((previous - start, start, members))
            start, members = when, [stack]
        previous = when
    if members and (previous - start) * 1000 >= args.min_ms:
        stretches.append((previous - start, start, members))

    first = samples[0][0]
    print(f"{len(samples)} samples; {len(stretches)} stretches of "
          f"{args.min_ms:g} ms or more")
    for length, start, members in sorted(stretches, reverse=True)[:args.top]:
        names = collections.Counter()
        for stack in members:
            seen = set()
            for frame in stack:
                if not match.search(frame):
                    continue
                # "<address> <symbol> (<dso>)": the symbol.
                name = re.sub(r"^[0-9a-f]+ ", "", frame).rsplit(" (", 1)[0]
                if name not in seen:
                    seen.add(name)
                    names[name[:100]] += 1
        print(f"\n{length * 1000:.0f} ms at +{start - first:.1f} s "
              f"({len(members)} samples)")
        for name, n in names.most_common(6):
            print(f"   {n:4} {name}")


if __name__ == "__main__":
    main()
