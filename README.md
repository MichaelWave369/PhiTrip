# PhiTrip - Share Clips (R0.17)

An original, native procedural psychedelic visualization engine from PHI369 Labs.
No browser, video input, AI inference, telemetry, or network calls at runtime.

## What works in this baseline

C++23, SDL 3.2.24 (pinned commit), SDL GPU, HLSL compiled to SPIR-V, Vulkan.
A single fullscreen triangle is drawn per frame. Nine analytic shader formations
blend automatically with smooth six-second transitions every 36 seconds:

1. Nested pockets
2. Fractal orbit
3. Liquid interference
4. Orbital particles
5. Resonant geometry
6. Recursive kaleidoscope
7. Spectral interference
8. Endless tunnel
9. Confluence

These are procedural effects, not physical fluid/particle simulations or clones
of a proprietary screensaver. No audio input or feedback buffers in R0.1.

## Liquid Trails (opt-in)
Press **T** in the regular app to toggle the same curling afterimages on all nine scenes, without changing the scene or autoplay. Trails carry through automatic crossfades; manually selecting a different scene, restarting autoplay, disabling trails, or resizing the feedback surface resets its history. Space freezes the effect. Trails are off by default and unavailable in screensaver mode. Use **--trails** to start with trails in autoplay, or combine it with **--scene**.

The effect uses three GPU textures capped at 1280 × 720 apiece. If the required format or resources are unavailable, PhiTrip returns to the original render. No audio, capture or network access was added. Bounded smoke: `PhiTrip --scene 6 --trails --frames 120`.

Visual controls start with original symmetry, trails off, and 0.8× speed. The default trail half-life is the original 0.40 seconds; the title bar shows the setting. Symmetry changes clear the old trail so mirrored scenes do not briefly inherit the previous geometry. Speed changes animation only, not autoplay timing.

## R0.2: Liquid Dimensions

In the regular app, press **V** (or **Shift+V** to go back) to cycle ten trail styles: original Liquid,
Inward, Outward, Vortex, Melt, Echo, Prism, Reverse, Diffuse and Recursive. V turns trails on if needed;
**T** toggles them without losing the selected style. Recursive is a bounded nested feedback effect.
**G** cycles three glow strengths plus Off. **Z** cycles fixed zoom levels and a slow breathing zoom.
**R** cycles clockwise, counterclockwise and Off; **D** adds two strengths of layered parallax (not stereo 3D).
All controls work across all nine formations and autoplay. The title bar shows settings in windowed mode.
The original look is the startup default. Depth adds a second formation evaluation and glow adds a post-pass;
use **Q** to reduce formation complexity if needed. No new controls activate in screensaver mode.

## Audio-reactive mode (Windows)

Press **A** in the regular app to toggle audio reactivity. PhiTrip listens to the Windows default playback output: music from browsers and players and anything else audible on that device. The title bar shows **Audio: System** when active. It does not open a microphone, save sounds, or send data. Playback on a different output is not captured. If you change Windows outputs or see **Unavailable**, press **A** to reconnect. Silence fades back to the original motion. No capture starts by default or in screensaver mode. Audio reactivity is Windows-only; the visual controls work without audio.

## R0.3: First Resonance

With Windows playback enabled (**A**), **B** cycles response strength 1x, 1.5x, 2x, and 0.5x.
**N** toggles beat ripples independently of the three existing audio bands. The title bar shows
approximate BPM only after sufficiently regular onsets; silence, inconsistent intervals, or a
capture discontinuity clear the estimate. The detector measures bass-weighted energy rises, not
isolated kick drums or vocals. Half/double-time interpretations and missed beats are possible;
BPM does not change the autoplay clock. No audio processing begins before A.

## R0.4: Chromatic Genesis

Press **Tab** for the on-canvas Control Deck. Up/down selects a row, left/right changes it,
and Enter activates the highlighted option. Mouse: click the left or right half of a row
to decrease or increase its setting. All keyboard shortcuts still work when the deck is closed.
**C** cycles six palettes, **M** toggles a second formation (choose the formation and its
blend in the deck), and **X** rolls a new look. Mixing is compositing, not a new simulation.

The deck offers explicit save/load and Reset; see Infinite Canvas below for the favorite bank.
The app does not load presets at startup. Presets contain only visual
settings and response strength/beat-ripple preferences. Loading can never start playback capture,
change fullscreen, or activate the deck in screensaver mode. A separate **A** press is still
required for capture. The alpha-blended deck is drawn after the feedback pass, so it never becomes
part of the trails.

