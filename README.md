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

Known limitations:

- Minecraft Java has no native gamepad input API. The SDL shim reads the PS4 pad
  and translates it to SDL mouse/keyboard events; the controls are controller-like
  but are not exposed to Minecraft as a native gamepad.
- The main-menu Exit button shuts Minecraft down, but the launcher does not return
  to its UI; it attempts clean system exit via
  `sceSystemServiceLoadExec("exit", NULL)`, falls back to `_exit(0)` if that fails,
  and otherwise keeps the process alive.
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
  troubleshooting (saved to `/data/tessel/diagnostics.cfg`). Legacy
  `glfw.log`/`dlopen.log`/`openal.log`/`jit.log` output is still written by the
  legacy shim paths.

## Layout

### Launcher and Java/runtime glue (`src/`)

- `src/main.cpp` — launcher main loop, input, Play/Play Offline, auth tick, install tick
- `src/launcher_ui.h` — PS-style launcher renderer built on Scene2D rects + FreeType
- `src/text_render.{cpp,h}` — alpha-blended FreeType text into the Scene2D frame buffer
- `src/auth.cpp` — Microsoft device-code sign-in → Xbox Live → XSTS → Minecraft;
  account/offline profile handling
- `src/auth_codec.cpp` — pure JSON/form helpers (host-testable)
- `src/http.cpp` — libSceHttp/SSL wrapper (GET + POST, TLS verification on)
- `src/mc_version.cpp` — pure version manifest / version JSON / asset index parsers
- `src/mc_download.cpp` — version JSON + verified `client.jar` download
- `src/mc_install.cpp` — per-frame install job (libraries, asset index, log config, assets),
  atomic `.tessel-installed` completion marker and legacy-layout migration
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
- `native/src/profiles/default_offline.json` — local offline profile defaults
- `native/patch_tls_relocs.py` — patches PRX `R_X86_64_DTPMOD64` relocations to
  `NONE` and rejects unsupported TLS relocations before `create-fself`
- `native/README.md` — native stack and PRX build/link notes

### Build, assets, tests, docs

- `Makefile` — OpenOrbis launcher/package build → `IV0000-TESS00001_00-TESSEL0000000000.pkg`
- `tests/auth_codec_test.cpp`, `tests/mc_version_test.cpp`,
  `tests/mc_launch_test.cpp`, `tests/controls_test.cpp`,
  `tests/diagnostics_test.cpp`, `tests/loading_screen_test.cpp`,
  `tests/natives_sync_test.cpp`, `tests/profiles_test.cpp`,
  `tests/runtime_sync_test.cpp`, `tests/text_render_utf8_test.cpp` — host
  self-checks (`make test` also runs `tests/runtime_bundle_tool_test.py`)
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
make test          # host-side launcher/helper self-checks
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
  `/data/tessel/tmp/`
- `/data/tessel/controls.cfg`, `/data/tessel/diagnostics.cfg`,
  `/data/tessel/launch_profiles.cfg` — launcher settings and profiles
- `/data/tessel/profiles/default_offline.json` — local offline profile
- `/data/tessel/settings.cfg` — user's Entra public client ID (never in repo)
- `/data/tessel/account.json` — saved account (mode 0600, never logged)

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
  to `/data/tessel/diagnostics.cfg`. Legacy `glfw.log`/`dlopen.log`/`openal.log`/
  `jit.log` output is still written by the legacy shim paths.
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
are off by default. Enable **Settings → Diagnostic logging** in the launcher,
relaunch Minecraft, then fetch them:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
curl -sS -o sdl.log      ftp://<PS4_IP>:2121/data/tessel/sdl.log
curl -sS -o mesa.log     ftp://<PS4_IP>:2121/data/tessel/mesa.log
curl -sS -o java.log     ftp://<PS4_IP>:2121/data/tessel/java.log
```

Other useful files: `/data/tessel/game/logs/latest.log` (Minecraft),
`/data/tessel/vk_shim.log`, `/data/tessel/gl.log`, `/data/tessel/dlopen.log`,
`/data/tessel/glfw.log`, `/data/tessel/openal.log`, `/data/tessel/jit.log`,
`/data/tessel/gc.log`.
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
