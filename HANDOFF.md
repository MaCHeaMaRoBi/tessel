# tessel handoff

Native PS4 (Orbis) launcher and runtime stack for Minecraft: Java Edition (26.4.1),
PS4 Slim FW 9.00, GoldHEN 2.4b18.14. Own C/C++/C shim code only; no unlicensed
code/binaries, no DRM or ownership bypasses, no kernel work; game files only from
Mojang official servers.

`main` is the active branch (the old `native-vulkan` branch was removed).
Local `fabric-support` holds the unreleased Fabric work. The `version-compat`
work has been merged into `main`; `main`'s current released launcher/package
version is **1.08**.

The `round2` branch adds relaunch, non-blocking workers, auth refresh, HTTP
hardening, PS4 file/stat ABI helpers, fsync/negative caching and legacy log
gating. Its test package is version **1.10** (uploaded to `/data/pkg/`, not
merged/released). 1.09 was installed on console and 26.4.1 relaunch worked
(`app: relaunching launcher via /app0/eboot.bin (attempt 1/3)` followed by a
fresh `==== launcher start ====`), but 1.16.5 Exit Game exited to the home menu
because 1.16.5 calls `System.exit(0)` inside `Minecraft.stop()` before
`Main.main` can return; 1.10 adds a JVM shutdown hook that relaunches the
launcher from that path too. **Round-2 changes are pending PS4 hardware
confirmation.** The existing 1.08 hardware-confirmed status below remains the
last deployed baseline. `make test` passes the expanded host suite.

## Tessel repository / deployment status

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
1.06 and 1.07 were built/published; the current worktree and release version is
**1.08**, with the rebuilt native PRXs staged locally under `assets/` for the
package.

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
while other LWJGL versions and LWJGL 2-era versions are not yet covered.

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

## Round 2 hardening (branch `round2`; test package 1.10 uploaded, pending PS4 hardware confirmation)

Implemented, host-tested, built and uploaded as test package version **1.10**.
**Not merged or released; 1.10 not yet installed/confirmed on console.** Test
package: `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` (readback SHA-256
`8a48250fb1b5d29c9919ef1d5112724ed31c998a13aad7ffc3fd2fa510cdf7e5`). 1.09
installed on console and confirmed 26.4.1 Exit Game relaunches into Tessel
twice; 1.16.5 Exit Game still went to the PS4 home screen because 1.16.5's
`Minecraft.stop()` (`djz.l()`) calls `System.exit(0)` when there is no crash
report, so `Main.main` never returns to `jvm_runner` and no relaunch log was
written (only `Stopping!` in the game log). 1.10 adds the shutdown-hook path
below; the 1.09 package remains superseded. The earlier 1.08 round-2 upload was
never installed. The 1.10 package still bundles the same rebuilt PRXs; remote
native/runtime stamps are 1.09, so the first launch syncs version 1.10.