## R0.5: Living Geometry

**L** cycles Off, Coral, Veins and Maze. **Shift+L** goes backward. **K** reseeds an active
layer. It grows over whichever formation you already have running; try it with trails and
the Ocean or Ultraviolet palette. **Space** freezes both layers. The original nine formations,
autoplay, audio opt-in, and Control Deck remain. A favorite can store the style and seed, but not the evolved field.

This is a stateful Gray-Scott reaction-diffusion simulation on a wrapped 256 x 144 grid using
two 16-bit floating-point GPU textures. Its clock is fixed-rate, with a cap of eight updates
per frame; on a slow device it may run slower rather than accumulating work. If the required GPU
format or allocations are unavailable, the layer stays off. It is off at launch and unavailable
in screensaver mode. This is not a physical fluid, particle, or biological model.

## R0.6: Infinite Canvas

**E** starts/stops Evolution. **J** cycles Slow (12 seconds), Flow (7) and Wild (3.5).
Each step changes one neighboring visual setting and eases to it over about 1.35 seconds.
It explores hue, zoom, glow, depth, speed, trail persistence, and mix amount if a mix is on.
It does not switch formations, enable trails or audio, or change playback and fullscreen.
**Space** pauses evolution as well as visual motion. **Y** stops Evolution and restores the
previous look (up to eight in-memory revisions). Manual edits remain available.

**U / Shift+U** selects one of nine favorite slots. **P** explicitly saves the selected slot (replacing
only that slot), **O** recalls it and stops evolution. A favorite stores the visual recipe and Living
Geometry style/seed, not the running simulation, audio, or automated state. If you save during a
glide, the target settings are saved. Slot 1 reads a legacy R0.4/0.5 preset only when no new slot 1 file
exists; new favorites never overwrite the legacy preset. Nothing is loaded or started automatically.
The new controls are also in the Control Deck, and are inactive in screensaver mode.

## R0.7: First Immersion

In windowed mode, **F3 / Shift+F3** moves the window forward/back through SDL's display list.
Restore a maximized or fullscreen window first. Press **F** afterward to go fullscreen on the
chosen display. This moves PhiTrip's single window; it does not change monitor modes, span
a panorama, or provide stereo, HDR, or OpenXR.

On Windows, connect a MIDI controller and press **F2** to cycle through available inputs, then Off.
**Shift+F2** stops input immediately. The current input index appears in the title and as a message
if the Control Deck is open. Configure your controller to send standard 7-bit MIDI control changes
on any channel. CC 1–8 map to hue, speed, glow, zoom, depth, trail persistence, mix amount, and audio
sensitivity, respectively. A knob change takes over from Evolution. Inputs never enable audio
capture or change display, preset, or filesystem state. No MIDI output, SysEx, MIDI learn, or
input saved across launches. Unplug/replug requires manual reselection. Both new controls are
disabled in screensaver mode.

