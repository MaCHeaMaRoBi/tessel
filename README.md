# tessel

![Tessel](assets/branding/tessel/png/lockup_horizontal_dark_1600x480.png)

Native PS4 (Orbis) launcher and runtime stack for **Minecraft: Java Edition 26.4.1**.

Target: PS4 Slim, firmware 9.00, GoldHEN 2.4b18.14. No Linux and no kernel work.

This repository contains the owned C/C++ launcher, the PS4 native shims/PRX sources
used to run the official Java client, and host-side tests. It does not bundle game
files. Online **Play** uses the user's own Microsoft account and downloads game
files from Mojang's official servers. Do not add DRM/ownership bypasses or
unlicensed third-party code or binaries.

## Current status

Confirmed on hardware:

- Launcher UI, controller navigation, logging, network test, version list,
  SHA-1/size-verified downloads and install job.
- Microsoft device-code sign-in flow through Xbox Live/XSTS; online Play still
  depends on the user's Entra client ID being approved by Mojang.
- Play Offline local mode and full Minecraft launch via the Orbis OpenJDK 25
  runtime with the native PS4 PRX stack (current version target 26.4.1).
- Native **RenderPearl Vulkan** rendering through Mesa RADV/Orbis WSI (`wsi_orbis`)
  with the zero-copy scan-out path; game runs at the 60 FPS cap with Fancy visual
  toggles preserved.
- Rebuilt native PRX fixes shipped in **1.08** are hardware-confirmed: SDL3
  (`libSDL3.so`), GL (`libGL.so.1`), OpenAL (`libopenal.so`), LWJGL
  (`liblwjgl.so` and the legacy `liblwjgl322.so`/3.2.2 set), Vulkan
  (`libvulkan.so.1`), and JNA (`libjnidispatch.so`). The affected 1.08 PRXs are
  rebuilt from current sources and staged in `assets/` so package installs sync
  the fixed versions.
- Default **PS4 on-screen keyboard (system IME dialog)** for Minecraft text fields.
  The package `param.sfo` sets `ATTRIBUTE = 2` (Enter Button for the Common Dialog
  is Cross), so **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**.

### Round 2 hardening (in worktree; pending PS4 hardware confirmation)

These changes are implemented and host-tested. Round-2 test package **1.10**
is uploaded to `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` (SHA-256
`8a48250fb1b5d29c9919ef1d5112724ed31c998a13aad7ffc3fd2fa510cdf7e5`); it is
**not merged or released and still needs PS4 hardware verification**. (1.09
was installed and confirmed relaunch works for 26.4.1, but 1.16.5 below needs
the 1.10 shutdown-hook addendum.)

- **Fresh-process relaunch**: after Minecraft returns (or fails), the launcher
  requests `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` up to 3 times,
  then falls back to clean `"exit"` (up to 5 tries) and finally `_exit(0)`. A
  fresh process avoids the one-shot JVM's post-main shutdown watchdog window.
  Some versions (1.16.5) call `System.exit(0)` inside `Minecraft.stop()`
  instead of returning from main; 1.10 installs a JVM shutdown hook
  (`java/tessel/ExitHook.java`, embedded class bytes in
  `src/tessel_exit_hook_class.h`) via JNI before launching, whose native `run`
  requests the same `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` while
  the JVM is still in shutdown hooks. The 1.09 package returned to the home
  screen on 1.16.5 Exit Game because it lacked this hook; 1.10 is pending
  hardware confirmation.
- **Non-blocking background workers**: `src/async_job.{cpp,h}` provides one
  joinable worker per job with a generation counter and cooperative
  cancellation. Manifest loading, network test, `client.jar` download, install,
  installed-version check, device-code sign-in and token refresh run off the UI
  thread; workers are cancelled and joined before launch/teardown so stale
  results cannot update the UI.
- **Auth token refresh**: saved Microsoft refresh tokens are refreshed through
  the Xbox Live/XSTS/Minecraft chain on a monotonic deadline (wall-clock expiry
  persisted as `ms_expires_at`/`ms_expires_in`; handled across restart). Retry
  uses exponential backoff (1–60 s, max 5 attempts); `slow_down` adds 5 s;
  `invalid_grant` wipes in-memory tokens and removes `account.json`, while
  transient failures preserve them. `account.json` is written via a unique
  `O_EXCL|O_NOFOLLOW` 0600 temp
  file with `fchmod`, `fsync`, `rename` and directory fsync.
