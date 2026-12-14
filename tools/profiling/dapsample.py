#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
"""Samples a running program's call stacks through lldb-dap.

Attaches to PID with the Debug Adapter Protocol, then, for --seconds,
pauses the program every --interval seconds, records the stacks of the
threads asked for (function, file and line, from the debug info) and lets
it go on. One JSON line per (pause, thread) goes to --out; dapreport.py
reads them.

A pause stops every thread for as long as the stacks take to read (about
0.1 s for five threads), so the program runs slower while sampled: this
says where the time goes, not how long things take. perf (bursts.py) says
how long.

The user, 2026-12-14: "Compila em modo debug com simbolos e grava callstack
com lldb-dap".

Usage:
  dapsample.py PID PROGRAM --out stacks.jsonl [--seconds 25]
               [--interval 0.03] [--threads main,thumbs,QSGRenderThread]
"""
import argparse
import collections
import json
import subprocess
import sys
import threading
import time


class Dap:
    """A Debug Adapter Protocol client over the adapter's stdin and stdout."""

    def __init__(self, adapter, verbose=False):
        self.proc = subprocess.Popen([adapter], stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE)
        self.verbose = verbose
        self.seq = 0
        self.responses = {}
        self.events = collections.deque()
        self.cv = threading.Condition()
        threading.Thread(target=self._reader, daemon=True).start()

    def _reader(self):
        out = self.proc.stdout
        while True:
            length = None
            while True:  # The headers, up to the empty line.
                line = out.readline()
                if not line:
                    return
                line = line.strip()
                if not line:
                    break
                if line.lower().startswith(b"content-length:"):
                    length = int(line.split(b":")[1])
            msg = json.loads(out.read(length))
            with self.cv:
                if msg.get("type") == "response":
                    self.responses[msg["request_seq"]] = msg
                elif msg.get("type") == "event":
                    if self.verbose and msg.get("event") not in ("output",
                                                                 "module"):
                        print("<-", msg.get("event"), file=sys.stderr)
                    self.events.append(msg)
                self.cv.notify_all()

    def send(self, command, arguments=None):
        """Sends a request; returns its seq, for response()."""
        if self.verbose:
            print("->", command, file=sys.stderr)
        self.seq += 1
        body = json.dumps({"seq": self.seq, "type": "request",
                           "command": command,
                           "arguments": arguments or {}}).encode()
        self.proc.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.proc.stdin.flush()
        return self.seq

    def response(self, seq, timeout=300):
        """The body of request seq's answer; raises if it failed."""
        with self.cv:
            if not self.cv.wait_for(lambda: seq in self.responses, timeout):
                raise TimeoutError(seq)
            msg = self.responses.pop(seq)
        if not msg.get("success"):
            raise RuntimeError(
                f"{msg.get('command')}: {msg.get('message')} {msg.get('body')}")
        return msg.get("body") or {}

    def request(self, command, arguments=None, timeout=30):
        return self.response(self.send(command, arguments), timeout)

    def wait_event(self, name, timeout=30):
        deadline = time.monotonic() + timeout
        with self.cv:
            while True:
                for i, ev in enumerate(self.events):
                    if ev.get("event") == name:
                        del self.events[i]
                        return ev
                left = deadline - time.monotonic()
                if left <= 0 or not self.cv.wait(left):
                    raise TimeoutError(name)


def resume(dap, thread_id):
    """Lets the program go; lldb-dap 23 already did after an attach."""
    try:
        dap.request("continue", {"threadId": thread_id})
    except RuntimeError as error:
        if "notStopped" not in str(error):
            raise


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("pid", type=int)
    ap.add_argument("program", help="the executable, for its debug info")
    ap.add_argument("--adapter", default="lldb-dap-23")
    ap.add_argument("--seconds", type=float, default=25)
    ap.add_argument("--interval", type=float, default=0.05,
                    help="seconds between pauses")
    ap.add_argument("--levels", type=int, default=60, help="frames per stack")
    ap.add_argument("--threads", default="",
                    help="names to keep, comma separated; 'main' is the "
                         "thread whose id is the pid; all when empty")
    ap.add_argument("--out", required=True)
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()
    keep = set(filter(None, args.threads.split(",")))

    dap = Dap(args.adapter, args.verbose)
    dap.request("initialize", {"adapterID": "lldb-dap", "clientID": "sampler",
                               "linesStartAt1": True, "columnsStartAt1": True,
                               "pathFormat": "path"})
    # DAP: attach is answered only after configurationDone, which goes after
    # the "initialized" event.
    attach = dap.send("attach", {"pid": args.pid, "program": args.program})
    dap.wait_event("initialized", timeout=300)
    dap.request("configurationDone")
    dap.response(attach)
    try:
        dap.wait_event("stopped", timeout=3)
    except TimeoutError:
        pass
    threads = dap.request("threads")["threads"]
    resume(dap, threads[0]["id"])

    samples = 0
    pauses_ms = []
    end = time.monotonic() + args.seconds
    with open(args.out, "w") as out:
        while time.monotonic() < end:
            time.sleep(args.interval)
            start = time.monotonic()
            dap.request("pause", {"threadId": threads[0]["id"]})
            dap.wait_event("stopped")
            threads = dap.request("threads")["threads"]
            for thread in threads:
                main_thread = thread["id"] == args.pid
                if keep and not (main_thread and "main" in keep) \
                        and (main_thread or thread["name"] not in keep):
                    continue
                frames = dap.request("stackTrace", {
                    "threadId": thread["id"],
                    "levels": args.levels})["stackFrames"]
                out.write(json.dumps({
                    "sample": samples, "tid": thread["id"],
                    "thread": thread["name"],
                    "frames": [{"name": f["name"],
                                "file": (f.get("source") or {}).get("path"),
                                "line": f.get("line")} for f in frames],
                }) + "\n")
            resume(dap, threads[0]["id"])
            pauses_ms.append((time.monotonic() - start) * 1000)
            samples += 1
    dap.request("disconnect", {"terminateDebuggee": False})
    if pauses_ms:
        median = sorted(pauses_ms)[len(pauses_ms) // 2]
        print(f"{samples} samples; a pause took {median:.0f} ms (median)",
              file=sys.stderr)


if __name__ == "__main__":
    main()
