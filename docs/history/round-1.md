# Round 1 — early releases v1.00–v1.08 (pre-Round-2)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Repository tags `v1.00`–`v1.08` are present in git; the detailed early release notes and deployment notes preserved from HANDOFF are below. The numbered round diary starts at Round 2 (v1.09).

## Tessel repository / deployment status (old HANDOFF section)

Repository, package metadata, UI text, logs and runtime paths now use **Tessel**
(`TITLE=TESSEL`, `TITLE_ID=TESS00001`,
`CONTENT_ID=IV0000-TESS00001_00-TESSEL0000000000`, data root `/data/tessel`,
`tessel_vk_cursor_state`). The public repo is
`https://github.com/MaCHeaMaRoBi/tessel` with fresh single-commit history; the
old ps4mc repo remains private as remote `legacy`.

The `/data/tessel` migration and package **1.06** deployment details remain as
previously recorded: the old `/data/ps4mc` path no longer exists, `/data/tessel/jvm_extra.txt`
points `--patch-module` at `/data/tessel/jdkpatch`, and a partial fresh 26.4.1
install created during the transition was preserved at `/data/tessel_new_backup`
(its 26.4.1 client jar was moved into `/data/tessel/versions/26.4.1`). Packages
1.06 and 1.07 were built/published; 1.08 and the 1.09 release included the
rebuilt native PRXs staged locally under `assets/` for the package.

Version-compat (merged into `main`, package/launcher version 1.07): the launcher
reads the version JSON's `org.lwjgl:lwjgl` version and, for LWJGL 3.2.2 clients
such as 1.16.5, selects `/data/tessel/natives-lwjgl/3.2.2/` instead of the
modern native set. `natives_sync` installs the bundled legacy PRXs there
(`liblwjgl322.so`, `liblwjgl_opengl322.so`, `liblwjgl_stb322.so`, `liblwjgl_tinyfd322.so`,
`libglfw322.so` staged from the legacy LWJGL 3.2.2 build and the owned
`native/src/glfw_shim.c` GLFW-over-SDL3 shim). `libGL.so.1` also exports
`glXGetProcAddress`/`glXGetProcAddressARB` for LWJGL 3.2.x GL loading. 1.16.5
menu/world have been tested on console with direct native uploads; the rebuilt
legacy PRXs are bundled in 1.08 and the native legacy set is hardware-confirmed,
while other LWJGL versions and LWJGL 2-era versions are outside the verified scope.

New in 1.08: rebuilt and re-bundled native PRXs from the audited `native/src`
fixes; hardware-confirmed:

- SDL3 `libSDL3.so`: diagnostic logging gating, IME/input/Vulkan bridge
  hardening, stub cleanup.
- GL `libGL.so.1`: proc-address shim plus verbose GL tracing gated off by
  default.
- OpenAL `libopenal.so`: parameter validation, resampling and queue/locking/close
  safety.
- LWJGL `liblwjgl.so` and legacy `liblwjgl322.so` (plus relinked legacy set):
  Orbis dlopen/path/dlclose registry hardening, executable libffi closure
  allocator/free-list reuse, and `ffi_stub` version fix.
- Vulkan `libvulkan.so.1`: loader shim and diagnostic gating.
- JNA `libjnidispatch.so`: `errno`-backed last-error handling and ABI assertions.
- Legacy GLFW path: 1.16.5 chat/command keys open the SDL IME, and
  Triangle/Options screen transitions keep their pad edges latched until release
  so menus do not repeatedly toggle while the button is held.

Shared `orbis_contract.c` atomic initializer/thread-lock state and `orbis_tls.c`
zeroed TLS blocks were rebuilt into the affected PRXs (including the legacy
GLFW/OpenGL/STB/TinyFD relinks). The affected PRXs are staged in `assets/`
(gitignored) and the 1.08 version stamp makes `natives_sync` copy them into
`/data/tessel/natives/` and `/data/tessel/natives-lwjgl/3.2.2/`.

