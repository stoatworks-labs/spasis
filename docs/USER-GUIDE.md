# Spasis user guide

Spasis is **four audio sources for Resolume Arena and Avenue** that draw the shape of the
stereo and surround field (where the energy is pointing, how wide each part of the spectrum
is, and what the balance looks like) as displays you can put on a screen rather than in a
meter bridge.

![Spasis Field — the goniometer, circle shape, oscilloscope style](sheet/field-circle-scope.png)

| Source | What it shows |
|---|---|
| **Spasis Field** | The goniometer. Where the signal sits, instant by instant. |
| **Spasis Rose** | Polar level: energy against direction, or a lobe per speaker. |
| **Spasis Width** | Stereo width against frequency. |
| **Spasis Tonal** | Tonal balance. Resolume shows it as `SW Spasis Tonal`; the file is `Spasis Balance.bundle`. |

> **This is v0.1.3, and it fixes a crash.** Up to v0.1.2, opening a Spasis source from a
> preset crashed Arena 7.29 on macOS every time, your own saved presets included. If you use
> presets with Spasis, update. The fix changes when the device list is read: see
> [Rescan Inputs](#setting-the-audio-up). v0.1.3 also fixes trails that almost vanished over a
> transparent background, trails and meters that ran fast because Resolume draws each instant
> more than once, and a guess at the host's clock that could leave it a thousand times out. It
> adds [presets to Resolume's own menu](#presets-in-resolumes-preset-menu).
>
> **v0.1.3 has been loaded in Arena 7.29 on macOS.** Four runs opening every preset gave no
> crash, where the old builds crashed four times in four, and all four sources list every
> preset in Resolume's own menu and recall exactly the values each should. That check sets
> values and reads them back; it never looks at the picture. v0.1.3 on Windows, the crash
> included: in Arena 7.27.1 in a virtual machine with no graphics card, the CI build loads all four plugins with their 22 controls as they should be, draws, and lists all 21 presets, each recalling exactly, with no crash (the old builds weren't tried there).
>
> **Before you rely on this:** the main claim, that one law reproduces the goniometer
> engineers already own and keeps working past two channels, is measured rather than just
> asserted. 325 checks (309 of them need no GPU) cover the FFT against a direct DFT to within
> −80 dB, a hard-panned channel landing at exactly 45°, width agreeing with `|S|/(|M|+|S|)` at
> every landmark and generalising to six channels, the capture ring dropping the oldest sample
> and never the newest, and the plugin itself driven the way Resolume drives it.
>
> **It has never been fed by a real desk, and it has never done a show.** A microphone and a
> silent loopback aren't a 5.1 stem feed, so the layouts, the rose and the width plot have
> only ever seen synthetic multichannel audio. The first time it met a live rig it turned up
> five bugs in a plugin that had already passed three hundred offline checks. Check it in your
> own rig before you trust it in front of an audience.
>
> This codebase was created with AI assistance, directed and reviewed by a human author.

---

## Installing

Drop all four bundles (macOS) or all four `.dll`s (Windows) into Resolume's extra effects
folder and restart Resolume:

- macOS — `~/Documents/Resolume Arena/Extra Effects/`
- Windows — `Documents\Resolume Arena\Extra Effects\`

Use `Resolume Avenue` in place of `Resolume Arena` for Avenue. They appear as four
**sources**, not effects, so look under Sources in the browser rather than Effects.

Install all four or install one. They share no state and none of them needs the others.

## Read this before you trust a reading

**FFGL cannot give a plugin the audio these displays need.** The plugin API offers exactly
one audio input: a buffer of N magnitude bins of a **mono sum**. No phase, no channels, no
time-domain samples.

A goniometer needs left and right as waveforms. Per-band width needs the complex spectrum of
each channel separately. A surround rose needs six. None of that can be recovered from a mono
magnitude spectrum, and a plugin that guessed would draw four plausible pictures of nothing.

So Spasis opens **its own capture device**, and that's the one piece of setup it needs. Until
you point it at something, three of the four displays have nothing real to draw.

## Setting the audio up

**Audio Input** is the control that matters. It lists every capture device the machine offers,
plus `Resolume (mono)` at the top.

- **`Resolume (mono)`** is the default. It uses the host's own FFT, needs no setup, and works
  in any host, but it can only drive **Balance**. Field, Rose and Width will show their
  graticule at full brightness and nothing else, on purpose: an empty instrument rather
  than a black frame.
- **Anything else** is a real capture device. A loopback such as
  [BlackHole](https://existential.audio/blackhole/), a Dante Virtual Soundcard, or an
  interface with the desk feeding it.

**Rescan Inputs** re-reads the device list. From v0.1.3 Spasis reads the list **once per Arena
session**, when the first Spasis source is made, and again only when you press Rescan Inputs.
So a device you plug in after Arena has started **won't appear in Audio Input until you press
Rescan Inputs**, in the source you want to use it in. Sources you add after that see it too.
(Up to v0.1.2 every new source read the list for itself, and the time that took is what
crashed Arena when a source was opened from a preset.)

Devices are remembered by name rather than by position, so a rescan won't silently move your
selection onto a different box.

**Speakers** tells Spasis what the channels *mean*:

| Setting | Layout |
|---|---|
| **Auto** | Follow the channel count the device reports |
| **Stereo** | ±45° (see below) |
| **Quad** | Four corners |
| **5.1** / **7.1** | The usual film layouts; LFE contributes a level and never a direction |
| **Ring** | An even ring of whatever **Max Channels** allows |

**Max Channels** caps how many channels are opened, 1 to 8. A device offering more is capped
rather than refused: a 112-channel L-ISA bridge opens as 8.

### Why stereo is ±45° and not ±30°

This is the most consequential number in the project, and it's there on purpose.

The field point for one instant is the amplitude-weighted sum of the unit vectors pointing at
each speaker. At ±45° that arithmetic comes out as exactly `(side, mid)`, which *is* the
classic goniometer: mono straight up the vertical axis, out-of-phase flat along the
horizontal. The generalised law and the instrument every engineer already owns are the same
thing, and they're only the same thing at 45°.

At the ITU ±30° the same law puts a hard-panned channel at 30°, and the picture stops matching
the meter bridge you're used to. That's measurable, and it's measured: the harness fails if
either angle moves.

## Shape and Style

Every one of the four takes the same two controls, and they behave the same way in all four.

| **Shape** | |
|---|---|
| **Circle** | The full circle |
| **Half Circle** | The front half only — the natural frame for a surround layout |
| **Raster** | The whole frame, plotted left to right |

| **Style** | |
|---|---|
| **Scope** | An oscilloscope trace — the path itself |
| **Bars** | A bargraph |
| **Particles** | Points rather than a line |

Four displays × three shapes × three styles is thirty-six pictures out of one set of controls.

![Field, half circle, particles](sheet/field-half-particle.png)

## The controls

| Control | Default | What it does |
|---|---|---|
| **Gain** | 0.5 | How far a given level pushes the trace out. It is a decibel control, not a linear one: the slider spans **−12 dB to +24 dB**, so the centre default is +6 dB and each tenth of the slider is another 3.6 dB. Raise it for quiet programme. |
| **Thickness** | 0.3 | Line or bar weight; point size in Particles. |
| **Inner Radius** | 0.12 | The hole in the middle of a circular plot. |
| **Rotation** | 0.5 | Turns the whole plot through a full turn. The centre default is upright; either end is a half turn. |
| **Persistence** | 0.6 | How long previous frames stay, as a **half-life from 20 ms to about two seconds**. It never reaches truly instantaneous — 20 ms at the bottom of the travel is roughly one frame — and the top of the travel is a long phosphor trail. |
| **Hue** · **Saturation** · **Brightness** | 0.5 · 0.65 · 1.0 | The trace colour. |
| **Background** | 0 | Background opacity. At zero the background is transparent, so only the trace and graticule composite over whatever is underneath. The graticule is drawn fully opaque, so over a transparent background it shows as solid dark-grey lines. |
| **Lobes** | Field | **Rose only.** *Field* draws energy against direction as one continuous shape; *Speakers* draws a lobe per speaker. |

A parameter change never clears the capture ring, so nothing goes blank while you are dialling
something in. A change of *geometry* does clear the persistence trail, or the old shape would
smear into the new one.

Two things changed in v0.1.3 that you may notice in a show you built on an earlier version:

- **Trails over a transparent background are as bright as the trace.** Up to v0.1.2 every soft
  part of the trace (which is all of the persistence trail) was darkened by its own
  transparency a second time on its way to Resolume, so at Background 0 the trails almost
  vanished over the layer underneath. Spasis now hands Resolume straight alpha, which is what it
  reads from a source.
- **Persistence and the meters run at the speed you set.** Resolume draws each instant several
  times, for its preview, its output and its thumbnails. Each of those draws used to decay the
  trail and move the meters on, so trails were a fraction of their set length and the meters
  fell several times too fast. A repeated draw now just redraws what's there. If you had turned
  Persistence up to make up for it, turn it back down.

Spasis also no longer guesses the unit of the host's clock from a single step. It measures it
against the real clock, and a host that never sends a time at all runs on real time.

![Rose, circle, bars — energy by direction](sheet/rose-circle-bars.png)

## Reading each display

**Field** is the goniometer. Mono material climbs the vertical axis. Anything out of phase
lies along the horizontal. A hard-panned channel sits at 45°. A wide mix fills the circle; a
narrow one collapses toward the vertical.

**Rose** is level against direction. In *Field* mode it's a continuous shape showing where the
energy is; in *Speakers* mode it's one lobe per speaker, which is the view that answers "is
anything actually coming out of the surrounds".

**Width** plots stereo width against frequency, low at one end and high at the other. A
typical mix shows correlated bass and decorrelated air: narrow at the bottom, wide at the top.
It's the display that shows a mono-ed bottom end at a glance.

![Width against frequency: correlated bass, decorrelated air](sheet/width-raster-scope.png)

**Balance** is tonal balance, and it's the only one of the four that works on the default
`Resolume (mono)` input.

![Balance, raster, bars](sheet/balance-raster-bars.png)

## Presets in Resolume's preset menu

Spasis has no Preset control of its own, so every preset in Resolume's preset menu (the
dropdown at the top of the source's panel) is one Spasis adds for Arena and Avenue. From v0.1.3
each of the four sources has five, and Rose has a sixth:

| Preset | Look |
|---|---|
| **Phosphor Scope** | Circle, Scope, a long green phosphor trail. |
| **Bar Ring** | Circle, Bars, round a wide hole in the middle, in blue. |
| **Particle Cloud** | Circle, Particles, in violet. |
| **Amber Dome** | Half Circle, Bars, in amber: the front half, for a surround layout. |
| **Raster Wall** | Raster, Bars, across the whole frame with a short trail. |
| **Speaker Lobes** | **Rose only.** Circle, Bars, with Lobes on *Speakers*: one lobe per speaker. |

Each sets the whole look (Shape, Style, Gain, Thickness, Inner Radius, Rotation, Persistence,
Hue, Saturation, Brightness, Background and Lobes), and every one leaves **Background at 0**, so
the display composites over whatever is underneath (with the graticule as solid dark-grey
lines; see [the controls](#the-controls)).

They leave the audio alone: **Audio Input**, **Speakers**, **Max Channels** and Resolume's own
**Audio** buffer stay as they are. Picking a preset never changes which device a source is
listening to or what layout it assumes.

There's nothing to install. The first time Arena or Avenue loads Spasis, it writes them into
`Documents/Resolume Arena/Presets/Sources/SW Spasis Field/`, `SW Spasis Rose/`,
`SW Spasis Width/` and `SW Spasis Tonal/` (Avenue's own folder in Avenue) before Resolume reads
that folder. Loaded anywhere but Resolume, it writes nothing.

Spasis only replaces a preset it wrote and you haven't changed. Edit one and yours stays; delete
one and it stays gone. Delete a source's folder to get all of its presets back, or set
`STOATWORKS_ARENA_PRESETS=off` in the environment Resolume starts in to stop it writing anything.

## If it looks wrong

**Arena quits when you open a Spasis preset.** On macOS that's v0.1.2 or earlier, and it
happens with any preset, including ones you saved yourself. Update to v0.1.3. On Windows:
in Arena 7.27.1 in a virtual machine with no graphics card, the CI build loads all four plugins with their 22 controls as they should be, draws, and lists all 21 presets, each recalling exactly, with no crash (the old builds weren't tried there).

**A device you've just plugged in isn't in Audio Input.** Press **Rescan Inputs**. Spasis
reads the device list once per Arena session, so nothing plugged in after Arena started is
listed until you do.

**Three of the four show only the graticule.** Audio Input is still on `Resolume (mono)`.
That path physically can't supply what Field, Rose and Width need, so they draw an empty
instrument on purpose. Point Audio Input at a real capture device.

**It says the input is silent.** The device opened, it's running, and it has returned
bit-exact zero for three seconds. On macOS the most likely cause is **microphone permission**,
which belongs to *Resolume*, not to the plugin, and a host without it isn't given an error.
It's handed a device that opens, runs, and returns zero forever. Check Resolume under
**System Settings › Privacy & Security › Microphone**.

The other two causes look identical to the code: a Dante receiver that isn't patched, and a
loopback device with nothing routed to it.

**The field sits at an angle nothing explains.** Check **Speakers**. A layout that doesn't
match the feed puts the channels at the wrong angles, and the picture is then a correct
drawing of the wrong assumption.

**Nothing appears at all, and the graticule is missing too.** That isn't a routing problem.
Look in the log (`~/Library/Logs/spasis/` on macOS, `%LOCALAPPDATA%\spasis\logs\` on
Windows) for a shader that failed to compile. FFGL gives a plugin no way to put a message
on screen, so the log is the only place it can say so.

## Licence

MIT. Spasis is free, and if it earns its place in your rig you can
[support the work](https://stoatworks-labs.com/support).