- **Fresh-process relaunch**: `src/relaunch.{cpp,h}` replaces the sleep/exit
  path. After `jvm_run` returns (success or failure), calls
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` up to 3 attempts; a
  successful return waits 100 ms then falls through to clean `"exit"` (up to 5
  attempts) and finally `_exit(0)`. Avoids rebuilding Scene2D/FT in-process and
  shortens the post-main JVM watchdog window. Host cases in
  `tests/relaunch_test.cpp` cover retry caps, zero-return fallback and
  force-exit transitions.
- **JVM `System.exit` shutdown-hook relaunch (1.10, pending hardware check)**:
  `jvm_runner.cpp` defines the tiny Java `tessel.ExitHook` class via JNI
  (`java/tessel/ExitHook.java` -> embedded bytes `src/tessel_exit_hook_class.h`,
  checked by `tests/exit_hook_class_test.py`), registers its native `run` as a
  shutdown hook via `Runtime.addShutdownHook` before invoking `Main.main`, and
  logs `jvm: shutdown-hook relaunch installed`. When Minecraft calls
  `System.exit(0)` (1.16.5), `Shutdown.exit` blocks in `runHooks` and the hook
  waits 200 ms then calls `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)`
  (3 attempts) from the hook thread, replacing the image before `halt(0)`.
  Expands to `app: JVM exit requested; relaunching launcher via /app0/eboot.bin`.
  If all attempts return nonzero the hook returns and the JVM halts (home-menu
  fallback). Host JNI DefineClass/RegisterNatives/shutdown-hook behavior was
  validated against host JDK 25; PS4 confirmation pending.
- **Async workers**: `src/async_job.{cpp,h}` is a single-worker joinable job
  with atomic generation/cancel, non-blocking `poll()`, cooperative
  `sleep_ms()` and `stop()` cancel+join. `main.cpp` uses it for manifest load,
  network test, client download, install (moved from frame ticks to a worker
  with snapshot progress), installed-version check, device-code sign-in and
  token refresh. `stop_all_background_jobs()` cancels/joins all workers before
  launch/teardown; stale generations/UI snapshots are discarded.
  `tests/async_job_test.cpp` covers run/reap, cancel/stale publication and
  stop/restart.
- **Auth refresh**: `src/auth_refresh.{cpp,h}` provides pure monotonic
  deadlines/margins, wall-expiry conversion, exponential backoff (1–60 s, max 5
  attempts), `slow_down` (+5 s, min 2 s poll), failure classification and
  wipe policy. `auth.cpp` refreshes saved Microsoft refresh tokens on a worker
  through OAuth → Xbox Live → XSTS → Minecraft, persists `ms_expires_at` /
  `ms_expires_in`, preserves the account on transient failure, and on
  `invalid_grant` wipes memory and unlinks `account.json`. `account.json` is
  written via a unique `O_EXCL|O_NOFOLLOW` 0600 temp + pre-write `fchmod` +
  `fsync` + rename + parent-dir fsync. Device-code polling uses monotonic
  timing too. `tests/auth_refresh_test.cpp` covers margins, deadlines,
  saturation, backoff, `slow_down`, pending/fatal/invalid_grant and wipe policy.
- **HTTP policy/resume**: `src/http_policy.{cpp,h}` enforces exact HTTPS Mojang
  allowlist hosts (`piston-meta.mojang.com`, `piston-data.mojang.com`,
  `launchermeta.mojang.com`, `launcher.mojang.com`,
  `libraries.minecraft.net`, `resources.download.minecraft.net`; port 443,
  no userinfo/IP literals/trailing-dot lookalikes), no auto redirects, header
  validation, libSceHttp timeouts (resolve 5 s, connect 10 s, send 15 s,
  receive 30 s), 256 MiB download / 4 MiB JSON caps and a recursive mutex around
  non-reentrant libSceHttp state. `http.cpp` streams downloads to `.part`,
  validates 206 `Content-Range`/length/total, appends resume, restarts on 416,
  and keeps partials only for resumable failures. Orphaned legacy `.tmp` and
  unique `.tmp.<pid>.<seq>` atomic temp files are swept from versions/assets/
  libraries on download/install start; `.part` files are kept for resume and
  the sweep never reads PS4 `st_mtime` (ABI-unsafe). `tests/http_policy_test.cpp` covers URL
  allowlist edge cases, ranges, resume decisions, limits, partial retention and
  temp policy.
- **PS4 stat ABI / atomic temp / fsync / cache**: `src/fs_util.h` provides
  seek/tell `tessel_file_size`, low-16-bit `tessel_stat_mode[_bits]` (PS4
  kernel mode word can include `st_nlink` in high bits), and
  `tessel_open_atomic_temp` (unique `.tmp.<pid>.<seq>`, `O_CREAT|O_EXCL|
  O_NOFOLLOW`, pre-write `fchmod`). It is used for account/offline/settings/
  controls/diagnostics/profiles/natives/runtime/marker writes; `mc_install`
  marker write fsyncs temp then best-effort fsyncs parent dir; failed legacy
  migration checks are cached per session by root+version (cleared on marker
  write/remove). Runtime tmp dirs `tmp`, `tmp/jna`, `tmp/lwjgl`, `tmp/netty`
  are created/tightened to 0700. `tests/fs_util_test.cpp` covers size/mode
  masking, non-regular files, unique temp names, umask-independent modes,
  pre-created-path collision (`O_EXCL`), invalid args and cleanup;
  `install_marker_test.cpp` covers fsync path indirectly via marker/mode/odd-ID/
  negative cache; `runtime_sync_test.cpp` covers 0700 dirs and executable/data
  modes; `tests/auth_codec_test.cpp` and `mc_version_test.cpp` cover XSTS/XErr
  and odd-ID fixtures.
- **Legacy log gating**: `native/src/tessel_diag.h` centralizes the
  `diagnostics.cfg` parser/gate; SDL3, Vulkan, GL, GLFW, LWJGL glue, OpenAL,
  tinyfd and dyncall shims use it (off by default, 512-byte read once per PRX).
  Legacy logs and `crash.log`/`jvm_stderr.log` use mode 0644; `jvm_native_debug`
  and `crashlog_enable` remain opt-in. The affected native PRXs were
  rebuilt/relinked and restaged in `assets/` for the round-2 test package;
  hardware confirmation is pending.
  `tests/native_diag_test.cpp` checks parser semantics and
  `tests/diagnostics_test.cpp` checks launcher config parsing/atomic saves.
  Note: launcher parser also accepts `enabled=` aliases and last-line-wins while
  the native parser only checks `verbose_logs` and latches any truthy prefix;
  the launcher writes only `verbose_logs=0/1`, so normal files agree, but
  hand-edited multi-line/alias files can differ (known gap, not changed here).

New in 1.07 (released as v1.07): loading screen
during JVM/Minecraft startup (`src/loading_screen.{cpp,h}`,
`tessel_copy_active_framebuffer` in `src/text_render.cpp`, shown after pressing
Play / Play Offline; hardware confirmation pending), the merged version-compat
LWJGL 3.2.2 legacy support above, `-Dminecraft.launcher.version=1.07`, and the
`.tessel-installed` completion marker with legacy-layout size-check migration
(a version only counts as installed after all required files verify and the
marker is written atomically).

New in 1.06: package also bundles the Orbis OpenJDK 25 runtime + jdkpatch as
`assets/jre-runtime.bundle` (generated with `tools/make_runtime_bundle.py` from
the deployed runtime/jdkpatch; staged locally, gitignored). `src/runtime_sync.cpp`
extracts it to `/data/tessel/jre/25` and `/data/tessel/jdkpatch` on first launch
or version change, and creates `/data/tessel/jvm_extra.txt` if missing. Pressing
Play / Play Offline with an uninstalled active version now auto-downloads
`client.jar`, runs the normal verified install job, then launches automatically;
finishing any install also makes that version's profile active. Fresh install
`.pkg` -> launch -> press Play Offline downloads MC 26.4.1 from Mojang and starts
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
(`/data/tessel/launch_profiles.cfg`) selecting the version used by Play / Play
Offline, version-aware classpath selection from each version JSON, Accounts ->
Rename offline account using the PS4 system IME dialog, and a smooth anti-aliased
software cursor (white arrow, dark outline, soft shadow).
Profiles are auto-added for installed versions under `/data/tessel/versions/`;
non-default profiles use separate `/data/tessel/games/<name>` folders. Launching
older versions such as 1.16.5 still depends on Orbis JDK 25 and the PS4 native PRX
stack being compatible with that client (the first legacy 3.2.2 native set is
merged on `main`; 1.16.5 menu/world tested via direct native uploads, native
fixes and bundled 1.08 legacy set hardware-confirmed).

## Working state (confirmed on hardware)

- Launcher UI (OpenOrbis Scene2D + FreeType, `src/launcher_ui.h` with
  `src/main.cpp` integration), controller navigation, logging, network test,
  version list, SHA-1/size-verified download/install of Minecraft 26.4 (67
  libraries, 5,404 assets, `client.jar`; current version target 26.4.1).
- Orbis OpenJDK 25 runtime at `/data/tessel/jre/25/`; `src/jvm_runner.cpp` loads
  `lib/server/libjvm.prx` and invokes `net.minecraft.client.main.Main` with JVM
  options/game args built by `src/mc_launch.cpp`.
- Full Play Offline and Play launch path works on hardware with the native PS4 PRX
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
- Redesigned launcher UI built and packaged with the latest `.pkg`; tests passed in
  the UI worktree (`make test`, PS4 build). Launcher text now uses the owned
  alpha-blended FreeType renderer (`src/text_render.cpp`) instead of the stock
  `Scene2D::DrawText`, which ignored the background and rendered signed-char
  coverage values, producing dark/broken antialiased glyph edges. Uploaded in the
  latest package; user hardware confirmation pending.

## Active / known issues

- **26.3 OOM/VA crashes resolved on hardware (fixes committed in `89d1949`; not yet packaged)**:
  - Original new-world OOM: direct-memory exhaustion (`0x80020023`) because
    the JVM heap/class-space reservations fall back to full direct mappings.
    `src/mc_launch.cpp` now passes `-Xmx768M`,
    `-XX:CompressedClassSpaceSize=64m`, `-XX:ReservedCodeCacheSize=128m`,
    `-XX:MetaspaceSize=192m`. `-Xmx768M` + small class space leave direct
    headroom; the 128m code cache leaves the process's ~448 MiB flexible
    mapping budget for metaspace growth and thread stacks. Hardware-confirmed
    with 26.3: new world loaded, crafting table placed, ~14 minutes in world
    and clean quit, no `hs_err_*`/crash report and no `0x80020023` failures.
  - `libvulkan` VA crash: at 1024 MiB arena, `orbis_query_memory()` reported
    the same 896 MiB RADV window as VRAM, visible VRAM and GTT; RADV sums
    visible+GTT on FUSION so VMA saw ~1792 MiB, filled the arena with blocks and
    starved RADV's 256 KiB shader arenas (`out of 32-bit VA for 262144
    bytes`). Fixed in external Mesa `ac_orbis_drm.c` to split the pool between
    VRAM/visible and GTT (sum = pool), added the pool-report and richer
    VA-failure logs, and gated a direct/flexible mapping census behind
    `ORBIS_MEM_CENSUS=1`. Rebuilt `libvulkan.prx`, staged it as
    `assets/libvulkan.so.1`, and uploaded it to
    `/data/tessel/natives/libvulkan.so.1` (SHA-256
    `be64a98e4076a31b09f554d7def7bbcf8c1d6025df6329ebde3ba007905e3d40`).
  - Direct-memory census on the stable run showed 4117/4608 MiB mapped and only
    ~18 MiB direct free at steady state. Largest mappings: 1024 MiB `libvulkan`
    arena, a second 1024 MiB arena split as 128 + 895 MiB (the embedded RADV
    copy inside `libSDL3.so`, initialized when Minecraft tried OpenGL first),
    and the 774 MiB Java heap. `options.txt` had
    `preferredGraphicsBackend:"opengl"` (the game also forces OpenGL after an
    unclean startup). Adding `preferredGraphicsBackend:"vulkan"` to
    `PERF_OPTIONS` in `src/mc_launch.cpp` avoids the OpenGL/SDL embedded-RADV
    arena and should leave ~1 GiB more direct headroom; the console
    `26.3/options.txt` was patched to `"vulkan"` manually. Hardware
    confirmation of this last option change is still pending.
  - On-console `/data/tessel/jvm_extra.txt` still carries the same optimised
    JVM flags for testing with the current 1.08 launcher; after a new package
    is built/synced it can be trimmed to just the `--patch-module` line.
- **Loading screen**: implemented for Play / Play Offline (`src/launcher_ui.h`
  `draw_loading`, `src/loading_screen.{cpp,h}`, `tessel_copy_active_framebuffer`
  in `src/text_render.cpp`): paints "tessel / Starting Minecraft..." into
  Scene2D, copies the 1080p frame into a single 8 MiB GARLIC scan-out buffer,
  destroys Scene2D to release its memory/video-out before the JVM, then releases
  the loading buffer from a watcher thread when `libSDL3.so` appears in the
  process module list (Minecraft display init). Host self-check passes; hardware
  confirmation pending.
- **Exit button crash/hang (round 2, pending hardware confirmation)**:
  TitleScreen Exit calls `Minecraft.stop()`; on 26.4.1/26.3 `Main.main`
  returns to `jvm_runner.cpp`, and round 2 calls
  `tessel_return_to_launcher_or_exit(jrc)` (fresh process via
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)`, 3 attempts, then clean
  `"exit"` 5 attempts, then `_exit(0)`). 1.09 hardware-confirmed this for
  26.4.1. 1.16.5 instead calls `System.exit(0)` inside `Minecraft.stop()`, so
  1.10 adds the JVM shutdown-hook relaunch above (pending PS4 confirmation).
  The JVM's `ClientShutdownWatchdog` can still write a `Client shutdown from
  post-main` crash report and call `System.exit(-8)` after ~15 s if relaunch/
  exit does not replace/terminate the process quickly enough; with the
  shutdown hook installed that `System.exit(-8)` also requests relaunch.
- **Launcher UI** should be checked on console visually; confirm all pages/states
  and whether any layout/readability tweaks are needed.
- **Controller mapping**: Java Minecraft has no native gamepad API; current mapping
  is a shim translation (see README). User expressed unhappiness with controls;
  can be tuned (e.g. D-pad hotbar, sensitivity, menu navigation) if requested.
- **Sign-in**: online Play needs an Entra public client ID approved at
  <https://aka.ms/mce-reviewappid> if Minecraft Services returns 403
  `Invalid app registration`. Round-2 token refresh is host-tested but pending
  PS4 hardware confirmation.
- **Diagnostic logging**: verbose `sdl.log`, `mesa.log`, `vk_shim.log` and
  `gl.log` output is gated by `/data/tessel/diagnostics.cfg` (off by default).
  Round 2 extends the same gate to legacy `glfw.log`/`dlopen.log`/`openal.log`/
  `jit.log` and sets log modes to 0644 (pending hardware confirmation and PRX
  rebuild/restage). Native parser vs launcher parser edge-case parity gap
  (`enabled=` alias, last-line-wins, truthy prefix) is documented above; the
  launcher only writes `verbose_logs=0/1`.
- **Round-2 test package 1.10 uploaded, pending hardware verification**: the
  round-2 `.pkg` (version 1.10, SHA-256
  `8a48250fb1b5d29c9919ef1d5112724ed31c998a13aad7ffc3fd2fa510cdf7e5`) is at
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` with rebuilt/restaged
  native PRXs (SDL3, Vulkan, GL, modern/legacy LWJGL, OpenAL, GLFW, tinyfd) and
  the 1.16.5 shutdown-hook relaunch addendum. 1.09 was installed on console:
  26.4.1 relaunch confirmed, 1.16.5 Exit Game fell through to the home menu
  because of `System.exit(0)`. Install 1.10 with Debug Settings -> Game ->
  Package Installer, then verify relaunch including 1.16.5 Exit Game, async UI,
  auth refresh, HTTP policy/resume/temp sweep, 0700/0644/0600 permissions, stat
  ABI, fsync marker/negative cache, legacy log gating and hardware-confirmed
  Vulkan/controls/IME behavior. Remote native/runtime stamps are 1.09, so the
  first 1.10 launch syncs. Look for `jvm: shutdown-hook relaunch installed`,
  then on 1.16.5 Exit Game `app: JVM exit requested; relaunching launcher via
  /app0/eboot.bin (attempt 1/3)` followed by `==== launcher start ====`.
