# Profiling tools

Three scripts for finding what holds a program's threads, made while looking
for the OwlView's stalls (2026-12-14). They need only Python 3; the programs
they read are perf and lldb-dap (LLVM 23: `lldb-dap-23`).

| Script | Reads | Answers |
|---|---|---|
| `bursts.py` | `perf script` of one thread | How long the thread stayed busy without a break, and in which functions. |
| `dapsample.py` | a running program, through lldb-dap | The stacks of the threads asked for, with file and line, a few times a second. |
| `dapreport.py` | `dapsample.py`'s output | Per thread: how often it waited, where in the program's own code, and what it ran when busy. |

## Stalls: perf and `bursts.py`

A stall is a burst, not an average: a GUI thread at 3 % of a core can still
hold one frame for 40 ms. Record the program while it does the thing that
stutters, then look for stretches of a frame or more:

```sh
perf record -F 499 -g --call-graph dwarf,16384 -p "$PID" -o run.data -- sleep 30
perf script -i run.data --tid "$PID" -F time,ip,sym,dso > gui.txt
tools/profiling/bursts.py gui.txt --match 'owl::'
```

A build with debug info (RelWithDebInfo) is enough. `--gap-ms` joins samples
into one stretch (6 ms is three periods at 499 Hz), and `--min-ms` (16, one
60 Hz frame) is the shortest stretch shown.

## Stacks with lines: `dapsample.py` and `dapreport.py`

On a Debug build (`-g -O0 -fno-omit-frame-pointer`), lldb-dap gives each frame
its file and line:

```sh
tools/profiling/dapsample.py "$PID" path/to/program --seconds 25 --interval 0.03 \
    --threads main,thumbs,QSGRenderThread --out stacks.jsonl
tools/profiling/dapreport.py stacks.jsonl "$PID" --source path/to/project/src
```

`main` is the thread whose id is the pid. Each pause stops every thread for as
long as the stacks take to read (about 0.1 s for five threads), so the program
runs slower while it is sampled: the stacks say where the time goes, and perf
says how long it takes. The program goes on running after the sampler
detaches.

lldb-dap 23 answers `attach` only after `configurationDone`, and lets the
program run by itself after it; `dapsample.py` follows that order.
