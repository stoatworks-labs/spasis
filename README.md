# spasis

> **AI-assisted project.** This codebase was created with [Claude](https://claude.com/claude-code)
> (Anthropic), directed and reviewed by a human author. The main claim, that one
> law reproduces the instrument engineers already own and keeps working past two
> channels, is measured rather than just asserted: `sptest --field` fails if a
> hard-panned channel stops landing at 45°, and `sptest --width` fails if the
> width reading stops agreeing with `|S|/(|M|+|S|)` at any landmark. Both drive
> the analysis code that ships.
>
> **v0.1.3 fixes a crash: up to v0.1.2, opening a Spasis source from a preset
> crashed Arena 7.29 on macOS, every time,** your own saved presets included.
> If you use presets with Spasis, update. Four preset runs in Arena 7.29 on
> macOS opened with no crash, where the old builds crashed four times in four.
> Whether the old builds crash the same way on Windows, and whether v0.1.3 is
> clear of it there: in Arena 7.27.1 in a virtual machine with no graphics card, the CI build loads all four plugins with their 22 controls as they should be, draws, and lists all 21 presets, each recalling exactly, with no crash (the old builds weren't tried there).
>
> **It runs in Resolume Arena, and it hasn't done a show yet.** v0.1.3 has been
> loaded in Arena 7.29 on macOS, where all four sources list every preset in
> Resolume's own menu and recall exactly the values each should. That check sets
> values and reads them back; it never looks at the picture. v0.1.3 on Windows:
> in Arena 7.27.1 in a virtual machine with no graphics card, the CI build loads all four plugins with their 22 controls as they should be, draws, and lists all 21 presets, each recalling exactly, with no crash (the old builds weren't tried there). Earlier releases loaded and registered in Arena 7.27.1 on
> macOS and Windows, exposed their controls correctly, and captured live audio
> from a real CoreAudio device. What *hasn't* happened is a real desk feeding a
> proper multichannel layout in front of an audience, and the first time it met
> a live rig it turned up five bugs in a plugin that had already passed three
> hundred offline checks. Check it in your own rig before you trust it in front
> of an audience.

Four audio sources for Resolume Arena and Avenue that draw the **shape of the
stereo and surround field** (where the energy is pointing, how wide each part
of the spectrum is, and what the balance looks like) as sonar-style displays
you can put up on a screen rather than leave in a meter bridge. Handy for when
the band decides the goniometer belongs on the LED wall.

The [project page](https://stoatworks-labs.com/software/spasis/) has the downloads, the [user guide](https://stoatworks-labs.com/software/spasis/guide/) and the video.

| Source | What it shows |
|---|---|
| **Spasis Field** | The goniometer. Where the signal sits, instant by instant. |
| **Spasis Rose** | Polar level: energy against direction, or a lobe per speaker. |
| **Spasis Width** | Stereo width against frequency. |
| **Spasis Tonal** | Tonal balance. |

Every one of them takes the same two controls: a **Shape** (circle, half
circle, or the whole raster) and a **Style** (oscilloscope, bargraph, or
particles). Four displays × three shapes × three styles is thirty-six pictures
out of one set of controls that behaves the same way in all four plugins.

| | |
|---|---|
| ![Goniometer](docs/sheet/field-circle-scope.png) | ![Polar sample](docs/sheet/field-half-particle.png) |
| **Field**, circle, oscilloscope — the trace itself | **Field**, half circle, particles |
| ![Polar level](docs/sheet/rose-circle-bars.png) | ![Width](docs/sheet/width-raster-scope.png) |
| **Rose**, circle, bars — energy by direction | **Width** against frequency: correlated bass, decorrelated air |
| ![Balance](docs/sheet/balance-raster-bars.png) | ![Surround](docs/sheet/rose-half-bars.png) |
| **Balance**, raster, bars | **Rose**, half circle |

<sub>Every image is rendered by `sptest`, the offline harness, from a synthetic
programme rather than captured from a Resolume screen. Regenerate them with
`./build/sptest --sheet docs/sheet 2`.</sub>

### Fixed in v0.1.3

- **Opening a source from a preset no longer crashes Arena.** Arena 7.29 tears
  the old instance down on one thread while it builds the new one on another,
  and every Spasis source listed the machine's audio devices as it was built,
  which took 20 to 30 ms: long enough for the teardown to pull the plugin out
  from under it. The device list is now read once per Arena session, and again
  when you press **Rescan Inputs**. So a device plugged in after Arena has
  started appears in **Audio Input** only after you press Rescan Inputs.
- **Trails over a transparent background.** With **Background** at 0, every
  soft part of the trace, which is all of its persistence trail, was darkened
  by its own alpha twice, so the trails almost vanished over whatever was
  underneath. Spasis now writes straight alpha, which is what Resolume reads
  from a source. The browser demo had the same fault and is fixed too.
- **Trails and meters at the speed you set.** Resolume draws each instant
  several times (preview, output, thumbnail). Each of those draws decayed the
  trail and moved the meters on, so trails were a fraction of their
  **Persistence** and the meters fell several times too fast. A repeated draw
  now redraws what is already there.
- **The host's clock.** Spasis guessed the unit of Resolume's clock from one
  step at load, and one odd step could leave it a thousand times out for the
  life of the source. It now measures the host's clock against the real one,
  and a host that never sends a time runs on real time.

Still as before: the graticule is drawn at full opacity, so over a transparent
Background it shows as opaque dark-grey lines rather than blending.

### Presets in Resolume's preset menu

Spasis has no Preset control of its own, so every preset in Resolume's preset
menu (the dropdown at the top of the source's panel) is Arena-only. From v0.1.3
each source has five, and Rose has a sixth:

- **Phosphor Scope**: circle, oscilloscope, a long green trail.
- **Bar Ring**: circle, bars, round a wide hole, in blue.
- **Particle Cloud**: circle, particles, in violet.
- **Amber Dome**: half circle, bars, in amber.
- **Raster Wall**: the whole frame, bars, with a short trail.
- **Speaker Lobes** (Rose only): circle, bars, one lobe per speaker.

All of them leave the Background at 0, so the display composites over
whatever is underneath. There's nothing to install: the first time Arena or
Avenue loads Spasis, it writes them into
`Documents/Resolume Arena/Presets/Sources/SW Spasis Field/` (and `… Rose/`,
`… Width/`, `… Tonal/`; Avenue's own folder in Avenue) before Resolume reads
that folder. Loaded anywhere but Resolume, it writes nothing. They set the look
and leave the audio alone: **Audio Input**, **Speakers**, **Max Channels** and
Resolume's own **Audio** buffer stay as they are, so picking a preset never
changes what a source is listening to. Spasis only replaces a preset it wrote
and you haven't changed: edit one and yours stays, delete one and it stays
gone. Delete a source's folder to get all of its back, or set
`STOATWORKS_ARENA_PRESETS=off` to stop it writing anything.

## Why it captures its own audio

FFGL, the Resolume plugin API, offers a plugin exactly one audio input: a
buffer parameter carrying N magnitude bins of a **mono sum**. No phase, no
channels, no time-domain samples.

Every display above except tonal balance needs at least two of those. A
goniometer needs L and R as waveforms; per-band width needs the complex spectrum
of each channel separately; a surround rose needs six. None of it can be
recovered from a mono magnitude spectrum, and a plugin that guessed would draw
four plausible pictures of nothing.

So spasis opens its own capture device: anything the machine offers, including
a loopback like [BlackHole](https://existential.audio/blackhole/), a Dante
Virtual Soundcard, or an interface with the desk feeding it. Point **Audio
Input** at it and pick the **Speakers** layout that matches.

Left on its default, **Audio Input** is `Resolume (mono)` and the host's own FFT
drives it. That path needs no setup at all and works in any host, but it can
only show **Balance**.

The other three then draw their **graticule at full brightness and nothing
else**: an empty instrument rather than a black frame. The same happens when a
chosen device is delivering digital silence (no permission, an unpatched Dante
receiver, a loopback nothing is routed to). FFGL gives a plugin no way to draw
text and no window, so spasis can't say *why* in words, but it can at least
look different from a plugin that has crashed.

## Speaker layouts

Stereo, quad, 5.1, 7.1, or an even ring of any channel count up to eight. LFE
contributes a level and never a direction. Height channels are shaded rather
than moved: a flat picture can't show elevation, and putting a ceiling speaker
somewhere on the horizontal plane would be inventing a position.

The stereo layout is **±45°, not the ITU ±30°**, and that's the most
consequential number in the project. The field point for one instant is the
amplitude-weighted sum of the unit vectors to each speaker; at ±45° that comes
out as exactly `(side, mid)`, which *is* the classic goniometer: mono up the
vertical axis, out-of-phase flat on the horizontal. The generalised law and the
instrument every engineer already owns are the same thing, and they're only the
same thing at 45°.

[![Spasis — the shape of the stereo and surround field](docs/video-thumb.png)](https://www.youtube.com/watch?v=ADnNv8YfdMQ)

*[Watch it](https://www.youtube.com/watch?v=ADnNv8YfdMQ) (49 seconds, all four
displays). It's all the plugin's own output. An FFGL plugin doesn't have a window
to film, so the footage comes from the project's offline harness
(`sptest --movie`) rather than a recording of a screen, and the audio driving it
is the harness's synthetic programme rather than a mix.*

**Try it in your browser:** [spasis-demo.stoatworks-labs.com](https://spasis-demo.stoatworks-labs.com)
has the four displays running in WebGL2, with every control the plugins declare.
It has no capture device, so it plays that same synthetic programme.

<!-- downloads:start -->

## Download

**[v0.1.3](https://github.com/stoatworks-labs/spasis/releases/tag/v0.1.3)** — prebuilt for macOS and Windows. Pick your platform:

<details>
<summary><b>macOS</b> — Universal (Apple Silicon + Intel)</summary>

| Build | Download | Size |
| --- | --- | --- |
| Universal (Apple Silicon + Intel) · .dmg disk image | [`spasis-0.1.3-macos-universal.dmg`](https://github.com/stoatworks-labs/spasis/releases/download/v0.1.3/spasis-0.1.3-macos-universal.dmg) | 2.1 MB |
| Universal (Apple Silicon + Intel) · .zip archive | [`spasis-macos-universal.zip`](https://github.com/stoatworks-labs/spasis/releases/latest/download/spasis-macos-universal.zip) | 2.0 MB |

</details>

<details>
<summary><b>Windows</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .exe installer | [`spasis-0.1.3-windows-x86_64-setup.exe`](https://github.com/stoatworks-labs/spasis/releases/download/v0.1.3/spasis-0.1.3-windows-x86_64-setup.exe) | 349 KB |
| x64 · .zip archive | [`spasis-windows-x86_64.zip`](https://github.com/stoatworks-labs/spasis/releases/latest/download/spasis-windows-x86_64.zip) | 920 KB |

</details>

All builds, checksums and release notes: [github.com/stoatworks-labs/spasis/releases](https://github.com/stoatworks-labs/spasis/releases).

macOS builds are signed and notarised and open normally. The Windows builds are unsigned, so SmartScreen warns once.

<!-- downloads:end -->

## Install

Drop all four bundles (macOS) or all four `.dll`s (Windows) into Resolume's
extra effects folder and restart Resolume:

- macOS — `~/Documents/Resolume Arena/Extra Effects/`
- Windows — `Documents\Resolume Arena\Extra Effects\`

Use `Resolume Avenue` in place of `Resolume Arena` for Avenue. They appear as
four **sources**, not effects. Resolume lists them as **SW Spasis Field**,
**SW Spasis Rose**, **SW Spasis Width** and **SW Spasis Tonal**. The `SW `
prefix groups every Stoatworks plugin together in the browser, and *Tonal* is
*Balance* shortened to fit FFGL's sixteen characters. The file is still
`Spasis Balance.bundle`, so an upgrade replaces it in place.

Install all four or install one; they share no state and none of them needs the
others. What they do share is the **Audio Input** control, and three of the four
show nothing but their graticule until you point it at a real capture device
(see [Why it captures its own audio](#why-it-captures-its-own-audio) above).

On macOS the microphone permission belongs to **Resolume**, not to the plugin,
and a host that doesn't have it isn't given an error: the device opens, runs,
and returns digital zero forever, without a word of complaint. That can't be told
apart from an unpatched Dante receiver or a loopback nothing is routed to, so
spasis calls all three what they are (silence) after three seconds of bit-exact
zero. If a device is selected and the display says it's silent, check Resolume
under **System Settings › Privacy & Security › Microphone** before you start
suspecting the routing.

## Building

```bash
git clone --recursive https://github.com/stoatworks-labs/spasis
cd spasis
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build      # into ~/Documents/Resolume Arena/Extra Effects
```

macOS builds universal (arm64 + x86_64) by default. Windows needs vcpkg for
GLEW; the manifest is in `vcpkg.json`.

## Testing

```bash
tools/verify.sh
```

| flag | what it proves |
|---|---|
| `--fft` | the vendored transform matches a direct DFT to within -80 dB |
| `--field` | mono is vertical, anti-phase is horizontal, a hard-panned channel is at 45°, and the ITU layout puts it at 30° instead |
| `--width` | width agrees with `\|S\|/(\|M\|+\|S\|)` at every landmark, and generalises to six channels |
| `--lfe` | an LFE-only 5.1 signal leaves the field at the origin and still reads a level |
| `--fallback` | the host-FFT path leaves field, rose and width **empty** rather than inventing them |
| `--ring` | the capture ring drops the oldest audio, never the newest, and counts the drops exactly |
| `--shaders` | every shader compiles on this driver, with the driver's own message when one does not |
| `--alpha` | over Background 0, every soft pixel of the trace carries the trace's own colour, undarkened, with its coverage in alpha alone (straight alpha, as Resolume reads a source) |
| `--repeat` | the same instant drawn three times is the same picture, to the byte, as drawing it once, and a clock stuck at one time still animates |
| `--clock` | the host clock's unit is measured, not guessed: every host shape through `HostClock` offline, then the plugin's own SetTime against the real clock with a millisecond host whose first two calls arrive a fraction of a millisecond apart |
| `--frame` | one take through the whole plugin as a host drives it (InitGL, SetTime, the host FFT buffer, ProcessOpenGL) to a PNG; `verify.sh` renders three settings once and drawn three times an instant, and compares the files to the byte |
| `--sheet` | renders twelve displays and fails any that come out blank or solid |

`./build/sptest` runs 325 checks; `--offline` runs the 309 that need no GL
context, and says which it skipped. `verify.sh` also checks that the preset XML
compiled in is current against `presets/arena.json` (skipped, and said so, on a
machine without the stoatworks-backend checkout).

## Licence

MIT. See [ATTRIBUTIONS.md](ATTRIBUTIONS.md) for the submodules and the code
carried across from sibling repos.
