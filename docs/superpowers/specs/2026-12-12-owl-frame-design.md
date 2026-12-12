# owl::frame, owl::ease and owl::clock — design

maestro's time pieces move into the owl library: the frame clock that ticks
60 times a second while something animates, the tweens and their easing
curves, the snake's fixed-step game loop, the spinner's flipbook, and the
hour from the internet. The next apps (a terminal, an editor, an IDE,
games) start with them instead of copying maestro's code.

## Intent

The user, 2026-12-12: "o relogio do maestro poderia entrar pra stl e o
sistema de frames para jogos", "e animacao tambem", "os dois, o onlineclock
tambem e uma biblioteca de easing", and, on the approaches below, "vai com as
suas duas escolhas mas junto com o relogio online"; then "cria um delta
time".

maestro grew these for itself: the frame clock and the tween for its menu
window that slides open (2026-12-10: "o app vai ter um tique e um relógio
interno, como se fosse um frame rate mesmo, a 60 fps"), the snake game's
beat, npm's spinner on the build window, and the online clock because the
proot's and Termux's clocks are wrong (2026-12-09: "ajusta o relogio online
ja que o proot e termux erram"). None of them is about building an APK.

## Goals

- **`owl::frame`**, in the core target `owl::owl` (headers only, the std
  only):
  - `FrameClock`, maestro's tick: a thread that calls a tick at a fixed
    rate (60 a second by default) while frames are wanted, and sleeps
    otherwise;
  - `Animated`, the concept for "animate(now) says whether it still wants
    frames", maestro's `Page::animate()`;
  - `Tween`, a value on its way between two numbers along an easing curve;
  - `Flipbook`, a fixed sequence of frames (the spinner's glyphs, a
    sprite's cells), picked by step or by time;
  - `FixedStep`, the game loop's beat: logic in fixed steps, apart from
    the drawing's rate, with a cap on catching up after a pause;
  - `DeltaTime`, the time since the last frame, for what moves smoothly
    with the frames (`position += velocity * dt`), capped after a pause,
    with a frame rate to show.
- **`owl::ease`**, in the core target: an easing library, the classic
  curves (Robert Penner's).
- **`owl::clock`**, split in two:
  - in the core target, the reckoning: HTTP's `Date` as seconds, a site's
    offset from the system's clock, the median of several sites, and
    `OnlineClock::measure()` over an ask given from outside;
  - a new optional target `owl::online-clock`, the ask itself: HTTPS with
    cpp-httplib and OpenSSL, and the CA bundle lookup.
- **The theme's background**, drawn everywhere instead of the terminal's.
- **maestro uses all of it** and keeps its own names as thin layers, as in
  plan 1. Its screen (but for the background), its timings and its tests
  stay as they are.

## Non-goals

- Drawing: what a frame shows is the app's (the FTXUI shell is plan 2's
  `owl::term::ui`).
- A game engine: no entities, physics, input or scenes.
- NTP: the online clock speaks HTTPS only, as maestro's does
  (time.windows.com and time.cloudflare.com speak NTP only, which isn't
  the web).
- Windows (the user, 2026-12-12: "esquece o Windows por enquanto"):
  nothing here is written against it, and owl-stl's CLAUDE.md keeps the
  pending list.

## Anti-goals

- A clock that ticks while nothing animates: that is the battery, and the
  reason maestro's sleeps.
- A heap allocation to hold a tick: `owl::HDelegate`, not
  `std::function`, which may allocate and which the projects' rules forbid.
- A dependency in the core target: cpp-httplib and OpenSSL stay in
  `owl::online-clock`.
- Any change to what maestro draws or when: the menu's slide, the snake's
  beat, the spinner's steps. The one change is the theme's background
  (below), which the user asked for.

## Constraints

- C++23, Google style (the repository's `.clang-format`), Javadoc comments
  in English, a user's request quoted with its date and the user's words in
  Portuguese; the guards, namespaces and include style of owl-stl's
  CLAUDE.md.
- The core target `owl::owl` stays an INTERFACE (headers only) with no
  dependency, and without Qt.
- `owl::online-clock` follows `owl::fileinfo`'s pattern: an option
  (`OWL_ONLINE_CLOCK`, off by default), a vcpkg feature (`net`), a macro
  `OWL_ONLINE_CLOCK` always 0 or 1, the libraries `PRIVATE`, their types
  never in a public header, the install and `owl-config.cmake` finding
  them again. cpp-httplib comes from vcpkg with `openssl` and without its
  default features (maestro's `vcpkg.json` asks the same), never copied.
- `NOTICE` gains the credits: Penner's easing equations (BSD), cpp-httplib
  (MIT) and OpenSSL (Apache-2.0).
- The package version goes to 0.6.0 (`project()`, `vcpkg.json`, maestro's
  port), so vcpkg's binary cache sees it.
- The tests live where the library is used (owl-stl's CLAUDE.md): maestro's
  suite. owl-stl's own check is `src/term/headers.cpp`'s kind: every new
  header compiled alone.

## Approaches

**The easing curves.**
- *Our own `owl::ease`* (chosen): the 31 classic curves as pure functions,
  no heap, `constexpr` where C++23 allows, credited in `NOTICE`. About 200
  lines of math, tested against known values.
- *tweeny 3.2.1 from vcpkg* (MIT): tweens and curves ready, but its tweens
  hold their points in a `std::vector` and their callbacks in
  `std::function` (heap), its interface is another style
  (`tweeny::from(0).to(100).during(1000)`), and taking only its curves
  would bring a dependency for arithmetic.

**The online clock.**
- *Split* (chosen): the reckoning in the core, the ask passed in as an
  `HDelegate`; the HTTPS ask in `owl::online-clock`. The OwlView can then
  measure the hour asking through Qt's network, with neither cpp-httplib
  nor OpenSSL.
- *Whole in the optional target*, as in maestro today: simpler, but an app
  without cpp-httplib has no online clock at all.

**One plan.** The three namespaces and maestro's move are one plan, before
plan 2 (`owl::term::ui`): the shell plan 2 moves owns a `FrameClock` and a
`Tween`, and should be born on `owl::frame`. It starts once plan 1 is on
maestro's main (its fix pass, its native proof, the fast-forward): this plan
bumps the port plan 1 made (`ports/owl`, `owl::term-print` linked), it
doesn't create one, and its proof covers only its own change.

## The design

### `owl::ease` (`include/owl/ease/ease.h`)

- `using Easing = double (*)(double);` a curve from 0 to 1 over the time
  0 to 1.
- `linear`, and for each family `in_X`, `out_X` and `in_out_X`, X one of
  `sine`, `quad`, `cubic`, `quart`, `quint`, `expo`, `circ`, `back`,
  `elastic`, `bounce`: 31 functions.
- Every curve gives exactly 0 at 0 and exactly 1 at 1 (expo's and
  elastic's ends are special-cased so the formulas don't leave 0.001 or
  1 − 2⁻¹⁰). `out_X(t) == 1 − in_X(1 − t)` and `in_out_X(0.5) == 0.5`.
  Back and elastic go outside [0, 1] on the way, as they should.
- The curves don't clamp their input; `Tween` does.
- `constexpr` for the polynomial ones, back and bounce; sine, expo, circ
  and elastic need `std::sin`, `std::pow` or `std::sqrt`, not `constexpr`
  before C++26.
- maestro's two (`ease_linear`, `ease_out_cubic`) become these
  (`linear`, `out_cubic`), with the same values.

### `owl::frame`

- **`FrameClock`** (`frameclock.h`): maestro's, behavior unchanged.
  - `using Clock = std::chrono::steady_clock;` (maestro's `FrameTime`).
  - `FrameClock(HDelegate<bool()> tick, Clock::duration frame = kFrame)`,
    `kFrame` 1/60 s. The tick's target must outlive the clock (an
    `HDelegate` doesn't own it); the destructor stops and joins the
    thread first.
  - `want(bool)`, `wanted()`, `frames()` (the ticks that returned true).
  - A `std::jthread`: asleep while unwanted; while wanted, the tick at
    fixed steps of the steady clock, the tick called without the lock; a
    late frame is dropped, the next one a frame from now.
  - maestro's clang thread-safety macros don't come along; a plain
    `std::mutex` and `std::condition_variable_any` do.
- **`Animated`** (`animated.h`): `template <class A> concept Animated`,
  `a.animate(now)` with `now` a `Clock::time_point`, convertible to
  `bool`: whether it still wants frames. Nothing more; whoever owns the
  clock ORs the answers and calls `want()`.
- **`Tween`** (`tween.h`): maestro's, behavior unchanged. `Tween(double
  value = 0.0, ease::Easing easing = ease::out_cubic)`, `start(to, length,
  now)` (leaving from the value at `now`, so a reversal doesn't jump),
  `value(now)`, `target()`, `running(now)`. The time fed to the curve is
  clamped to [0, 1].
- **`Flipbook`** (`flipbook.h`): `template <class Frame, std::size_t N>`,
  over a `std::array<Frame, N>`.
  - `at(std::size_t step)`: the frame `step % N`, for whoever counts its
    own ticks (maestro's spinner steps once per log read, not by time).
  - `at(now, start, per_frame)`: the frame shown `now` for a book started
    at `start`, one frame every `per_frame`.
  - `constexpr` where it can be.
- **`FixedStep`** (`fixedstep.h`): the snake's beat, exactly
  `SnakePage::animate()`'s.
  - `explicit FixedStep(int catch_up = 3)`.
  - `begin(now, interval)`: the frame starts. The first call after
    construction or `reset()` only takes `now` as the last beat. When the
    last beat is more than `catch_up` intervals behind, it moves to
    `now − interval`: a frame late by several beats (the phone slept)
    moves once, not all.
  - `due(now, interval) -> bool`: whether another beat is due at `now`; if
    so, it is counted (the last beat moves on by `interval`).
  - `reset()`: forget the last beat (a pause, the game's end).
  - The interval is passed to each call because a game changes it between
    beats (the snake speeds up as it eats):
    `step.begin(now, game.interval()); while (playing && step.due(now,
    game.interval())) game.step();`
- **`DeltaTime`** (`deltatime.h`): new, maestro has none (the user,
  2026-12-12: "cria um delta time").
  - `explicit DeltaTime(Clock::duration max = 250ms)`.
  - `tick(now) -> Clock::duration`: the time since the last tick, at most
    `max`, so a frame after a pause (the phone slept, a debugger stop)
    doesn't throw the world forward. The first tick after construction or
    `reset()` is zero. A `now` earlier than the last tick is zero too.
  - `seconds()`: the last tick's delta as a `double`, the `dt` of
    `position += velocity * dt`.
  - `fps()`: the frame rate, a moving average of the deltas (an
    exponential one: a number, no buffer), 0 before two ticks.
  - `reset()`: forget the last tick (a pause, a tab that leaves).
  - It reads no clock itself: `now` comes from whoever animates (an
    `Animated`'s `animate(now)`), so a test feeds it times.
  - With `FixedStep`: `DeltaTime` moves what should look smooth at any
    frame rate; `FixedStep` runs what must be the same at any frame rate
    (the snake's rules). A game may use both in one frame.

### `owl::clock`

- **Core** (`include/owl/clock/onlineclock.h`), maestro's `OnlineClock`
  less what needs the network:
  - `kServers` (www.microsoft.com, www.google.com, www.cloudflare.com, in
    this order) and `kTolerance` (2 s).
  - `using Ask = HDelegate<std::optional<std::string>(std::string_view)>`:
    the `Date` header of a site's answer, or nullopt.
  - `Reading { offset; servers; }`, `date_of()` (IMF-fixdate to seconds
    since 1970, UTC), `offset_of()`, `median()`, all as in maestro.
  - `explicit OnlineClock(Ask ask)` (no default: the core has no network)
    and `measure()`: every server asked in order, the system's clock read
    before and after each, nullopt when none answered.
- **`owl::online-clock`** (`include/owl/clock/httpsask.h`,
  `src/clock/httpsask.cpp`, a static library):
  - `class HttpsAsk`: `explicit HttpsAsk(std::string_view user_agent)`
    and `ask(std::string_view server) const`: `HEAD https://server/` with a
    few seconds' wait at most, the CA bundle below and that `User-Agent`;
    the `Date` header or nullopt. An object, not a free function, because
    an `Ask` takes the server alone and the agent has to come from
    somewhere (the designer's call over a template parameter or a global
    setter): `OnlineClock clock(Ask::bind<&HttpsAsk::ask>(asker))`, the
    asker outliving the clock. maestro's says `maestro`, as today.
  - `ca_bundle()`: the first that exists of `$SSL_CERT_FILE`, Termux's,
    Fedora's, Debian's and Ubuntu's, and Alpine's (OpenSSL from vcpkg looks
    in vcpkg's own build folder, which isn't there at run time); Termux's
    prefix is owl's own constant, not maestro's `Host`.
- maestro keeps `describe()` (the reading as its lines say it) and
  `RunLog::clock()`.

### `owl::term::print` gains the spinner

`include/owl/term/print/spinner.h`: `kBrailleSpinner`, a `Flipbook` of
npm's ten glyphs (⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏), so the term target includes the core's
`owl/frame/flipbook.h`.

### The theme's background

The user, 2026-12-12: "desenha o fundo tbm por deixar o do termux buga",
"um roxo escuro bem suave", "estilo retro", "tipo o do powershell 7". It
rides this plan because it changes owl's headers too, and maestro then
rebuilds once on the phone, not twice.

- `color::Theme` gains `back`, the background under everything, and
  `kVulkanicAshes.back` is PowerShell's console blue: `#012456`, RGB
  (1, 36, 86) (Windows PowerShell's background is the console color
  DarkMagenta with its palette entry set to that, hence "roxo").
- maestro's screens paint `back` under the whole screen, so the
  terminal's own background shows nowhere (until plan 2 moves the
  screens, in maestro's `ScreenLook`).
- The printed lines (`TermLook`): under the gradient's first stop a line
  gets `back` too, and its parts the tones for a dark background
  (`on_dark`), not the named colors that followed the terminal's theme;
  over the first stop, the shade by time as today. Each row is padded to
  the terminal's width with the background, so a line is a whole band
  (the builder's call on how: spaces drawn in `Line::draw`, or the erase
  to the line's end).
- maestro's tests that pin today's bytes under 60 s change with it; the
  change is the user's request, not a regression.

### maestro

- Its port moves to the new REF, version 0.6.0, with the features `term`
  and `net`.
- `frameclock.h` keeps maestro's names over owl's (`FrameTime`, `Easing`,
  `ease_linear`, `ease_out_cubic`, `Tween`, `FrameClock`); the Shell's
  tick becomes an `HDelegate` bound to the Shell (a member function), not
  a lambda in a `std::function`.
- `SnakePage::animate()` runs on `FixedStep`; the build view's spinner on
  `kBrailleSpinner`; `OnlineClock` on `owl::clock`, with an `HttpsAsk`
  saying `maestro` and maestro's `describe()`.
- `test_frameclock`'s two clock tests hand the tick over as a capturing
  lambda, which an `HDelegate` can't hold (it owns nothing, and `ref()`
  refuses a temporary). Those construction lines keep the lambda in a named
  local and pass `HDelegate<bool()>::ref(tick)`; every check stays as it
  is (the designer's call: owl's rule against `std::function` weighs more
  than byte-identical tests, and maestro's `FrameClock` stays a plain
  alias).
- Its tests pass unchanged: `test_frameclock`, `test_onlineclock`,
  `test_snake` (their names and checks; only what a namespace move forces
  changes). New ones: the easing library (the ends, the symmetry, known
  values), `FixedStep` (the first frame, a late frame, a changing
  interval), `Flipbook` (by step, by time) and `DeltaTime` (the first
  tick, the cap, time going back, the frame rate).
- The proof is maestro's, as in plan 1: the cloud, then the native build on
  the phone, then main.

## Left to the builder

- How the headers split beyond the ones named, the helpers inside them,
  and the tests' names and exact values.
- Which curves are `constexpr` beyond the rule above.
- The order of the plan's tasks, as long as maestro moves last and each
  task ends tested.
- owl-stl's CLAUDE.md and maestro's CLAUDE.md and `docs/file-index.md`
  updated for what moved.
