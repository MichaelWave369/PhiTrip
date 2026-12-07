# ΦTrip — First Light (R0.1)

An original, native procedural psychedelic visualization engine from PHI369 Labs.
No browser, video files, AI inference, telemetry, or network calls at runtime.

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
| + / - | Change motion speed |
| Q | Cycle shader complexity |
| H | Shift palette |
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