- **HTTP download security/resume**: `src/http_policy.{cpp,h}` enforces an exact
  HTTPS Mojang host allowlist (`piston-meta/piston-data/launchermeta/launcher.
  mojang.com`, `libraries.minecraft.net`, `resources.download.minecraft.net`,
  port 443 only), no automatic redirects, validated headers, per-operation
  libSceHttp timeouts (resolve 5 s, connect 10 s, send 15 s, receive 30 s),
  a 256 MiB single-file cap (4 MiB JSON cap) and serialized requests.
  Downloads use `.part` files with `Content-Range` validation, append resume,
  416 restart and keep only resumable partials. Orphaned legacy `.tmp` and
  unique `.tmp.<pid>.<seq>` atomic temp files are swept from
  versions/assets/libraries on download/install start; `.part` files are kept
  for resume and the sweep never relies on PS4 `st_mtime`.
- **PS4 file/stat ABI and atomic writes**: `src/fs_util.h` measures sizes by
  seek/tell (never `st_size`), masks the low 16 bits of `st_mode` (the OpenOrbis
  `struct stat` layout shifts fields on console) and creates unique atomic temp
  files with `O_CREAT|O_EXCL|O_NOFOLLOW` and pre-write `fchmod`. Profiles,
  controls, diagnostics, offline profile, `options.txt`, native/runtime stamps
  and install markers use it. The `.tessel-installed` marker is fsynced before
  rename with a best-effort parent-directory fsync, and failed legacy-layout
  migrations are cached per session by root+version (cleared on marker
  write/remove). `/data/tessel/tmp`, `tmp/jna`, `tmp/lwjgl`, `tmp/netty` are
  created/tightened to mode 0700.
- **Legacy log gating and log/temp permissions**: legacy shim logs
  (`glfw.log`, `dlopen.log`, `openal.log`, `jit.log`) are now gated through the
  shared `native/src/tessel_diag.h` parser (`/data/tessel/diagnostics.cfg`, off
  by default; 512-byte read once per PRX). Log files are created with mode
  0644; `crash.log` remains opt-in via `/data/tessel/crashlog_enable` and
  `jvm_native_debug` remains opt-in. The affected native PRXs were
  rebuilt/relinked and restaged in `assets/` for the round-2 test package;
  hardware confirmation is pending.

Known limitations:

- Minecraft Java has no native gamepad input API. The SDL shim reads the PS4 pad
  and translates it to SDL mouse/keyboard events; the controls are controller-like
  but are not exposed to Minecraft as a native gamepad.
- The round-2 fresh-process relaunch path (above) is implemented and host-tested;
  PS4 hardware confirmation is pending. If relaunch is rejected it falls back to
  clean `"exit"` and finally `_exit(0)` rather than idling indefinitely.
- Online Play requires a Mojang-approved Entra client ID (see sign-in setup below).
- Legacy versions: `version-compat` is merged into `main` (package/launcher
  **1.08**). LWJGL 3.2.2 clients (1.16.5-era) use the separate
  `/data/tessel/natives-lwjgl/3.2.2/` native set (GLFW-over-SDL3 shim). 1.16.5
  menu/world were tested on console with direct native uploads; the 1.08 package
  bundles the rebuilt, hardware-confirmed legacy native set (LWJGL 3.2.2 plus
  the SDL3/GL/OpenAL/JNA fixes above), and other LWJGL versions and LWJGL 2-era
  versions are not covered.
- Redesigned launcher UI (`src/launcher_ui.h`) with alpha-blended FreeType text
  (`src/text_render.cpp`) and the loading screen (`src/loading_screen.{cpp,h}`)
  are implemented and covered by host self-checks; hardware confirmation of the
  redesign and loading screen is pending.
- Verbose native diagnostic logging (`sdl.log`, `mesa.log`, `vk_shim.log`,
  `gl.log`) is off by default; enable **Settings → Diagnostic logging** when
  troubleshooting (saved to `/data/tessel/diagnostics.cfg`). In round 2 the
  legacy `glfw.log`/`dlopen.log`/`openal.log`/`jit.log` paths use the same gate
  (native PRXs rebuilt/restaged; PS4 hardware confirmation pending).

## Layout