API references: [Windows MIDI input](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-midiinopen),
[MIDI data message](https://learn.microsoft.com/en-us/windows/win32/multimedia/mim-data),
and [SDL window positioning](https://wiki.libsdl.org/SDL3/SDL_SetWindowPosition).

## Build

Requirements: CMake 3.24+, C++23 compiler (VS 2022 on Windows, GCC 14 tested for
core), Git, glslangValidator (or glslang), Vulkan-capable graphics driver.
On Windows, install the official Vulkan SDK or glslang via vcpkg and put the
compiler on PATH. On Ubuntu, install build-essential, ninja-build, glslang-tools,
libvulkan1, and SDL's platform development dependencies.

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

Run the installed PhiTrip executable from dist; shaders are compiled into the executable.
Use `--fullscreen`, `--fps 30`, `--scene 1` through `--scene 9`, or
`--frames 120` for a bounded rendering smoke test (submitted frames, not GPU timings).

| Key | Action |
|---|---|
| 1–9 | Select formation |
| 0 | Autonomous rotation |
| Space | Pause animation |
| + / - | Change motion speed (0.1–4.0×) |
| Q | Cycle shader complexity |
| H | Shift palette |
| T | Toggle Liquid Trails (regular app only) |
| A | Toggle audio reactivity from Windows playback (regular app only) |
| [ / ] | Shorten / lengthen trail decay (0.10–3.20 seconds half-life) |
| S | Cycle Off → Double → Quad → Spiral → Hex → Off |
| F | Toggle fullscreen |
| Escape | Exit |

Windows builds also copy the executable to PhiTrip.scr. Try
`dist\PhiTrip.scr /s` for fullscreen saver mode (30 FPS cap, primary display).
Use `/c` for help. Embedded control-panel preview (/p), persistent settings,
and multi-monitor coverage are deferred; do not install as the system saver
until native Windows integration has been tested. The shader binaries are embedded.
No system files or registry are modified.

## Efficiency and evidence

- Fixed vertex count, no per-frame heap allocation in application rendering code.
- Uniform-only animation state, bounded shader loops, no CPU pixel processing.
- Vsync, frame cap and reduced saver complexity. The GPU is still active; this
  is not a display sleep substitute. No automatic inference contention detection.
- Test-only configuration: `cmake -S . -B build-core -DPHITRIP_BUILD_APP=OFF`.
- Build CI compiles Linux and Windows targets, validates shaders on Linux, and
  attempts a bounded software Vulkan smoke test. Native RTX 5070 timings,
  display compatibility and Windows saver integration require WaveLab testing.
- Motion-sensitive users: effects contain moving high-contrast patterns; pause
  or exit if uncomfortable.

## Horizon

R0.2: native WaveLab baseline (GPU timings, p50/p95 frame times, power/VRAM,
4K at 30/60/120 FPS), Windows preview/monitor support.
R0.3: GPU-resident ping-pong feedback, actual compute field/particle simulations,
adaptive render scaling, frame budgets and lower-power idle mode.
R0.4: audio FFT and WASAPI loopback, optional MIDI, preset editor and transitions.
R0.5: D3D12/Metal shader variants via SDL_shadercross, backend parity benchmarks,
HDR and eventually optional VR. No performance superiority is claimed until
matched workloads are benchmarked.

Ledger Above Ego. Truth Above Slop.


## R0.8 New Worlds (first three formations)

**F4** switches between the original nine and New Worlds. In New Worlds,
**1** is Mandelverse, **2** is Magnetosphere, **3** is Singularity.
Key 4 opens Prism Observatory. Keys 5-9 are reserved in this bank. Key 0 autoplays only the active bank.
Direct launch: `--scene 10`, `--scene 11`, or `--scene 12`.

Mandelverse is a bounded raymarch through a 3D folded fractal, not stereoscopic VR.
Magnetosphere traces procedural field ribbons; it is not a magnetic simulation.
Singularity bends a procedural starfield around an abstract accretion disk;
it is not a physical lensing simulation. Existing trails, symmetry, audio,
palettes and depth are still available. **Q** reduces shader work if needed.
Old favorites still load; favorites saved with a New Worlds scene or mix
require this or a later compatible build. No new audio capture permissions.


## R0.9 Synesthesia (first matrix)

- **A** opts in to Windows playback audio. **F5** opens the matrix, **F6** switches
  between Classic response (startup default) and Custom. Neither F5 nor F6 starts capture.
- Click a cell or use arrows and Enter to cycle Off, Low, Medium and High.
  Shift-click or Shift-Enter cycles backwards. Multiple inputs can target one control.
- Bass, mids, treble, beat and blended energy can drive zoom, rotation, glow,
  warp, trail length and hue. A short attack and slower release smooth the routes.
- **T** enables trails separately, **N** mutes the beat input, and **B** keeps the
  existing overall sensitivity. It works in both formation banks. Matrix edits are
  session-only, separate from favorites. No audio is recorded or uploaded.


## R0.10 Living Universe (Dye Flow)

**L** cycles the living layers; **Shift+L** cycles backwards. From Off,
Shift+L selects **Dye Flow**. **K** reseeds it and **Space** freezes the field.
The original Coral, Veins and Maze layers are unchanged.

Dye Flow stores two dye concentrations on the GPU and transports them
through a prescribed vortex field at 60 fixed steps per second (bounded
catch-up). It is stateful dye advection, not a pressure-solved fluid solver.
It works without audio. With playback audio enabled, Classic bass or
Custom Warp routing can push the flow. Try **T** for an additional trail
over the dye. Changing formation does not reset the underlying dye field.

Favorites store the layer and seed, not the live dye field or audio state.
Older favorites remain readable. A favorite using Dye Flow needs R0.10 or later.


## R0.11 Visual DNA

Save two looks to different favorite slots (**U** selects a slot, **P** saves it).
Press **F7**, select Parent A and B with the arrow keys or click their rows,
then choose **Breed** and press Enter. Offspring cycles through nine variations.
Preview starts an audition; close with **F7** or **Esc** to restore the prior recipe.
Simulation and trail history restart when a recipe is previewed or restored.

**Save to free slot** publishes the selected offspring only to an empty slot
from 2 to 9, reserving slot 1 for legacy compatibility. It never replaces an
existing favorite. The file contains both exact parent recipes, their slot
numbers, the seed and offspring index, so it can be reopened without the
original parent slots. Saving requires a filesystem that supports hard links.
Normal favorites remain compatible; the Visual DNA recipe needs R0.11 or newer.


## R0.12 Timeweaver

- **F8** cycles the formation clock: Forward, Reverse, Hold, Half.
- **F9** cycles the living layer clock: Forward, Hold, Half, Double.
- Hold Shift with either key to cycle backwards. **Space** still pauses both.
- Try **Shift+L** from Off for Dye Flow, then **F8** once: the scene
  reverses while the dye keeps moving forward. **F9** once freezes the dye.
- The formation clock changes on the current frame without jumping time.
  Autoplay selection, audio, and trail decay do not reverse. Hold freezes
  procedural time, not audio modulation or trail feedback. The living clock
  does not rewind state. Clocks reset on relaunch and are not stored in favorites.


## R0.13 Touch Reality

**F10** opts in to local mouse interaction. Left-click makes a ripple in the
formation; up to four ripples can overlap and fade on their own. Enable **Dye
Flow** first (Shift+L from Off), then hold the left button and drag to stir and
deposit dye. A stationary click does not paint dye. Trails can retain the
visual echo with **T**. **Space** pauses the interaction, and a held living
clock keeps dye frozen. Pointer input is ignored by the art while a control
panel is open. Mouse input is session-only; nothing is recorded or saved.


## R0.14 Holographic Canvas

**F4**, then **4** opens **Prism Observatory** in New Worlds. Right-drag orbits
the camera; the wheel dollies and **F11** resets the view. Left-click still
makes a ripple if **F10** is enabled. The original nine Classic formations
and the existing New Worlds slots are preserved.

The Observatory traces perspective rays through a beveled prism, cutouts,
a core, orbiting rings, and a ground plane. Surface normals, shading and
occlusion are computed in 3D. It is a monoscopic desktop scene: not a
hologram, stereoscopic mode, or Quest/OpenXR integration. Camera changes
are session-only. **Q** lowers shader work if needed.

## R0.15 First Performance

Press **F12** to save a clean, full drawable-resolution BMP of the current
PhiTrip canvas, including the visible trails, glow and Living Geometry, but
without the Control Deck, other panels, cursor, or desktop. On Windows open
`%APPDATA%\PhiTrip\PhiTrip\Captures` to find each new `Still-*\PhiTrip.bmp`.
The window title reports success or failure and the log prints the saved path.
On other platforms use PhiTrip's SDL preference directory (`PhiTrip/PhiTrip`).

Only a requested frame allocates a readback target, bounded to 8,847,360 pixels
(with neither dimension above 4,096). Capture may briefly pause the visualizer
for readback and saving. It does not record audio or video, capture the desktop,
or upload anything. The app preference directory follows your OS settings.


## R0.16 Motion Clips

**Shift+F12** starts one short, silent clip of the PhiTrip canvas. Press
it again to stop early; otherwise it stops after five seconds. F12 still
saves a BMP. You'll see REC CLIP in the window title while it runs. The
result is a 640x360 uncompressed AVI at 20 fps in a new Clip-* folder under
the same Captures directory. Non-16:9 views are letterboxed. Slow or
minimized rendering can drop sampling slots and produce a shorter clip.
It records the actual animated visuals, including audio-driven effects if
you enabled them, without writing audio, UI, cursor or desktop pixels.

These files can reach about 66 MiB. A crash may leave a .partial file,
never a published AVI. No encoder installation is needed. For a compact
copy using an existing FFmpeg installation, you can optionally convert:

    ffmpeg -n -i PhiTrip.avi -c:v libx264 -pix_fmt yuv420p PhiTrip.mp4


## R0.17 Share Clips (Windows)

Press **Ctrl+Shift+F12** to take a clip and export a compact, silent
H.264 MP4 beside the original AVI. Press the shortcut again to stop early,
or let it stop after five seconds. The window title reports when the MP4
is ready. It has the same 640x360, 20 fps bounds as the original clip.
The original AVI is always retained, including when Windows Media Foundation
is missing or the export fails. Wait for the current export before starting
another clip; closing PhiTrip waits for that one export to finish.

**Shift+F12** still saves AVI only. **F12** still saves a BMP.
Nothing is uploaded, no audio is recorded and there is no FFmpeg dependency.
This release does not sync to a song or add a larger recording mode.