- The external `~/ps4/src/mesa-ps4` tree has local orbis/Wsi patches (including
  `src/vulkan/wsi/wsi_orbis.c`, `src/amd/common/ac_orbis_drm.c`, `src/util/xmlconfig.c`,
  etc.) separate from this repo; keep them in sync when relinking PRXs.

## Environment

- Repo: `~/Desktop/ps4mc2`.
- Host native build directory: `~/ps4/build-tessel` (objects/ELFs/PRXs; `sdl/`,
  `core/`, `sdl/inc/` host SDL3 headers).
- Toolchain: `~/ps4/OpenOrbis/PS4Toolchain`; orbis-compat:
  `~/ps4/src/orbis-compat` (prebuilt `build/`); Mesa PS4:
  `~/ps4/src/mesa-ps4` with `build-orbis/`; LWJGL 3.4.3 source:
  `~/ps4/src/lwjgl3`; OpenOrbis kit link script:
  `~/ps4/src/opk/cmake/orbis-tls.ld`.
- Local analysis extracts are in `.local/opencode` (gitignored); scratch work is
  in `/tmp/opencode`.
- PS4 FTP: `<PS4_IP>:2121`, anonymous. Root is `/`; package dir
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg`; runtime data
  `/data/tessel/`. Use `curl --ftp-create-dirs -T file ftp://...`. Do not change
  host network settings (`nmcli`) for this.