### Launcher and Java/runtime glue (`src/`)

- `src/main.cpp` — launcher main loop, input, Play/Play Offline, async job polling,
  auth/install/download workers and post-game relaunch handoff
- `src/launcher_ui.h` — PS-style launcher renderer built on Scene2D rects + FreeType
- `src/text_render.{cpp,h}` — alpha-blended FreeType text into the Scene2D frame buffer
- `src/async_job.{cpp,h}` — single-worker job helper (generation, cancellation,
  non-blocking poll/join) for background launcher work
- `src/relaunch.{cpp,h}` — fresh-process relaunch decision table and
  clean-exit/`_exit(0)` fallback (`/app0/eboot.bin`)
- `src/auth.cpp` — Microsoft device-code sign-in → Xbox Live → XSTS → Minecraft;
  token refresh, account/offline profile handling
- `src/auth_codec.cpp` — pure JSON/form helpers (host-testable)
- `src/auth_refresh.{cpp,h}` — pure monotonic refresh deadlines, retry backoff,
  failure classification and wipe policy (host-testable)
- `src/http.cpp` — libSceHttp/SSL wrapper (GET + POST, TLS verification on,
  allowlist, timeouts, streamed size cap, `.part` resume)
- `src/http_policy.{cpp,h}` — pure URL/host allowlist, header/range/resume/size
  and temp-sweep policy helpers (host-testable)
- `src/fs_util.h` — PS4 stat ABI helpers (seek-based size, masked mode) and
  unique atomic temp-file creation
- `src/mc_version.cpp` — pure version manifest / version JSON / asset index parsers
- `src/mc_download.cpp` — version JSON + verified `client.jar` download with
  `.part` resume and stale-temp sweep
- `src/mc_install.cpp` — worker-thread install job (libraries, asset index, log
  config, assets), fsynced atomic `.tessel-installed` marker, session negative
  migration cache and legacy-layout migration
- `src/mc_launch.cpp` — account parser, classpath builders (including version-aware
  library selection), JVM/game args, PS4 performance `options.txt` profile (Fancy
  visuals kept)
- `src/jvm_runner.cpp` — loads the Orbis JDK `libjvm.prx` and invokes
  `net.minecraft.client.main.Main`
- `src/profiles.cpp`, `src/profiles.h` — launch profiles (name + Minecraft version),
  active-profile persistence (`/data/tessel/launch_profiles.cfg`), installed-version
  sync and per-profile game folders
- `src/controls.cpp`, `src/controls.h` — persisted controller mapping settings
  (`/data/tessel/controls.cfg`)
- `src/launcher_ime.cpp`, `src/launcher_ime.h` — native launcher access to the
  default PS4 system IME dialog (used for renaming the offline account)
- `src/diagnostics.cpp`, `src/diagnostics.h` — persisted verbose diagnostic logging
  toggle (`/data/tessel/diagnostics.cfg`), consumed by the native shims
- `src/natives_sync.cpp`, `src/natives_sync.h` — copies bundled native PRXs from
  `/app0/assets/` into `/data/tessel/natives/` on first launch or version change
- `src/runtime_sync.cpp`, `src/runtime_sync.h` — extracts the bundled JRE/jdkpatch
  archive (`assets/jre-runtime.bundle`) into `/data/tessel/` on first launch or
  version change
- `tools/make_runtime_bundle.py` — host helper that builds `assets/jre-runtime.bundle`
  from a deployed Orbis OpenJDK 25 runtime and jdkpatch directory
- `src/scene2d_dtor.cpp` — releases Scene2D video-out/direct memory before launch
- `src/loading_screen.{cpp,h}` — persistent Tessel loading screen shown during JVM/Minecraft startup; releases its small scan-out buffer once Minecraft loads its display module
- `src/sha1.cpp` — SHA-1
- `src/log.cpp` — appends to `/data/tessel/launcher.log` + klog

### Native PS4 PRX sources (`native/`)

- `native/src/sdl3_shim.c` — real SDL3 core shim: Vulkan loader bridge, event queue,
  PS4 pad → SDL mouse/keyboard bridge, PS4 IME keyboard dialog integration,
  window/EGL GL shim, software cursor bridge
- `native/src/sdl_stubs.c` — generated link-only SDL3 stubs for the remaining LWJGL
  SDL symbol set
