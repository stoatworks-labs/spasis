# spasis

Sonar-style audio field visualisations as four FFGL **sources** for Resolume
Arena/Avenue. C++/GLSL, CMake MODULE → universal `.bundle` (macOS) + Windows
`.dll`. Public MIT repo.

Read `AGENTS.md` before changing the field law or the analysis.

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release`
- Fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`
- Build: `cmake --build build`
- Install to Resolume: `cmake --install build`

## Verify
- Everything: `tools/verify.sh`
- The invariants: `./build/sptest` (325 checks; `--offline` is the 309 that
  need no GL context, and says what it skipped)
- One group: `./build/sptest --field` (also `--width --fft --lfe --ring --fallback --shaders
  --graticule --params --clock`, and the GL-only `--alpha --repeat`)
- The whole plugin as a host drives it, to a PNG:
  `./build/sptest --frame out.png [--display D] [--frames N] [--repeat N] [--set Name=value]...`.
  `verify.sh` renders three settings with `--repeat 1` and `--repeat 3` and
  compares the files to the byte (macOS only).
- Resolume's preset menu: `verify.sh` runs the kit's `build . --check` (skipped,
  and says so, without the stoatworks-backend checkout)
- Pictures: `./build/sptest --sheet docs/sheet 2` (and `... 6` for surround)
- Video frames: `./build/sptest --movie <shot> [secs] [chans] [w] [h] [hue]` —
  raw RGBA on stdout for ffmpeg. Shot names are the contact sheet's, from one
  shared table, so a shot is always a configuration the sheet also checks.
  **Nothing else may print to stdout in this mode.**
- Instantiate sweep: `../resolume-ofx-bridge/build/ffgltest "build/Spasis Field.bundle"`

## Presets in Resolume's own menu
From 0.1.3 each source writes Arena-only presets into
`Documents/Resolume Arena/Presets/Sources/SW Spasis <Name>/` on first load in
Arena or Avenue: Phosphor Scope, Bar Ring, Particle Cloud, Amber Dome and
Raster Wall on all four, plus Speaker Lobes on Rose.
- There is no Preset control, so there is no `Presets.h` and no table script:
  `presets/arena.json` is written **by hand**.
- After editing it: `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build .`
  writes `presets/arena/**.xml`, which CMake compiles in
  (`arena_presets_embed(spasis_core … SP01)` in `CMakeLists.txt`).
  `tools/verify.sh` checks the XML is current.
- `keep` is Audio Input, Speakers, Max Channels and the host's `Audio` buffer.
  The kit writes every control it isn't told to keep at its default, so a
  preset never touches the audio routing because those four are kept.