- Console install: Debug Settings → Game → Package Installer → source
  `hdd:/data/pkg/`, then launch TESSEL from home screen.
- Logs via FTP: `/data/tessel/launcher.log`, `sdl.log`, `mesa.log`, `java.log`,
  `vk_shim.log`, `dlopen.log`, `jvm-native.log`, `gc.log`,
  `game/logs/latest.log`. Modern and (after PRX rebuild) legacy native logs are
  gated off by default via `diagnostics.cfg`; log files use mode 0644. Runtime
  temp dirs under `/data/tessel/tmp*` are mode 0700; download partials use
  `.part` (validated resume; orphaned `.tmp` swept, `.part` kept).
- Bundled `assets/` native PRXs (staged locally, gitignored; the package
  syncs them to `/data/tessel/natives/` and the legacy directory on first launch
  or version change). **Round-2 test package staged hashes (includes the 26.3
  heap-report fix, `tessel_diag.h` gating and rebuilt legacy set):**
  - `assets/libSDL3.so` = `351bac4ea66a92864ce52a86ede97c0113507b8810610bbf8d447e7668ec56d2`
  - `assets/libvulkan.so.1` = `7e9bc5d437d4972c116d490acfb2d2ef50c94703903ef9e3330cd2e72ec64543`
  - `assets/liblwjgl.so` = `a4c47d83026b871b46880f9f80a53a0cce66dc5429b2efea1968059d22ac4ca2`
  - `assets/libopenal.so` = `476b49a02068755a8b258b411f832c3552fa7453f6e20ad791be7c02e58a6878`
  - `assets/libGL.so.1` = `ac2794a117b621e6802a8f812d83400663d80ecb3b8c966f3f2468cbcd52b1b9`
  - `assets/libjnidispatch.so` = `38a5de51b716b81b4ac92a0b88e8f1343b92619582bb32b291f951e8ace95f24`
  - legacy: `liblwjgl322.so` = `4312b74b221c98323de25359ddb6a28930b7596c4dbc8c85ebbc4a439e4c8bd6`,
    `libglfw322.so` = `31aabdf2a493f8b93ff5f1f4688cd6940cb083b62d7d199084e77a924fef4393`,
    `liblwjgl_opengl322.so` = `aaab2a1f725df16ae83cf8e5af09062cf234bcc370ed5e57020841e44052eda3`,
    `liblwjgl_stb322.so` = `826173606092e1260b1365f91b5d53a33000694432f4727a00b5544530043bb1`,
    `liblwjgl_tinyfd322.so` = `369375afc444f3582d1d080e5cfba79e6f57eb72030b76cc87166318dba42961`
  - `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` = `583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`
  - `/data/tessel/jvm_extra.txt` contains `--patch-module=jdk.net=/data/tessel/jdkpatch`