- `native/src/vulkan_shim.c` — `libvulkan.so.1` loader entry point on RADV Orbis
- `native/src/lwjgl_glue.c` — POSIX dlopen/dlsym/dlclose over Orbis modules, LWJGL
  library-path override, Orbis JDK PRX contract hooks
- `native/src/openal_fake.c` — OpenAL 1.1 software mixer over `sceAudioOut`
- `native/src/jnidispatch.c` — JNA native entry points
- `native/src/ffi_orbis.c`, `ffi_stub.c` — libffi platform/link glue
- `native/src/gl_shim.c` — minimal `libGL.so.1` proc-address bridge, including
  `glXGetProcAddress`/`glXGetProcAddressARB` aliases for LWJGL 3.2.x
- `native/src/glfw_shim.c` — GLFW 3.3 C ABI shim over libSDL3 for legacy
  LWJGL 3.2.2 clients
- `native/src/tinyfd_shim.c`, `dyncall_wx_orbis.c`, `orbis_crashlog.c` — legacy
  LWJGL 3.2.2 tinyfd/dyncall support and opt-in crash logger
- `native/src/orbis_contract.c`, `orbis_tls.c` — Orbis JDK PRX contract + external
  TLS block allocator
- `native/src/tessel_diag.h` — shared `diagnostics.cfg` parser/gate used by the
  SDL3, Vulkan, GL, GLFW, LWJGL, OpenAL, tinyfd and dyncall shims
- `native/src/profiles/default_offline.json` — local offline profile defaults
- `native/patch_tls_relocs.py` — patches PRX `R_X86_64_DTPMOD64` relocations to
  `NONE` and rejects unsupported TLS relocations before `create-fself`
- `native/README.md` — native stack and PRX build/link notes

### Build, assets, tests, docs

- `Makefile` — OpenOrbis launcher/package build → `IV0000-TESS00001_00-TESSEL0000000000.pkg`
- Host self-checks run by `make test` (pure helpers, isolated temp fixtures):
  `auth_codec_test.cpp`, `auth_refresh_test.cpp`, `mc_version_test.cpp`,
  `mc_launch_test.cpp`, `controls_test.cpp`, `profiles_test.cpp`,
  `install_marker_test.cpp`, `async_job_test.cpp`, `http_policy_test.cpp`,
  `diagnostics_test.cpp`, `natives_sync_test.cpp`, `runtime_sync_test.cpp`,
  `fs_util_test.cpp`, `native_diag_test.cpp`, `loading_screen_test.cpp`,
  `relaunch_test.cpp`, `text_render_utf8_test.cpp`, `runtime_bundle_tool_test.py`,
  `exit_hook_class_test.py`, plus `openal_fake.c` with `OPENAL_HOST_TEST`
- `assets/font.ttf` — Gontserrat Regular (SIL OFL, see `assets/OFL.txt`)
- `third_party/cJSON.*` — cJSON (MIT, see `third_party/cJSON.LICENSE`)
- `LICENSE` — GPL-3.0-only project license
- `AGENTS.md` — repo-specific agent rules
- `HANDOFF.md` — current hardware state, environment and technical handoff
- `LEGAL.md`, `THIRD_PARTY_NOTICES.md` — disclaimers, license status and
  third-party attribution/notices

## Build (Linux host)

The existing development environment has:

1. OpenOrbis toolchain: `~/ps4/OpenOrbis/PS4Toolchain` (v0.5.4).
2. PkgTool.Core is a self-contained .NET app requiring
   `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` (set by the Makefile) and OpenSSL 1.1
   (`~/ps4/ssl11/usr/lib` is added to `LD_LIBRARY_PATH` by the Makefile).
3. Host build directory for native PRXs: `~/ps4/build-tessel`.
4. Mesa PS4 tree/build: `~/ps4/src/mesa-ps4` (build output in `build-orbis`).
5. `orbis-compat`: `~/ps4/src/orbis-compat` (prebuilt in `build/`).

```sh
OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain make
make test          # host-side launcher/helper self-checks (round 2 suite)
```

Output package: `IV0000-TESS00001_00-TESSEL0000000000.pkg` (bundles the staged native PRXs and runtime; size depends on the staged assets).