## Early release notes (old HANDOFF "New in 1.07" through "New in 1.03")

New in 1.07 (released as v1.07): loading screen
during JVM/Minecraft startup (`src/loading_screen.{cpp,h}`,
`tessel_copy_active_framebuffer` in `src/text_render.cpp`, shown after pressing
Play (online/offline)), the merged version-compat
LWJGL 3.2.2 legacy support above, `-Dminecraft.launcher.version=1.07`, and the
`.tessel-installed` completion marker with legacy-layout size-check migration
(a version only counts as installed after all required files verify and the
marker is written atomically).

New in 1.06: package also bundles the Orbis OpenJDK 25 runtime + jdkpatch as
`assets/jre-runtime.bundle` (generated with `tools/make_runtime_bundle.py` from
the deployed runtime/jdkpatch; staged locally, gitignored). `src/runtime_sync.cpp`
extracts it to `/data/tessel/jre/25` and `/data/tessel/jdkpatch` on first launch
or version change, and creates `/data/tessel/jvm_extra.txt` if missing. Pressing
Play (online/offline) with an uninstalled active version now auto-downloads
`client.jar`, runs the normal verified install job, then launches automatically;
finishing any install also makes that version's profile active. Fresh install
`.pkg` -> launch -> press Play (offline) downloads MC 26.4.1 from Mojang and starts
it without manual runtime/PRX setup (online Play still requires account/sign-in).

New in 1.05: the package now bundles the owned native PRX shims (`assets/lib*.so*`)
and the launcher copies/updates them into `/data/tessel/natives/` on first launch
or package-version change via `src/natives_sync.cpp` (stamp
`.tessel_natives_version`), so installing the `.pkg` gives the same native stack
without separate PRX uploads; the Versions page hides snapshot entries by default.
Build note: deployed PRXs are staged locally under `assets/` (gitignored) before
`make` packages them.

New in 1.04: Settings -> Report a bug opens the GitHub new-issue page in the PS4
web browser; editing existing Minecraft text fields now opens the PS4 IME
prefilled with the current field text (captured via synthetic Ctrl+A/C copy into
the shim clipboard) so backspace/editing works and confirming replaces the old
selection; empty fields stay empty. Vulkan WSI now calls `sceGnmSubmitDone()`
once per present by default (after the GPU-idle wait; `ORBIS_SUBMIT_DONE=0` is a
debug opt-out) because the PS4 driver expects it from a GPU-using app and without
it closing from the PS button could end in CE-34878-0.

New in 1.03: left-stick scrolling sampled once per UI frame (no queued double
moves/random skips), chat IME confirm with R2 now also sends Enter so Minecraft
sends the message and closes its chat box, and Settings -> Diagnostic logging
(`/data/tessel/diagnostics.cfg`) toggles verbose `vk_shim.log`/`mesa.log`/`sdl.log`
off by default (libvulkan/libSDL3 read the cfg at startup; Mesa uses `MESA_LOG=null`
and `/dev/null` when disabled). Also includes profiles, Controls, offline rename,
clean cursor and all 1.02 features: clean exit via
`sceSystemServiceLoadExec("exit", NULL)` after the game returns instead of
idling/JVM `System.exit(-8)`, controller mapping aligned with the PS4 console
layout (see README), Settings -> Controls persisted in `/data/tessel/controls.cfg`,
faster time-based D-pad hold repeat, 26.4.1 target, launcher Profiles page
(`/data/tessel/launch_profiles.cfg`) selecting the version used by Play
(online/offline), version-aware classpath selection from each version JSON, Accounts ->
Rename offline account using the PS4 system IME dialog, and a smooth anti-aliased
software cursor (white arrow, dark outline, soft shadow).
Profiles are auto-added for installed versions under `/data/tessel/versions/`;
non-default profiles use separate `/data/tessel/games/<name>` folders. Launching
older versions such as 1.16.5 still depends on Orbis JDK 25 and the PS4 native PRX
stack being compatible with that client (the first legacy 3.2.2 native set is
merged on `main`; 1.16.5 menu/world tested via direct native uploads, native
fixes and bundled 1.08 legacy set hardware-confirmed).