## Key technical facts

- Orbis PRX link recipe: link with `--script orbis-tls.ld`, `-Bsymbolic`,
  `--eh-frame-hdr`, `--no-rosegment`, `--allow-multiple-definition`; patch
  `R_X86_64_DTPMOD64` to `NONE` with `native/patch_tls_relocs.py` (which also
  rejects unsupported TLS relocations and rewrites atomically);
  `create-fself -in=x.elf -out=x.oelf --lib=x.prx` (remove stale outputs first;
  export `OO_PS4_TOOLCHAIN`).
- `native/src/orbis_tls.c` gives each thread a 16 KiB zeroed block for PRX TLS;
  increase `TLS_BLOCK_SIZE` if Mesa PT_TLS exceeds it.
- `libSDL3` build: compile `sdl3_shim.c` with
  `clang --target=x86_64-pc-freebsd12-elf --sysroot=$TC -fPIC -funwind-tables -O2`
  and include dirs `~/ps4/build-tessel/sdl/inc`, `~/ps4/src/mesa-ps4/include`,
  repo `orbis-compat/include`, `-isystem $TC/include`; `sdl_stubs.c` uses the same
  flags (-O0 matching existing object). Link script `/tmp/opencode/link_sdl.sh`
  (also copied logic in `native/README.md`) combines shim/stubs, `orbis_tls.o.new`,
  `orbis_contract.o`, compat `crtlib.o`, Mesa archives, `--whole-archive
  libvulkan_radeon.a`, and libs `-lc -lc++ -lc++abi -lkernel -lSceNet
  -lSceGnmDriver -lSceVideoOut -lScePad -lSceUserService -lSceImeDialog -lSceIme
  -lSceCommonDialog -lSceSysmodule -lSceSystemService`.