The package `param.sfo` attribute is intentionally `2` (**Enter Button for the Common
Dialog is Cross**). Do not revert it to `0`; `ATTRIBUTE = 0` makes the PS4 IME fall
back to the console-region default, which reverses the keyboard's Cross/Circle
mapping on some consoles.

## Install on the PS4

GoldHEN must be active. **FTP (port 2121, anonymous):**

```sh
curl -T IV0000-TESS00001_00-TESSEL0000000000.pkg ftp://<PS4_IP>:2121/data/pkg/
```

(Use the actual filename `IV0000-TESS00001_00-TESSEL0000000000.pkg`.)

Then on the PS4: **Debug Settings → Game → Package Installer → Package Source
`hdd:/data/pkg/` → install**, and launch **TESSEL** from the home screen. Reinstall
over the existing title when updating the launcher/package.

Packages from 1.05 onward bundle the owned native PRX shims (`assets/lib*.so*`);
on first launch the launcher copies them into `/data/tessel/natives/` and records
a version stamp. Packages from 1.06 onward also bundle the Orbis OpenJDK 25
runtime and the `jdk.net.BsdSocketOptions` patch (`assets/jre-runtime.bundle`),
which the launcher extracts to `/data/tessel/jre/25` and `/data/tessel/jdkpatch`
on first launch (and creates `/data/tessel/jvm_extra.txt` if missing). Launcher
1.07+ (including 1.08) also bundles the legacy LWJGL 3.2.2 native set, synced to
`/data/tessel/natives-lwjgl/3.2.2/`. The 1.08 package bundles the rebuilt native
PRXs in `assets/` (SDL3, Vulkan, LWJGL and legacy set, GL, OpenAL, JNA); the
version bump makes the launcher sync them into `/data/tessel/natives/` and the
legacy directory. The 1.08 package also includes the 1.16.5 GLFW IME bridge
(chat/command key opens the PS4 keyboard) and the Triangle/Options controller
edge-latch fix for reliable menu transitions. Minecraft
game files are never bundled: they are downloaded from Mojang's official servers,
either from **Versions** or automatically when pressing **Play**/ **Play Offline**
for a version that is not installed yet. During development, native PRXs can
also be updated directly via FTP without rebuilding the launcher package.

**Round-2 status:** the round-2 launcher/native changes pass `make test` and
test package **1.10** is uploaded to
`/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` (SHA-256
`8a48250fb1b5d29c9919ef1d5112724ed31c998a13aad7ffc3fd2fa510cdf7e5`), with the
affected legacy-log-gating PRXs rebuilt/relinked and restaged under `assets/`.
It is not merged or released; 1.09 hardware-confirmed relaunch for 26.4.1, and
1.10 now adds the 1.16.5 `System.exit(0)` shutdown-hook path (pending hardware
confirmation). The previously committed 26.3 low-memory JVM flags are included,
while the preferred-Vulkan option change still awaits hardware confirmation.

## Runtime data on the console

- `/data/tessel/natives/` — native `.so` PRXs: `libvulkan.so.1`, `libSDL3.so`,
  `liblwjgl.so`, `liblwjgl_vma.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`,
  `libopenal.so`, `libfreetype.so`, `libshaderc.so`, `libspirv-cross.so`,
  `libjnidispatch.so`, `libGL.so.1`
- `/data/tessel/natives-lwjgl/3.2.2/` — legacy LWJGL 3.2.2 native set
  (`liblwjgl.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`, `liblwjgl_tinyfd.so`,
  `libglfw.so`, plus `libGL.so.1`, `libopenal.so`, `libjnidispatch.so`)
- `/data/tessel/jre/25/` — Orbis OpenJDK 25 runtime (`lib/server/libjvm.prx` etc.)
- `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` +
  `/data/tessel/jvm_extra.txt` containing
  `--patch-module=jdk.net=/data/tessel/jdkpatch` — required because the launcher
  reports `-Dos.name=FreeBSD` for LWJGL while the Orbis JDK checks for `Orbis` in
  `ExtendedSocketOptions`
- `/data/tessel/versions/26.4.1/` — `client.jar`, version JSON and `.tessel-installed`
  completion marker (written after all required files verify; older installs migrate by size check)
