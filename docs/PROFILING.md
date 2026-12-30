# Profiling Tessel

Two profiling paths are available:

1. **Host launcher flamegraph** — CPU call-stack profile of the real C++ launcher drawing code on the Linux host.
2. **PS4 startup timeline** — lightweight timestamp spans from `launcher.log` covering launcher startup and the Play-to-Minecraft-display path.

Neither path changes game files, launches Minecraft on the host, or requires PS4 kernel/exploit changes. The host profile measures the launcher UI code, not the PS4's JVM/Mesa/Minecraft runtime; the PS4 timeline measures the real console boot/launch path.

## Host launcher flamegraph

Requirements: `clang`/`clang++`, `pkg-config` with `freetype2`, `gprofng` (GNU binutils), and `assets/font.ttf`.

```sh
tools/profile_launcher.sh
# or choose an output directory / workload duration:
TESSEL_PROFILE_SECONDS=5 tools/profile_launcher.sh build/profile
```

The script builds `build/launcher_profile` from `tools/profile_launcher.cpp` and the host-preview `LauncherUI` code with `-O2 -g -fno-omit-frame-pointer`, runs a synthetic workload that cycles through the launcher pages (`draw_dynamic()` over a pre-painted backdrop, matching the PS4 steady-state frame path), collects a `gprofng` clock profile, and converts the gprofng call tree to a self-contained SVG flamegraph.

Outputs in `build/profile/` (or the supplied directory):

- `workload.log` — frame count and average host frame time
- `calltree.txt` — `gprofng display text -calltree` output
- `flamegraph.svg` — open in a browser; hover a frame for total, self time and percentage of CPU
- `launcher_profile.er/` — gprofng experiment data

You can also render a flamegraph from an existing gprofng call tree:

```sh
python3 tools/flamegraph.py --gprofng-calltree calltree.txt --output flamegraph.svg
```

The host benchmark uses synthetic UI data and a simulated 1920×1080 Scene2D framebuffer, so use it to find hot drawing/text/layout code in the launcher and to compare changes on the same machine. It is not a prediction of PS4 in-game FPS or JVM startup time. For real console launch timing, use the timeline below.

## PS4 startup timeline

The launcher emits compact marks to `/data/tessel/launcher.log`:

```text
timeline: launcher:init t=0ms
timeline: init:natives_sync t=0ms
timeline: init:runtime_sync t=12ms
timeline: init:auth t=18ms
timeline: init:profiles t=25ms
timeline: init:migrate t=31ms
timeline: init:leftovers t=37ms
timeline: init:verify t=41ms
timeline: init:crash t=45ms
timeline: init:whats_new t=50ms
timeline: launcher:ui t=55ms
timeline: launcher:input t=58ms
timeline: launcher:loop t=92ms
timeline: launch:request t=913ms
timeline: launch:prepare t=920ms
timeline: launch:loading t=947ms
timeline: jvm:load t=958ms
timeline: jvm:configure t=1012ms
timeline: jvm:init t=1033ms
timeline: jvm:create_vm t=1062ms
timeline: jvm:setup t=6950ms
timeline: jvm:start_main t=7020ms
timeline: game:display_ready t=40218ms
```

- `launcher:init` → `init:natives_sync` → `init:runtime_sync` → `init:auth` → `init:profiles` → `init:migrate` → `init:leftovers` → `init:verify` → `init:crash` → `init:whats_new` → `launcher:ui` → `launcher:input` → `launcher:loop` cover launcher process startup. The `init:*` marks split native/runtime sync, account/profile load, one-time permission migration, leftover world cleanup, background verify setup, crash report loading and What's-new setup.
- `launch:request` → `launch:prepare` → `launch:loading` cover the Play flow.
- `jvm:load`, `jvm:configure`, `jvm:init`, `jvm:create_vm`, `jvm:setup`, `jvm:redirect`, `jvm:exithook`, `jvm:find_main`, `jvm:args`, `jvm:start_main` split JVM setup, diagnostics, stream redirect, shutdown-hook install, Main class lookup and argument setup.
- `game:display_ready` is emitted by the loading-screen watcher when the game's `libSDL3.so` display module appears, giving the end of the startup timeline (Play → first display). `jvm:main_return` is recorded after the game process/launcher returns and is ignored when a display-ready mark is present.

The marks are always written (about 15 short lines per launch) and are independent of verbose native logging. Fetch the log from the console, then render the SVG:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
python3 tools/startup_timeline.py launcher.log --output build/startup_timeline.svg
```

The tool keeps the latest launcher run that contains launch activity (important because Tessel relaunches after the game exits and appends another startup-only run), prefers the Play → display span, and falls back to launcher startup when no launch marks are present. Use `--view launcher` to force the startup span or `--view launch` to force the launch span:

```sh
python3 tools/startup_timeline.py launcher.log --view launcher \
    --output build/startup_launcher.svg
```

The SVG shows each phase as a horizontal bar with its duration; hover a bar for absolute start/end times and percentage of the span. This makes it direct to see whether time is in launcher preparation, JVM creation, or Minecraft class loading/bootstrap (`jvm:start_main` → `game:display_ready`).

## Notes and limitations

- The host harness includes only the launcher modules needed for the UI pages; background workers (network, install, world copy) are represented by their UI states rather than run.
- The PS4 timeline is a high-level phase timeline, not a native CPU flamegraph. Linux `perf` is unavailable on Orbis; sampling JVM/Java frames or native PRX stacks on-console would need separate opt-in instrumentation.
- `make test` covers the flamegraph parser/renderer, the timeline parser/renderer, startup mark formatting and the instrumentation hooks.
