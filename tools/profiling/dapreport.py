#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Sums up the stacks dapsample.py recorded, thread by thread.

For each thread: how many pauses found it waiting (poll, futex, a condition
variable), and, when it was waiting inside the program's own code, where;
then, when it was busy, the innermost function and the program's own
functions on the stack. The program's own frames are those whose file is
under --source (and not under a build folder).

Usage: dapreport.py stacks.jsonl PID --source /path/to/project/src
"""
import argparse
import collections
import json
import re

WAITING = re.compile(
    r"(__poll|ppoll|epoll_wait|futex|pthread_cond_(timed)?wait|g_poll|"
    r"^syscall$|__lll_lock_wait|nanosleep|^read$|__libc_read|"
    r"QWaitCondition::wait|__futex_abstimed_wait)")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("stacks")
    ap.add_argument("pid", type=int, help="its thread is shown as 'main'")
    ap.add_argument("--source", required=True,
                    help="the program's source folder")
    ap.add_argument("--top", type=int, default=8)
    args = ap.parse_args()
    root = args.source.rstrip("/") + "/"

    def own(frame):
        path = frame.get("file") or ""
        return path.startswith(root) and "/build/" not in path[len(root):]

    def where(frame):
        return f"{frame['name'][:80]} {frame['file'][len(root):]}:{frame['line']}"

    by_thread = collections.defaultdict(list)
    for line in open(args.stacks):
        row = json.loads(line)
        name = "main" if row["tid"] == args.pid else row["thread"]
        by_thread[name].append(row["frames"])

    for name, stacks in by_thread.items():
        waiting = [s for s in stacks if s and WAITING.search(s[0]["name"])]
        busy = [s for s in stacks if s and not WAITING.search(s[0]["name"])]
        print(f"\n== {name}: {len(stacks)} pauses, {len(waiting)} waiting "
              f"({100 * len(waiting) // max(1, len(stacks))}%)")
        inside = collections.Counter()
        for stack in waiting:
            frames = [f for f in stack if own(f)]
            if frames and frames[0]["name"] != "main":
                inside[f"{stack[0]['name'][:30]} <- {where(frames[0])}"] += 1
        if inside:
            print("  waiting inside the program:")
            for key, n in inside.most_common(args.top):
                print(f"   {n:4} {key}")
        if not busy:
            continue
        leaf = collections.Counter(s[0]["name"][:90] for s in busy)
        print("  busy, innermost function:")
        for key, n in leaf.most_common(args.top):
            print(f"   {n:4} {key}")
        on_stack = collections.Counter()
        for stack in busy:
            seen = set()
            for frame in stack:
                if own(frame) and frame["name"] not in seen:
                    seen.add(frame["name"])
                    on_stack[where(frame)] += 1
        if on_stack:
            print("  busy, the program's functions on the stack:")
            for key, n in on_stack.most_common(args.top):
                print(f"   {n:4} {key}")


if __name__ == "__main__":
    main()