- `/data/tessel/libraries/`, `/data/tessel/assets/`, `/data/tessel/game/`,
  `/data/tessel/tmp/` — `tmp/`, `tmp/jna/`, `tmp/lwjgl/`, `tmp/netty/` are
  created/tightened to mode 0700; download temp files use `.part` and unique
  `.tmp.<pid>.<seq>` names (orphaned `.tmp`/`.tmp.*` files are swept; `.part`
  resumes are kept)
- `/data/tessel/controls.cfg`, `/data/tessel/diagnostics.cfg`,
  `/data/tessel/launch_profiles.cfg` — launcher settings and profiles, written
  atomically via unique 0644 temp files
- `/data/tessel/profiles/default_offline.json` — local offline profile
- `/data/tessel/settings.cfg` — user's Entra public client ID (never in repo)
- `/data/tessel/account.json` — saved account + refresh token (mode 0600, atomic
  temp+fsync+rename, never logged)
- `/data/tessel/versions/<id>/.tessel-installed` — fsynced atomic completion
  marker; failed legacy-layout verification is cached per session

## Using the launcher / controls

Launcher: **D-pad or left stick** moves; **Cross** selects; **Circle** goes back.
**Play** uses the saved account; **Play Offline** launches the local offline
profile; **Accounts → Rename offline account** uses the PS4 system keyboard to
change the local offline player name (1-16 letters, numbers or underscores);
**Profiles** selects which version Play and Play Offline launch (a
profile is added automatically for every version installed from **Versions**;
each profile keeps its own game folder under `/data/tessel/games/`, except the
default 26.4.1 profile which keeps `/data/tessel/game`); **Accounts** runs
Microsoft device-code sign-in; **Versions** downloads and installs verified game
files; **Settings → Test network** performs an HTTPS GET to Mojang's version
manifest; **Settings → Report a bug** opens the GitHub new-issue page in the PS4
web browser.

Minecraft (since Java Edition has no native gamepad support, the SDL shim translates
the PS4 pad):

- Menus/cursor mode: left stick or D-pad moves the pointer; Cross = left
  click/confirm; Circle = right click; Options = Escape; Triangle = inventory
  (`E`); Square = swap off-hand (`F`); L1/R1 = scroll wheel.
  In the launcher itself Circle goes back from subpages.
- In-world (`relative mouse` mode), matching the PS4 console controller layout:
  left stick = move (WASD); right stick = camera look with fine-aim curve;
  R2 = attack/destroy (left click); L2 = use/place (right click);
  Cross = jump/fly up; Circle = sneak/fly down; Triangle = inventory (`E`);
  Square = swap off-hand (`F`); L1 = previous hotbar slot; R1 = next hotbar
  slot; D-pad up = toggle perspective (`F5`); D-pad down = drop item (`Q`);
  D-pad right = open chat (`T`); D-pad left = unbound (no Java emote
  equivalent); L3 = sprint (hold `LeftCtrl`); R3 = debug overlay (`F3`);
  touchpad = player list (`Tab`); Options = pause (`Esc`).
- **Settings → Controls** lets you change look sensitivity, invert Y, sprint
  mode (hold/toggle L3), swap L2/R2, swap Triangle/Square, and stick deadzone.
  Changes save automatically to `/data/tessel/controls.cfg` and apply the next
  time Minecraft launches.
- **Settings → Diagnostic logging** toggles verbose `vk_shim.log`, `mesa.log`,
  `sdl.log` and `gl.log` output. It is **Off** by default for normal play; enable
  it only when debugging. Changes apply the next time Minecraft launches and save
  to `/data/tessel/diagnostics.cfg` atomically. In round 2 the legacy
  `glfw.log`/`dlopen.log`/`openal.log`/`jit.log` shims also read this gate (off
  by default) and log files use mode 0644; pending hardware confirmation and PRX
  rebuild/restage.
- The in-game software cursor is a smooth anti-aliased white arrow with a dark
  outline and soft shadow (replacing the earlier chunky pixel arrow).
- Text fields use the **default PS4 system keyboard dialog**:
  **Cross = enter/select character, Circle = back/cancel, R2 = confirm text**.
  When editing an existing field (server name/address, etc.) the IME opens
  prefilled with the field's current text so it can be edited/backspaced, and
  confirming replaces the field with the edited value; R2 confirm also sends
  Enter (sending chat/closing the chat box). Controlled by `native/src/sdl3_shim.c`.

## Logs on the console