- `Lobes` is declared on all four sources so the ids line up; only Rose uses it.
- `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are vendored:
  fix the master and re-run `resolume-presets/sync.sh`. `installBundled` is
  called at the end of the constructor; it works once per process, never
  deletes, never overwrites a file it didn't write, and keeps its ledger in
  Application Support / %APPDATA%. `STOATWORKS_ARENA_PRESETS=off` stops it.
- In Arena 7.29 on macOS every one is listed and recalls exactly what
  arena.json asks for (`arena_presets.py check`), and four runs of that check
  opened every preset with no crash. On Windows: in Arena 7.27.1 in a virtual machine with no graphics card, the CI build loads all four plugins with their 22 controls as they should be, draws, and lists all 21 presets, each recalling exactly, with no crash (the old builds weren't tried there).

## Notes
- ☠️ **The constructor must stay fast.** Arena 7.29 deinitialises a plugin on
  one thread while it instantiates the next on another; opening a source from
  a preset does that every time. Up to 0.1.2 the constructor listed the capture
  devices (20–30 ms), `FF_DEINITIALISE` deleted the SDK's prototype mid
  `instantiateGL`, and Arena crashed (EXC_BAD_ACCESS at 0x8, Composition
  Controller thread). `captureDeviceNames()` now lists them once per process
  and again on Rescan Inputs, behind a mutex. Nothing that takes milliseconds
  goes in the constructor.
- **Resolume reads a source's output as straight alpha** (0.5-alpha white
  written premultiplied arrived at 64/255). The composite writes straight;
  `sptest --alpha` checks it. The demo's `plugin.js` mirrors it. The graticule
  writes alpha 1, so it is opaque dark grey over a transparent Background:
  known, unchanged.
- **Resolume draws the same instant several times** with the same SetTime.
  `HostClock` reports a step under `kRepeatSeconds` (0.5 ms) as a repeat, and
  the canvas then neither decays nor deposits, and the meters step by zero.
  A zero step is **no fall**, not the whole of it (`Analyser`: `dt <= 0`
  returns the held value; it used to snap to target). More than
  `kMaxRepeats` (8) in a row is a stopped clock, and every draw counts again. `sptest --repeat` and verify's `--frame` byte compare check it.
- **The host clock's unit is measured** (`source/HostClock.h`): the host's step
  against steady_clock, settled after four frames agree, on the wall clock until
  then. A host that never calls SetTime runs on wall time. The 0.25 s step cap
  still applies. The old one-step guess could lock a thousand times out.
- **FFGL cannot supply this.** Its only audio input is `FF_USAGE_FFT` — N
  magnitude bins of a **mono sum**, no phase, no channels, no time domain. That
  is why spasis opens its own capture device, and why the host path is a
  fallback that draws tonal balance and nothing else.
- **The stereo layout is ±45°, not ±30°.** At 45° the generalised field law is
  exactly the classic goniometer. At the ITU angles it is not. `sptest --field`
  fails if this moves.
- **Width is `1 - |ΣX|² / (N·Σ|X|²)`.** It agrees with `|S|/(|M|+|S|)` at every
  landmark and keeps working past two channels. Do not swap in an M/S formula.
- **LFE contributes no direction**, only a level. Including it swings the whole
  field to whatever angle the layout table lists.
- **Never pass `nullptr` to `CFFGLPlugin::InitGL`.** It does `currentViewport =
  *vp` with no null check; the optimiser then deletes everything after the call
  including the return, and the plugin loads, logs its way through InitGL, and
  fails to instantiate with no message anywhere.
- **`gl_PointCoord` is undefined outside `GL_POINTS`.** On Apple's Metal GL it
  reads (0,0), which zeroes a radial falloff — every line and bar renders black.
  The trace shader branches on a `pointMode` uniform.
- **Set `params_[]` before declaring the parameter.** `SetParamInfof` declares
  a parameter using `GetFloatParameter( index )` as its default, so a block of
  assignments after the declarations sets the plugin's idea of the value and
  never reaches the host. Five controls shipped at zero that way.
- **An option element must never be left unnamed.** Resolume draws a blank row.
  Spare device slots are labelled `(none)`.
- **Azimuths are signed, and a negative one is on the left.** In the full circle
  the plot parameter has to WRAP, not be range-checked — checking dropped every
  graticule mark on the left half of a 5.1 layout.
- `Ring::overwritten()` is **not** an error count and grows continuously by
  design; the consumer never advances the read cursor.
- Devices are remembered **by name, never by index**. An index is a position in
  a list that changes whenever anything is plugged in.
- A parameter change must not clear the capture ring; a *geometry* change must
  clear the persistence.
- `sample`, `input`, `output`, `filter`, `common`, `active` are GLSL reserved
  words. Shader errors surface only at runtime, in the diagnostics log.
- Piping a build through `| head` can SIGPIPE the build half-way and leave a
  stale bundle that looks freshly built. Do not do it when the result matters.
- macOS build must be universal. Verify with `lipo`, never the build log.
- Public repo. "Commit" = commit **and** push.

## Diagnostics
`source/Diag.{h,cpp}` — log file only, no crash handler (this runs inside
Resolume). `~/Library/Logs/spasis/`. It exists for the failures that are
otherwise invisible: a shader that will not compile, and a capture device that
opens, runs, and returns digital zero for ever because the host has no
microphone permission.
