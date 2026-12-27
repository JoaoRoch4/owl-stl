# owl::qt-agent: how an agent drives a Qt Quick app

Asked by the user on 2026-12-27, after a test driven through the OwlView's
debug bridge failed: "vai ter que fazer uma api de interacao de agente na
stl". Approved the same day, Qt only: "começa só pelo Qt, pode seguir".

## Intent

An agent (Claude) should test by itself what the user tests today with a
finger: find what is on screen, tap it, drag it, scroll it, wait until it
stops, look at it, and read the app's state. It should work the same way in
every Qt Quick app of the user's: the OwlView, owl3d, and the terminal, editor
and IDE to come. Today this lives in the OwlView alone, mixed with what only
a player has.

### What failed on 2026-12-27

The user floated the OwlView `.debug` in a corner of the screen and asked
for the strip test ("conduz o teste da tira ... tenta rolar o scroll"):

1. **A tap by coordinates hit the wrong file.** Between reading the tree and
   tapping, the Home moved 81 dp, and the tap opened a screenshot instead of
   `aero1.jpg`.
2. **The bridge's drag didn't scroll the comic view.** The bridge answered
   `ok`, and the tree stayed the same. Its gestures are a fake mouse
   (`QTest::mousePress/Move/Release`, `DebugBridge::send`). It is not proven
   that this was the cause: the user was touching the app at the same time.
3. **The user's fingers and the agent's mixed.** About ten real touches came
   in the same seconds. Nothing told the agent, which only saw it afterwards
   in logcat.
4. **The `play` command played behind the Home.** It calls
   `PlayerSession::playOutside` and leaves the Home in front, which a tap on a
   tile hides (`root.hideHome()`). This is an OwlView bug, not this library's
   (it goes to the OwlView's `TODO.md`). It shows why a command has to go the
   UI's own way.

## Goals

- **Act by what a thing is, not where it was.** The target is looked up on
  the GUI thread at the moment of the gesture.
- **Gestures a Qt Quick app takes as a finger**, and a reply that says what
  the gesture hit and what moved.
- **Wait until the screen settles**, and only then answer.
- **Warn when a real finger touches** during an agent's action.
- **See the result:** the item tree, a shot of the window and a film (frames
  over a while in one picture).
- **The app plugs in what is its own:** its state, its commands and its
  system reports. The library knows nothing of a player.
- **One library for every Qt Quick app**, from the stl's source, like
  `Owl.Controls`.

## Non-goals

- **The maestro and any non-Qt screen.** The user said "começa só pelo Qt".
  Nothing here may make a Qt-free core harder later, but none is built now.
- **An MCP server.** The client stays an app's script (`tools/debug-bridge.sh`
  in the OwlView, since a project's scripts live in the project). An MCP in
  the maestro comes later, talked over first.
- **The phone's screen.** Only the app's own window is captured
  (`QQuickWindow::grabWindow()`), never `screencap` or MediaProjection. That
  is the rule the user set on 2026-12-27 for the OwlView's film, carried over.
- **The Image Board Helper's script server** (`ScriptBridge`, the TypeScript
  protocol in `src/ts/bridge.mts`). It stays as it is.

## Anti-goals (it fails even if it works)

- A gesture that can hit something other than what the agent named, without
  saying so.
- An address, port or token that reaches the log, a file or another app.
- A route that runs arbitrary code, or writes an arbitrary property. The
  OwlView's `setPreference` stays a command that the app registers. The
  system reports stay a fixed list, never a shell command.
- A reply that blocks the GUI thread while it waits.

## Approaches

1. **A Qt library in the stl, Qt only (picked by the user).** `owl::qt-agent`
   sits next to `Owl.Controls`. The app derives a base for what is its own.
   This is the simplest, and it fits the apps that exist.
2. **A Qt-free core with an adapter per kind of screen.** The server, the
   routes and the token would live in `owl::owl`, with one adapter for
   Qt Quick and one for FTXUI (the maestro). It covers the maestro, but costs
   much more, and the maestro's screen (text and keys) shares little with a
   Qt window beyond the server. Left for later.
3. **Fix it in the OwlView.** Tap by name and touch gestures in its
   `DebugBridge`. It is the fastest, but every other app would copy it. The
   user asked for the stl.

Within approach 1, acting by **coordinates** (today) or by **what the item
is** (a key looked up at the moment of the gesture): both stay, and the key is
the way the agent is meant to use.

## Design

### The target

- **`owl::qt-agent`**: C++ namespace `owl::external::qt::agent`, headers in
  `include/owl/external/qt/agent/`, sources in `src/external/qt/agent/`. No
  QML module: the key below is a plain property the app declares, so the
  library is one `.a` like `owl::qt-image`, and the OwlView imports it through
  its `cmake/ownlibs` as it does the others.