- `libvulkan` build: `/tmp/opencode/vkbuild/link_vulkan.sh` links
  `vkbuild/vulkan_shim.o`, `orbis_tls.o.new`, `orbis_contract.o`, `crtlib.o`, Mesa
  addrlib/amd_common/zlib/orbis-compat + `--whole-archive libvulkan_radeon.a`
  + Sce libs. `vulkan_shim.c` provides loader-style
  `vkEnumerateInstanceLayerProperties` (0 layers, `VK_SUCCESS`), enables Mesa logs,
  and wraps present/submit diagnostics.
- `libSDL3` shim reuses the already-loaded `libvulkan.so.1` module (found via
  `sceKernelGetModuleList`), resolves `vkGetInstanceProcAddr` and
  `tessel_vk_cursor_state`, and creates a headless surface via
  `vkCreateHeadlessSurfaceEXT`. LWJGL loads `libSDL3.so` etc. from
  `-Dorg.lwjgl.librarypath=/data/tessel/natives`.
- `wsi_orbis.c` (`~/ps4/src/mesa-ps4/src/vulkan/wsi/`): software cursor drawing
  into linear scanout image; `tessel_vk_cursor_state(x,y,visible)` exported from
  `libvulkan`; `orbis_draw_software_cursor` rasterises the anti-aliased
  white/outline/shadow arrow and `clflush`/`sfence`s its bounding box. The GL
  fallback in `native/src/sdl3_shim.c` matches the same vector shape with
  precomputed spans. If adding any CPU-drawn overlay to the scanout image,
  must flush cache lines before flip. `ac_orbis_drm.c` splits flattened DCB streams
  at packet boundaries into multiple 256-byte-aligned entries under Sony's
  `0x3ffffc` byte limit; staging slots 32 MiB × 4, private slice 128 MiB.
- `liblwjgl` dlopen glue: `native/src/lwjgl_glue.c` overrides
  `SharedLibraryUtil.getLibraryPath` with a handle/path registry and refcounted
  dlopen/dlclose, avoiding Orbis libc `dl_iterate_phdr(NULL auxv)` crashes.
- Orbis JDK child PRX contract: `orbis_set_debug_log`,
  `orbis_configure_runtime_v2`, `orbis_run_initializers` (from
  `native/src/orbis_contract.c`), plus `JNI_OnLoad` where applicable.
- SDL3 ABI matches host SDL3 3.4.22 headers in `~/ps4/build-tessel/sdl/inc`;
  `sdl_stubs.c` covers the full LWJGL SDL symbol set. OpenAL/FreeType/shaderc/
  spirv-cross/JNA PRXs are built in `~/ps4/build-tessel` using repo-local sources in
  `native/src` and host artifacts.
- JNA: `jnidispatch.c` returns JNA version `"7.0.4"`; `sizeof` table (ptr 8, long 8,
  wchar 4, size_t 8, bool 1, long double 16); `getLastError` etc.
