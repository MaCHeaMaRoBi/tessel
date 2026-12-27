# Round 2 — Tessel 1.09 hardening (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Implemented, host-tested, built and released as **v1.09**; merged into `main`.
Release package: `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` (SHA-256
`abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba`). It bundles
the rebuilt native PRXs in `assets/`. 1.16.5's `Minecraft.stop()` calls
`System.exit(0)`, so 1.09 includes the JVM shutdown-hook relaunch path below in
addition to the fresh-process relaunch used by 26.4.1/26.3.

- **Fresh-process relaunch**: `src/relaunch.{cpp,h}` replaces the sleep/exit
  path. After `jvm_run` returns (success or failure), calls
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` up to 3 attempts; a
  successful return waits 100 ms then falls through to clean `"exit"` (up to 5
  attempts) and finally `_exit(0)`. Avoids rebuilding Scene2D/FT in-process and
  shortens the post-main JVM watchdog window. Host cases in
  `tests/relaunch_test.cpp` cover retry caps, zero-return fallback and
  force-exit transitions.
- **JVM `System.exit` shutdown-hook relaunch**:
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
  fallback). Host JNI DefineClass/RegisterNatives/shutdown-hook behavior is
  covered by `tests/exit_hook_class_test.py` and the launcher build.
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
  kernel mode word can include `st_nlink` in high bits), `tessel_lstat_mode`
  (OpenOrbis `lstat()` forwards to a stub `fstatat()` returning `ENOSYS`, so
  non-following classification uses `open(O_NOFOLLOW|O_NONBLOCK)` for symlink
  detection plus `stat()`), and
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
  and `crashlog_enable` remain opt-in. The affected native PRXs are
  rebuilt/relinked and bundled in `assets/` for the 1.09 release.
  `tests/native_diag_test.cpp` checks parser semantics and
  `tests/diagnostics_test.cpp` checks launcher config parsing/atomic saves.
  Note: launcher parser also accepts `enabled=` aliases and last-line-wins while
  the native parser only checks `verbose_logs` and latches any truthy prefix;
  the launcher writes only `verbose_logs=0/1`, so normal files agree, but
  hand-edited multi-line/alias files can differ (known gap, not changed here).

## Release summary (from old HANDOFF Active / known issues)

- **1.09 release package (historical)**: version 1.09, SHA-256
  `abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba`, at
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` and attached to GitHub
  release `v1.09`. It bundles the rebuilt/restaged native PRXs (SDL3, Vulkan,
  GL, modern/legacy LWJGL, OpenAL, GLFW, tinyfd), the Orbis OpenJDK runtime and
  the 1.16.5 shutdown-hook relaunch. Verified on console: all `/data/tessel/natives/`
  and `/data/tessel/natives-lwjgl/3.2.2/` files match the staged `assets/`
  hashes.

## Related 1.09 fixes: 26.3 OOM/VA crashes (old HANDOFF Active / known issues)

- **26.3 OOM/VA crashes resolved on hardware (fixes committed in `89d1949`; shipped in 1.09)**:
  - Original new-world OOM: direct-memory exhaustion (`0x80020023`) because
    the JVM heap/class-space reservations fall back to full direct mappings.
    `src/mc_launch.cpp` originally passed `-Xmx768M` (now default `-Xmx1024M`),
    `-XX:CompressedClassSpaceSize=64m`, `-XX:ReservedCodeCacheSize=128m`,
    `-XX:MetaspaceSize=192m`. `-Xmx768M` + small class space left direct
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
    arena and leaves ~1 GiB more direct headroom; the console
    `26.3/options.txt` was patched to `"vulkan"` manually. This option change is
    included and hardware-confirmed in 1.09.
  - On-console `/data/tessel/jvm_extra.txt` still carries the same optimised
    JVM flags; after the 1.09 package syncs it can be trimmed to just the
    `--patch-module` line.

## Related 1.09 fixes: exit button return-to-launcher (old HANDOFF Active / known issues)

- **Exit button return-to-launcher (resolved in 1.09)**:
  TitleScreen Exit calls `Minecraft.stop()`; on 26.4.1/26.3 `Main.main`
  returns to `jvm_runner.cpp`, and `tessel_return_to_launcher_or_exit(jrc)`
  reloads a fresh Tessel process via
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` (3 attempts), then falls
  back to clean `"exit"` (5 attempts) and `_exit(0)`. 1.16.5 calls
  `System.exit(0)` inside `Minecraft.stop()`, so 1.09 also installs the JVM
  shutdown-hook relaunch above. The JVM's `ClientShutdownWatchdog` `System.exit(-8)`
  after ~15 s also requests relaunch through the same hook.

## Related 1.09 notes (from old HANDOFF Working state / Active issues)

- Redesigned launcher UI built and packaged in 1.09 (`make test`, PS4 build).
  Launcher text uses the owned alpha-blended FreeType renderer
  (`src/text_render.cpp`) instead of the stock `Scene2D::DrawText`, which ignored
  the background and rendered signed-char coverage values, producing
  dark/broken antialiased glyph edges.

- **Diagnostic logging**: verbose `sdl.log`, `mesa.log`, `vk_shim.log` and
  `gl.log` output is gated by `/data/tessel/diagnostics.cfg` (off by default).
  The 1.09 gate covers legacy `glfw.log`/`dlopen.log`/`openal.log`/`jit.log`
  with log modes 0644 and rebuilt PRXs bundled in `assets/`. The round-3
  parser parity gap (`enabled=` alias, last-line-wins, truthy prefix) is fixed
  in source and covered by `tests/native_diag_test.cpp`; rebuilt 1.10 PRXs are
  staged/bundled and hardware-confirmed on PS4.

## Host-testable seams (from old HANDOFF Key technical facts)

- Round-2 host-testable seams: `src/async_job.{cpp,h}` (single worker,
  generation/cancel, poll/join), `src/relaunch.{cpp,h}` (fresh-process decision
  table), `src/auth_refresh.{cpp,h}` (monotonic deadlines/backoff/classify/wipe),
  `src/http_policy.{cpp,h}` (Mojang HTTPS allowlist, ranges/resume/limits/temp
  policy), `src/fs_util.h` (seek-based size, low-16-bit stat mode, unique atomic
  temp), `native/src/tessel_diag.h` (shared verbose-log parser). `make test`
  compiles/runs these plus `tests/fs_util_test.cpp`, `async_job_test.cpp`,
  `relaunch_test.cpp`, `auth_refresh_test.cpp`, `http_policy_test.cpp`,
  `native_diag_test.cpp`, `install_marker_test.cpp` and the existing suite.