- It is built from source like `owl::qt-core`, never through vcpkg, inside
  the `if(TARGET owl::owl)` block of `src/external/qt/CMakeLists.txt`, because
  it needs `owl::qt-async` (its threads) and `owl::qt-log` (the log's `Ring`).
- New Qt modules: Quick, Network and Test (Test `PRIVATE`, for the virtual
  touch device).
- It goes into the stl's `build.py --only`, the Linux job of `build.yml` and
  "Os alvos" in the `CLAUDE.md`. The package becomes 0.43.0.

### What the app gives: `AppSide`

The app derives one class from `owl::external::qt::agent::AppSide`, a base
with virtual functions (as the stl's `Tabs` and `Info` are), all called on the
GUI thread:

- `state()`: the app's own part of `GET state`, a JSON object put under
  `app`. The OwlView's: the thumbnails, the player, the Home, the drawer.
- `commands()` and `command(name, args)`: the names with one help line each,
  and the run of one of them. A reply is `{done, text}` or an error. The
  OwlView's are its `AppCommands`.
- `reports()` and `report(name, reply)`: the fixed list of system reports,
  and the text of one, given back later through `reply` (the OwlView's come
  from `ShellReports.kt`, through the phone's adb or Shizuku). An app without
  reports leaves the list empty.

The app creates one `Agent` with its `QQuickWindow`, its `AppSide` and the
log `Ring`, and switches it on and off. It also publishes the address (below).

### Selectors: what the agent names

A target is a JSON selector, checked in this order:

1. **`key`**: a string property named `agentKey`, declared by the app on
   what has no stable name, such as a list's delegates
   (`property string agentKey: model.source`). The
   OwlView's Home tiles and strip pages would carry their source URL. It is
   never display text, so it keeps working in privacy mode, where file names
   are shown as emoji.
2. **`objectName`**: for the app's fixed controls (`cornerClose`,
   `stripPages`).
3. **`name`**: the accessible name, and **`type`**: the QML type
   (`ComicView`). Both are allowed, for apps that set nothing else.

Rules:

- Only visible items count: the same test the tree uses today (`shows()` in
  the OwlView's `debugbridge.cpp`), and inside the window.
- One match: that item. None: 404. More than one: 409 with how many and the
  first five (type, objectName, key, place), unless the selector gives
  `index` (in tree order).
- A selector may name the **point** inside the item (`at: [fx, fy]`, as
  fractions of its size; the middle by default).
- Plain coordinates (`x`, `y` in the window's logical units, the tree's) still
  work.

### Actions

| Route | Body | What it does |
|---|---|---|
| `POST tap` | selector or point | press and release, 30 ms |
| `POST hold` | selector or point, `ms` | press, wait, release |
| `POST drag` | `from` (selector or point), `dx`, `dy`, `ms`; or today's `x1, y1, x2, y2, ms` | a finger's straight drag, released still |
| `POST scroll` | `target` (a Flickable, or an item inside one), `pages` or `dp`, `fling` | drags that move the Flickable by that much: the content, not the finger, is measured |
| `POST wait` | optional `target`, `timeoutMs` | answers once the screen settles |

- **The reply comes when the action is over and the screen has settled**, up
  to a timeout (10 s at most). It is computed on the GUI thread in steps, and
  the HTTP reply waits on the net thread, never on the GUI thread.
- **What it says:** `hit` (the item the press landed on: its type,
  objectName, key and name), `before` and `after` (the target's place and,
  for a Flickable, `contentX/Y`), `settledInMs` or `timedOut`, and
  `userTouched` (below).
- One action at a time: a second one while another runs gets 409 `busy`, as
  today.
- With the window off screen: 409, as today.

### The finger

- **Agent gestures are injected inside the process only**, as touch events of
  a virtual touch device that the library registers
  (`QTest::createTouchDevice()` and `QTest::touchEvent(QWindow*, device)`),
  one step per frame (16 ms, at most 16 px). Each event carries the real time,
  which today's `DebugBridge::send` already does for the mouse, because
  QTest stamps every event 1 ms after the one before and a drag would arrive
  as a fling.
- **A hypothesis, not a fact:** the touch path may be what makes lists scroll
  where the mouse path didn't on 2026-12-27. A cloud UI test settles it (see
  Tests): one drag over a `ListView` like the comic view's, through the mouse
  path and through the touch path, asserting that `contentY` moved. If the
  mouse already scrolls in the test, the phone's failure was something else
  (most likely the user's fingers). Then the touch path stays for fidelity
  (handlers that accept only touch screens), and the value lies in the
  selectors, the settling and the alarm. The design holds either way.
- **Settled on 2026-12-27: the mouse scrolls too.** In the OwlView's `Tests`
  run 52106914381, `tst_agentfinger` dragged a `ListView` 300 px up in 300 ms
  through both paths; the touch path passed its `contentY > 100`, and the
  mouse path logged "the mouse path's contentY is 585" (on Xvfb, xcb, in the
  recorded X11 step; the drag plus its fling). The `QTest` mouse, stepped in
  real time, scrolls a list on xcb; Android's platform plugin isn't in the
  cloud, so the phone isn't proven, but the likeliest reason the strip didn't
  scroll there is another one, the user's fingers on the screen during the
  test (what the alarm now reports). The touch path stays, for fidelity.

### The real-finger alarm

- An event filter on the `QQuickWindow` sees every pointer event. One whose
  **device** is not the library's virtual device is a real one. The check is
  by device, not by event type: Qt synthesizes mouse events from touches, and
  those carry the touch's device.
- A real pointer event during an action sets `userTouched: true` in the reply
  (with the times). `GET state` says how long ago the last real touch was.
  The log gets one line per action that was touched, not one per event.
- **Injection from outside the process** (Android's `input touchscreen` or
  `input mouse` through adb, the "mouse do Android" the user asked for on
  2026-12-27) looks like the user's finger. A tool that injects that way first
  takes a **lease**: `POST lease {ms}` (at most 10 s) marks real events as the
  agent's until it ends, and the reply of the next `wait` says the lease was
  used. Without a lease, they count as the user's.

### Settled

The screen counts as settled when, for 3 frames in a row (counted on
`frameSwapped`):

- no Flickable in the window is `moving`;
- the target's scene rectangle, and its Flickable's `contentX/Y` if it is in
  one, stayed the same.

Pixels are not compared, because a playing video would never settle. Neither
are animations, because finding every running one isn't possible from
outside. With no target, the visible Flickables are what is watched.

### Seeing

- **`GET tree`**: as today, `{items: [{type, objectName, key, name, text, x,
  y, w, h, depth}], truncated}`, at most 2000 items, in the window's logical
  units. `key` is new.
- **`GET find?<selector>`**: the matches, without acting. The selector's
  fields go as query parameters (`find?key=…`, `find?objectName=…&index=1`).
- **`GET shot`**: one PNG of the window, at its logical size, so a pixel is a
  coordinate of the tree and the actions.
- **`GET film?frames=N&every=MS`**: N frames (2 to 16, 9 by default), one
  every MS ms (200 to 2000, 400 by default), laid out in rows in one PNG,
  each frame labeled with its time since the first, like a strip of
  photographic film (the user, 2026-12-27: "como se fosse um filme
  fotográfico mesmo"). With privacy mode on, the picture is censored, because
  it is the window as it is.
- Grabbing is on the GUI thread (`grabWindow()` on a timer, never waiting).
  Scaling, laying out and encoding are on an `owl::async` thread named
  `agent-film`.

### State, the log and commands

- **`GET state`**: `{screen: {onScreen, width, height, dpr}, memory: {rssKb,
  swapKb}, userTouchedMsAgo, app: {…}}`. The app's part comes from
  `AppSide::state()`.
- **`GET log?since=N`** and **`GET stream?since=N`**: the `Ring`'s lines, as
  today. The stream is text, line by line, while the connection lasts, and it
  answers even when the GUI thread is stuck, because it is read on the net
  thread.
- **`POST command {name, args}`**: only the names `AppSide::commands()` lists.
  `GET command` (or `help`) lists them with their help.
- **`GET system/<name>`**: only the names `AppSide::reports()` lists. 503 with
  the reason when the app can't get them now.

### The server

- **Routes keep today's prefix and names** (`/debug/state`, `/debug/tap`…),
  plus the new ones, so the OwlView's script and an agent's habits carry
  over. Anything else is 404, and a wrong method is 405 with `Allow`.
- **HTTP on QtNetwork** (`QTcpServer` on its own thread), with a C++ port of
  the parser in the OwlView's `bridge.mts` for these routes. Its limits are
  an 8 KiB head and a 64 KiB body, and its states are incomplete, complete,
  bad and tooLarge. Qt HTTP Server is not used: the Termux Qt has it, but the
  Android Qt (`~/Qt/6.12.1/android_arm64_v8a`) and the cloud's
  (`qt-download.py`) don't, and adding it touches three Qt installs.
- **The invariants of today's debug bridge:**
  - each time it is switched on, it draws a `127.x.y.z`, a free port and a
    token, kept in memory only and never in the log. With the app's
    "loopback" option (the OwlView's `--debug-bridge`), the address is
    `127.0.0.1`, the only one `adb forward` reaches;
  - every request carries `Authorization: Bearer <token>`, compared in
    constant time. Without it, 401;
  - there are never CORS headers;
  - there is no eval route and no property-write route.
- **Threads:** `agent-net` (sockets, parsing, the log stream; an
  `owl::async::thread<QThread>`, counted by the watchdog) and the GUI
  thread (lookups, gestures, settling, grabbing, `AppSide`). They talk
  through queued calls. A reply whose client left is dropped.
- **Publishing the address is the app's job.** `Agent::where()` gives the
  `ip:port token` line, and a signal says when it changes. The OwlView keeps
  printing it in the `BridgeService` dump (`agent <ip>:<port> token=<token>`),
  which only the shell reads. A desktop app would write a file only its user
  can read. Never the log.

## Tests and the order across the two repositories

owl-stl has no tests of its own: its libraries are tested in the OwlView's
cloud (the `Tests` workflow, never on the phone). So:

1. **The owl-stl PR** (`claude/owl-agent`): the library, the build lines, the
   `CLAUDE.md` and 0.43.0. Its `Build` workflow must be green.
2. **The OwlView PR:** `OWL_STL_COMMIT` and `OWL_STL_VERSION` in
   `cmake/owl.cmake` point at the stl branch's commit, and the target goes
   into `cmake/ownlibs`. The tests below join `tests/`. The OwlView's
   `DebugBridge` and the `/debug/*` part of `src/ts/debug.mts` give way to the
   library, and an `AppSide` of the OwlView's keeps its state, commands and
   reports. `tools/debug-bridge.sh` gains `shot` and `film` (written to a
   file, whose path it prints), `scroll`, `wait` and the lease around its
   Android mouse. The Home tiles and the strip pages get an `agentKey`.
3. **Merge the owl-stl PR first, with a merge commit, and keep its branch.**
   A squash would orphan the SHA the OwlView pins. Then the OwlView PR is
   moved to the merged commit.

Until the OwlView PR lands, today's `/debug/*` routes, the dumpsys line and
`tools/debug-bridge.sh` keep working unchanged.

The tests, in the OwlView (`QT_QPA_PLATFORM=offscreen`, its `UiHarness`):

- **The parser:** the limits, the states, 401 without the token, no CORS
  headers, 404 and 405.
- **Selectors:** by key, objectName, name and type; 404; 409 with two
  matches; `index`; hidden items don't count.
- **Tap by key after a layout shift:** the item moves between `find` and
  `tap`, and the tap still hits it (`hit` says so).
- **Mouse against touch** (the hypothesis above): the same drag over a
  `ListView` through both paths, with each one's `contentY`.
- **`scroll` by pages** moves the content by that much and settles.
- **Settling:** a looping animation elsewhere doesn't keep a `wait` from
  ending; a flick in progress does, until it stops; the timeout answers
  `timedOut`.
- **The alarm:** an event of another device during a drag sets `userTouched`;
  with a lease it doesn't.
- **`shot`** comes out at the window's logical size; **`film`** lays out N
  frames in their order, each with its label.
- **The reply waits on the net thread:** the GUI keeps drawing frames while
  a `wait` is open.

## The OwlView's work in flight

- The TypeScript `shot` and `film` routes in the commit `10706a9d` (branch
  `claude/blur-print-audio`, not pushed) are superseded by this library. They
  get a `git revert` before the privacy-mode PR, so no route ships answering
  an empty PNG. The film's section in the OwlView's
  `docs/superpowers/specs/2026-12-27-modo-privacidade-e-fita-design.md` then
  points here.
- That spec says the cards' accessible names now go through
  `FileNames.shown()`. The code and `src/CLAUDE.md` keep the real name, on
  purpose (it is off screen: TalkBack, without `--a11y`, and the agents'
  tools). The spec's line is corrected in the same PR. `agentKey` makes the
  agent independent of either.
- `origin/main` is at 0.1.181-beta (#172), the same `VERSION` as that branch:
  expect the conflict again.

## Left to the builder

- The C++ names beyond `Agent`, `AppSide` and `agentKey`, and how the files
  split.
- Whether `scroll` is one long drag or several, as long as the content moves
  by what was asked and the reply measures it.
- The film's layout (columns per row, the label's font and place), within
  the window's logical size per frame.
- How the parser's port is tested against the TypeScript one (the same
  cases, written again in C++).

## Calls made here, not by the user

- The selectors' order (key, objectName, then name and type) and 409 on
  ambiguity.
- The key as a plain `agentKey` property instead of an attached property:
  no QML module, so the OwlView imports the library like its other `.a`
  files (the plan, 2026-12-27).
- The reply waits until settled, with a 10 s cap; "settled" is 3 still frames
  by geometry, never by pixels.
- In-process touch injection for agent gestures; a lease for the injection
  from outside.
- QtNetwork with a ported parser, not Qt HTTP Server.
- The routes keep the `/debug/` prefix and today's names.
- Tests in the OwlView's cloud, the stl merged first with a merge commit.
- The WIP revert on the OwlView's privacy branch.