- PS4 IME: `sceImeDialogInit` with `ORBIS_TYPE_BASIC_LATIN`,
  `ORBIS_BUTTON_LABEL_DEFAULT`, UTF-16 (`uint16_t` buffer cast to `wchar_t*`),
  centered at (960,540) `ORBIS_H_CENTER`/`ORBIS_V_CENTER`; `sceCommonDialogInitialize`,
  sysmodules `ORBIS_SYSMODULE_LIBIME`/`IME_DIALOG`; polled each frame from
  `SDL_PollEvent`/`SDL_PumpEvents`; waits for neutral controller before opening,
  hides software cursor while IME/pending; emits `SDL_EVENT_TEXT_INPUT` on
  `ORBIS_DIALOG_OK` and cancels cleanly on Circle. `SDL_StartTextInput` /
  `StopTextInput` / `TextInputActive` / `ScreenKeyboardShown` /
  `StartTextInputWithProperties` are implemented in `sdl3_shim.c` (removed from
  `sdl_stubs.c`). **Package `param.sfo ATTRIBUTE=2` is required for Cross=Enter
  in the common dialog; `0` fell back to Circle=Enter on this console despite
  `ENTER_BUTTON_ASSIGN=1`.** The system IME intercepts pad input (`0x80000000`
  Intercepted bit in `OrbisPadData.buttons`; normal button bits are masked while
  dialog is up).
- Round-2 host-testable seams: `src/async_job.{cpp,h}` (single worker,
  generation/cancel, poll/join), `src/relaunch.{cpp,h}` (fresh-process decision
  table), `src/auth_refresh.{cpp,h}` (monotonic deadlines/backoff/classify/wipe),
  `src/http_policy.{cpp,h}` (Mojang HTTPS allowlist, ranges/resume/limits/temp
  policy), `src/fs_util.h` (seek-based size, low-16-bit stat mode, unique atomic
  temp), `native/src/tessel_diag.h` (shared verbose-log parser). `make test`
  compiles/runs these plus `tests/fs_util_test.cpp`, `async_job_test.cpp`,
  `relaunch_test.cpp`, `auth_refresh_test.cpp`, `http_policy_test.cpp`,
  `native_diag_test.cpp`, `install_marker_test.cpp` and the existing suite.
- PS4 file ABI (from OpenOrbis/PS4 investigation): do not use `st_size` (reads
  `st_blocks`); mask `st_mode` low 16 bits before `S_ISREG`/permissions (high
  bits can contain `st_nlink`). Use `fs_util.h`; sizes via seek/tell. Atomic
  writes use unique `.tmp.<pid>.<seq>` temp names with `O_EXCL|O_NOFOLLOW`,
  pre-write `fchmod`, fsync where persistence matters, then rename.
- HTTP details: exact host allowlist above, automatic redirects disabled, TLS
  verification stays on system default, timeouts via typed libSceHttp calls
  (OpenOrbis headers declare recv/redirect as void stubs), requests serialized
  by a recursive mutex; `.part` resume validates 206 range/total/length and
  restarts on 416; incomplete resumable `.part` files are retained and
  orphaned `.tmp`/`.tmp.<pid>.<seq>` files are swept (`.part` is never swept,
  no `st_mtime` reliance). Auth uses the same worker/HTTP serialization and 0600 atomic account
  writes; `invalid_grant` unlinks `account.json`, transient failures preserve
  it. Log files use mode 0644; `diagnostics.cfg` off by default gates both
  modern and legacy native logs (legacy needs rebuilt PRXs).
- `mc_launch.cpp`: JVM opts include `-Dos.name=FreeBSD`, `-Xmx768M`,
  `CompressedClassSpaceSize=64m`, `ReservedCodeCacheSize=128m`,
  `MetaspaceSize=192m`, `-Dmax.bg.threads=3`,
  classpath (non-native jars + client.jar), native/tmp paths, `StackShadowPages=32`,
  `--enable-native-access=ALL-UNNAMED`,
  `--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED`, GC log, brand/version
  (`-Dminecraft.launcher.version=1.08`).
  Game args include offline/full profile fields, `--offlineDeveloperMode` in
  offline mode, `--width 1920 --height 1080`. Optional extra JVM options are read
  from `/data/tessel/jvm_extra.txt` (currently carries the `--patch-module`).
- Startup timing: launcher logs show roughly 40 s from Play Offline to the game
  display on PS4 Slim (down from ~50 s after disabling verbose Orbis JDK native
  tracing): JVM create/lookup to `Main` ~6.5 s, `Main` to
  `CrashReport.preload` ~9 s, Datafixer + `Bootstrap.bootStrap`/client bootstrap
  to Environment ~23 s, window + first resource reload ~4 s. The remaining time
  is Java class loading/bootstrap/JIT. The `orbis_set_debug_log` trace used to
  write 84k lines / 8 MiB in 18 s per launch; it is now opt-in via
  `/data/tessel/jvm_native_debug`. CDS was considered and cancelled by the owner.