## Baseline / working state carried into 1.09 (from old HANDOFF Working state)

- Launcher UI (OpenOrbis Scene2D + FreeType, `src/launcher_ui.h` with
  `src/main.cpp` integration), controller navigation, logging, network test,
  version list, SHA-1/size-verified download/install of Minecraft 26.4 (67
  libraries, 5,404 assets, `client.jar`; current version target 26.4.1).
- Orbis OpenJDK 25 runtime at `/data/tessel/jre/25/`; `src/jvm_runner.cpp` loads
  `lib/server/libjvm.prx` and invokes `net.minecraft.client.main.Main` with JVM
  options/game args built by `src/mc_launch.cpp`.
- Full offline and online Play launch path works on hardware with the native PS4 PRX
  stack. `-Dos.name=FreeBSD` is required for LWJGL platform detection; the Orbis
  JDK's `jdk.net.ExtendedSocketOptions` checks for `"Orbis"`, so multiplayer/LAN
  discovery requires a minimal `jdk.net.BsdSocketOptions` patch class loaded via
  `--patch-module=jdk.net=/data/tessel/jdkpatch` in `/data/tessel/jvm_extra.txt`.
- Rebuilt 1.08 native PRX fixes are hardware-confirmed: SDL3, GL, OpenAL, LWJGL
  (modern + legacy 3.2.2), Vulkan, and JNA. The v1.08 package bundles these
  rebuilt binaries in `assets/` and syncs them on first launch/version change.
- Native RenderPearl Vulkan is working via RADV/Orbis (`libvulkan.so.1` PRX), VMA
  PRX and Mesa `wsi_orbis` zero-copy scan-out. In-world runs at the 60 FPS cap with
  Fancy visual toggles preserved; CPU load is roughly 1–1.5 cores in world vs 4–5
  on the old GL/zink path. `options.txt` profile keeps render distance 6,
  simulation distance 5, maxFps 60, Vsync, AO/clouds/leaves/fog/shadows/mipmaps.
- Software cursor visible in menus/world via `tessel_vk_cursor_state` exported from
  `libvulkan`'s WSI; cursor drawing into the scan-out image flushes touched cache
  lines (`clflush`/`sfence`) to prevent striped cursor rows.
- Default **PS4 IME on-screen keyboard** works in Minecraft text fields. Package
  `param.sfo` `ATTRIBUTE = 2` (`enter_button_cross`) makes the common dialog use
  **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**. The user confirmed
  the keyboard works; the launcher's rebuilt package is uploaded to `/data/pkg/`.
- Redesigned launcher UI built and packaged in 1.09 (`make test`, PS4 build).
  Launcher text uses the owned alpha-blended FreeType renderer
  (`src/text_render.cpp`) instead of the stock `Scene2D::DrawText`, which ignored
  the background and rendered signed-char coverage values, producing
  dark/broken antialiased glyph edges.

## Loading screen (from old HANDOFF Active / known issues)

- **Loading screen**: implemented for Play (online/offline) (`src/launcher_ui.h`
  `draw_loading`, `src/loading_screen.{cpp,h}`, `tessel_copy_active_framebuffer`
  in `src/text_render.cpp`): paints "tessel / Starting Minecraft..." into
  Scene2D, copies the 1080p frame into a single 8 MiB GARLIC scan-out buffer,
  destroys Scene2D to release its memory/video-out before the JVM, then releases
  the loading buffer from a watcher thread when `libSDL3.so` appears in the
  process module list (Minecraft display init). Included and hardware-confirmed
  in 1.09.