Verbose native diagnostic logs (`sdl.log`, `mesa.log`, `vk_shim.log`, `gl.log`)
are off by default. In round 2 the legacy `glfw.log`, `dlopen.log`, `openal.log`
and `jit.log` files use the same diagnostics gate and are also off by default
(rebuild/restage the affected PRXs; hardware confirmation pending). Enable
**Settings → Diagnostic logging** in the launcher, relaunch Minecraft, then
fetch them:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
curl -sS -o sdl.log      ftp://<PS4_IP>:2121/data/tessel/sdl.log
curl -sS -o mesa.log     ftp://<PS4_IP>:2121/data/tessel/mesa.log
curl -sS -o java.log     ftp://<PS4_IP>:2121/data/tessel/java.log
```

Other useful files: `/data/tessel/game/logs/latest.log` (Minecraft),
`/data/tessel/vk_shim.log`, `/data/tessel/gl.log`, `/data/tessel/dlopen.log`,
`/data/tessel/glfw.log`, `/data/tessel/openal.log`, `/data/tessel/jit.log`,
`/data/tessel/gc.log` (new log files use mode 0644; legacy shim logs are gated
by diagnostic logging in round 2).
`/data/tessel/jvm-native.log` is opt-in: create `/data/tessel/jvm_native_debug`
on the console before launching to enable verbose Orbis JDK native tracing.
`[tessel]` launcher lines are also mirrored to klog. Tokens never appear in logs.

## Microsoft sign-in setup (one-time)

Sign-in uses the OAuth device-code flow; the console shows a code and you finish
in a browser on your phone/PC. Create a public-client Azure app:

1. <https://portal.azure.com> → **Microsoft Entra ID → App registrations → New registration**.
2. Choose **Accounts in any organizational directory and personal Microsoft accounts**, leave Redirect URI empty, **Register**.
3. Copy the **Application (client) ID**.
4. **Authentication** → enable **Allow public client flows** → **Save**.
5. Upload `settings.cfg` to the console:

   ```sh
   printf 'client_id=%s\n' '<YOUR-CLIENT-ID>' > /tmp/settings.cfg
   curl -T /tmp/settings.cfg ftp://<PS4_IP>:2121/data/tessel/
   ```

The client ID belongs to your Azure app and is kept out of the repo. Online Play
may require approval at <https://aka.ms/mce-reviewappid> if Minecraft Services
returns 403 `Invalid app registration`.

Round 2 refreshes saved Microsoft tokens on a monotonic deadline (including
across restarts via persisted `ms_expires_at`/`ms_expires_in`) with bounded
backoff and preserves the account on transient failures; `invalid_grant`
clears the saved account and requires a fresh sign-in. This path is host-tested
and pending PS4 hardware confirmation.

## Legal and disclaimer

This is an independent community project and is not affiliated with, endorsed
by, or sponsored by Microsoft, Mojang Studios, Sony Interactive Entertainment,
PlayStation, OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL, JNA, or any other
third party. "Minecraft", "PlayStation", "PS4" and other names are trademarks
of their respective owners. See `LEGAL.md` for disclaimers and
`THIRD_PARTY_NOTICES.md` for third-party license/attribution information.

This repository does not contain Minecraft game files, account credentials, or
Sony proprietary SDK binaries. Release packages from 1.06 onward bundle the owned
native PRX shims and the Orbis OpenJDK 25 runtime (GPLv2+CE; see `LEGAL.md` and
`THIRD_PARTY_NOTICES.md`). Online Play uses the user's own legitimate Microsoft
account owning Minecraft: Java Edition and downloads game files only from
Mojang's official servers; do not use this project to bypass ownership or
licensing requirements. The public build keeps the local
"Play Offline" profile path for local/offline use with a legitimate copy of the
game; it does not grant any rights to Minecraft or provide online services.
The project's own source code is licensed under **GPL-3.0-only**; see `LICENSE`
and `THIRD_PARTY_NOTICES.md`.

## Branches

`main` is the active branch. It contains the native RenderPearl Vulkan stack,
the merged `version-compat` legacy LWJGL 3.2.2 support, the loading screen
work, and the rebuilt native PRX fixes for launcher/package version **1.08**.
The round-2 hardening work (relaunch, async workers, auth refresh, HTTP policy,
file/stat ABI and log gating) is staged in the current worktree pending hardware
confirmation; it has not been packaged, uploaded or released yet.