- Launcher text: stock OpenOrbis sample `Scene2D::DrawText` overwrites pixels
  with `fg * coverage` and uses a signed `char` for the 8-bit coverage, which
  breaks antialiased edges on coloured panels. `src/text_render.cpp`
  (`tessel_draw_text_blended`) reads the active `0x80000000|RGB` Scene2D frame buffer
  and blends unsigned glyph coverage over the existing pixel; `src/launcher_ui.h`
  calls it for `text()`/`text_tracked()`.
- Source legal constraints: own code only; do not copy CyreneLauncher, mesa-orbis,
  lwjgl-orbis, openal-soft-orbis, sdl-orbis, orbis-runtime-support (no license).
  Verified external licenses: OpenOrbis toolchain `LICENSE`/README are GPL-3.0
  (accompanying LLVM binaries Apache-2.0); orbis-compat is MIT except
  `include/sys/ioccom.h` (BSD-3-Clause); orbis-porting-kit is MIT except
  `cmake/orbis-tls.ld` (GPL-3.0-only per its LICENSE); Mesa is mostly MIT with
  per-file SPDX and varied `licenses/`; LWJGL BSD-3-Clause; SDL3 zlib; libffi
  MIT-style; shaderc/SPIRV-Cross Apache-2.0; FreeType FTL/GPLv2+; Orbis OpenJDK
  GPLv2+CE. Keep licenses/attribution and see `LEGAL.md`/`THIRD_PARTY_NOTICES.md`.
  Makefile builds graphics from `$(COMMONDIR)` and the broken
  `third_party/graphics.{cpp,h}` symlinks were removed. Removed tracked build log
  and dead/unbuilt legacy files; offline profile default name is `OfflinePlayer`.

## Verified commands

- Launcher build:
  `OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain make`
- Host tests: `make test` (green in round-2 worktree; covers auth codec/refresh,
  HTTP policy, async jobs, relaunch, install marker/fsync/negative cache,
  fs_util stat/temp, runtime/natives sync, diagnostics/native parser, OpenAL host,
  loading screen, text UTF-8, profiles/controls/launch/version, runtime bundle tool)
- Console FTP: `curl --ftp-create-dirs -T file ftp://<PS4_IP>:2121/data/.../`
- Rebuild libSDL3: compile shim to `~/ps4/build-tessel/sdl/sdl3_shim.o.new`,
  run `bash /tmp/opencode/link_sdl.sh`, upload
  `~/ps4/build-tessel/sdl/libSDL3.new.prx` to `/data/tessel/natives/libSDL3.so`.
- Rebuild libvulkan: `ninja -C ~/ps4/src/mesa-ps4/build-orbis
  src/amd/vulkan/libvulkan_radeon.a`, compile `vulkan_shim.c` to
  `/tmp/opencode/vkbuild/vulkan_shim.o`, run
  `bash /tmp/opencode/vkbuild/link_vulkan.sh`, upload `libvulkan.prx` to
  `/data/tessel/natives/libvulkan.so.1`.

## Next steps

1. Install the published v1.08 package and verify the loading screen and
   redesigned launcher UI on hardware; the native PRX fixes and bundled legacy
   LWJGL 3.2.2 set are hardware-confirmed.
2. Verify redesigned launcher UI on hardware; fix any layout/readability issues.
3. Install the uploaded round-2 test package **1.10** from `hdd:/data/pkg/`
   and verify on PS4 console: fresh-process relaunch/Exit fallback including
   1.16.5 Exit Game (shutdown-hook relaunch), non-blocking UI during manifest/
   download/install/auth, token refresh/backoff/0600 account writes, HTTP
   allowlist/timeouts/.part resume/temp sweep, 0700 tmp dirs, fsynced marker/
   negative cache, legacy log gating/0644 modes, and no regressions in Vulkan
   60 FPS/controls/IME/ATTRIBUTE=2. Confirm 26.4.1 and 26.3 launch past the red
   Mojang screen with the new Vulkan heap-report fix.
5. Optionally resolve the diagnostics parser parity gap (`enabled=` alias/last
   line wins/truthy prefix) in a small source change, and verify
   `tests/native_diag_test.cpp` + `diagnostics_test.cpp` after.
6. Tune controller mapping/UX if requested (no native Java gamepad path exists).
7. Optionally fold `--patch-module=jdk.net=/data/tessel/jdkpatch` into
   `mc_launch.cpp`/package while clearing remote `jvm_extra.txt` to avoid duplicate
   options.
