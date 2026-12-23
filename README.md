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
- Rebuilt native PRX fixes shipped in **1.08** and the round-2 rebuilt PRXs
  shipped in **1.09** are hardware-confirmed: SDL3 (`libSDL3.so`), GL
  (`libGL.so.1`), OpenAL (`libopenal.so`), LWJGL (`liblwjgl.so` and the legacy
  `liblwjgl322.so`/3.2.2 set), Vulkan (`libvulkan.so.1`), and JNA
  (`libjnidispatch.so`). The 1.09 package bundles these rebuilt PRXs in
  `assets/` and syncs them on first launch/version change.
- Default **PS4 on-screen keyboard (system IME dialog)** for Minecraft text fields.
  The package `param.sfo` sets `ATTRIBUTE = 2` (Enter Button for the Common Dialog
  is Cross), so **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**.

**1.12** is the latest released, hardware-confirmed package. Round 5 (What's new
screen, profile colors, hash-verified world backups with automatic safety
backups, and support for Minecraft 1.13.2, 1.14.2, 1.20.1, 1.20.4 and 1.21.11)
is merged into `main` and released as **v1.12**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f` (also uploaded
to `/data/pkg/` and hardware-confirmed on PS4; see Round 5 below). The previous
release is **v1.11**.

**1.13** is the Round 6 **test package** on branch `round6`, host-tested with
`make test` and `make check-version` and **pending PS4 hardware confirmation**
(not released; no package hash yet). Round 6 adds the background GitHub release
update checker, `Confirmed`/`Experimental`/`Not supported yet` version labels
with the single authoritative `MC_CONFIRMED_VERSIONS` list, the GLFW 3.3.2
`libfreetype.so` mapping fix, and built-in menu text-field IME opening (I-beam
click for 26.x GLFW, clipboard click probe for older GLFW, Touchpad fallback)
in rebuilt `libSDL3.so`/`libglfw322.so`/`libglfw340.so`; other 1.12 staged
assets are reused unchanged. See Round 6 below.

### Round 2 hardening (released in 1.09, hardware-confirmed)

These changes are implemented, host-tested, packaged in **1.09** and
hardware-confirmed on PS4:

- **Return to launcher**: after Minecraft returns (or fails), the launcher
  requests `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` up to 3 times,
  then falls back to clean `"exit"` (up to 5 tries) and finally `_exit(0)`. A
  fresh process avoids the one-shot JVM's post-main shutdown watchdog window.
  Some versions (1.16.5) call `System.exit(0)` inside `Minecraft.stop()`
  instead of returning from main; 1.09 also installs a JVM shutdown hook
  (`java/tessel/ExitHook.java`, embedded class bytes in
  `src/tessel_exit_hook_class.h`) via JNI before launching, whose native `run`
  requests the same `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` while
  the JVM is still in shutdown hooks.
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
  `O_EXCL|O_NOFOLLOW` 0600 temp file with `fchmod`, `fsync`, `rename` and
  directory fsync.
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
  (`glfw.log`, `dlopen.log`, `openal.log`, `jit.log`) are gated through the
  shared `native/src/tessel_diag.h` parser (`/data/tessel/diagnostics.cfg`, off
  by default; 512-byte read once per PRX). Log files are created with mode
  0644; `crash.log` remains opt-in via `/data/tessel/crashlog_enable` and
  `jvm_native_debug` remains opt-in. The affected native PRXs are rebuilt,
  relinked and bundled in `assets/`.

### Round 3 (released in 1.10, hardware-confirmed)

These changes are implemented, covered by `make test`, packaged in **1.10**
and hardware-confirmed on PS4. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` (SHA-256
`1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6`) and is
also uploaded to `/data/pkg/`. The package hash can differ between rebuilds of
the same source because of PKG container metadata; the released file is the
hardware-tested build.

- **Fabric profile install**: **Settings → Install Fabric** downloads the Fabric
  Loader list and profile JSON for the active Minecraft version from official
  Fabric servers (`meta.fabricmc.net`, `maven.fabricmc.net`) and verified
  libraries from the official Fabric/Mojang HTTPS allowlist only. Fabric stores
  its profile metadata and libraries under
  `/data/tessel/fabric/<mc>/<loader>/` and creates/selects a `Fabric <mc>`
  profile. If the vanilla base version is missing, the normal verified Minecraft
  install runs first. No loader or mods are bundled, and no mods are downloaded;
  a `mods/` folder is created in the profile game directory for user-supplied
  `.jar` mods. Fabric profiles launch with the profile JSON's main class and JVM
  arguments over the vanilla classpath.
- **Per-profile settings, rename and delete**: each profile's detail page sets
  **Memory (RAM)** (preset cycle 512–1536 MB, default 1024 MB), edits validated
  **Extra JVM options** through the PS4 keyboard (short whitespace-separated
  token list; heap/classpath/library/OS/module-reserved flags rejected), shows
  **Screenshots**, renames the profile, or deletes it with confirmation. Settings
  persist in `/data/tessel/launch_profiles.cfg` (`ram=<name>|<mb>`,
  `jvm_args=<name>|<args>`). Renaming moves the profile's game folder safely
  (refuses to merge into an existing folder); deleting removes only the profile
  config, keeps worlds/saves/mods/screenshots on disk, cannot remove the last
  profile, and writes a `noauto=<version>` tombstone so auto-sync does not
  re-add a deleted installed-version profile until it is explicitly re-added.
- **Screenshot viewer**: the profile detail page opens a list of `*.png`
  screenshots from `<game_dir>/screenshots` (timestamped names newest-first,
  symlinks/non-files ignored, at most 64 entries) with an aspect-fit preview and
  a fullscreen Cross view switchable with the D-pad/stick. PNG decoding runs on
  a worker with dimension/file-size caps (max 4096 px side, 3840×2160 pixels,
  32 MiB file).
- **Background SHA-1 install integrity**: marker-valid installs are re-verified
  in the background on a worker while the launcher is idle (all managed
  libraries/assets/client/index/log config streamed through SHA-1 + exact size).
  The `.tessel-installed` marker is written only after a full pass; a background
  mismatch removes the marker unless an install/marker write superseded the
  check, so the next Play repairs the install. Unmarked legacy layouts are
  verified in the background and marked only on success; the UI fast path trusts
  only a valid marker, and corrupt markers are reported, never trusted or
  auto-repaired. Downloads retry once from scratch on a SHA-1 mismatch.
- **Native TLS, contract and diagnostics parity**: `native/src/orbis_tls.c`
  recycles per-thread TLS slots using an Orbis pthread key destructor and a
  generation token (128 slots, 16 KiB blocks; late destructors cannot reclaim a
  reused slot; falls back safely if the key cannot be created/set) and bounds
  TLS offsets. `native/src/orbis_contract.c` enables musl thread locks from an
  init-array constructor using the named `__libc` `threads_minus_1` offset
  `0x0c`; `tests/musl_libc_abi.py` checks that layout against the OpenOrbis
  `libc.a` when present. `native/src/tessel_diag.h` now matches the launcher
  parser (`verbose_logs`/`enabled` aliases, trimmed keys/values, exact
  case-insensitive `1/on/true/yes`, last line wins, 255-byte `fgets` chunking
  within the 511-byte read window). The rebuilt PRXs are staged in `assets/`
  and bundled in the 1.10 release; hardware-confirmed on PS4.
- **OpenAL 3D and API fixes**: `native/src/openal_fake.c` adds stereo panning for
  mono spatialized sources (center unity; unpositioned/`AL_NONE`/stereo buffers
  unchanged), cone attenuation (`AL_DIRECTION`, `AL_CONE_INNER/OUTER_ANGLE`,
  `AL_CONE_OUTER_GAIN`), per-source/global distance models including
  `AL_EXT_source_distance_model`/`AL_EXT_LINEAR_DISTANCE`, scalar/vector
  `alSourcefv`/`alGetSource3i`/listener accessors, `alSpeedOfSound`, and stricter
  error/enum validation. The 1.10 mixer also fixes `sceAudioOutOutput`
  success-return pacing (eliminating periodic 256-frame silent gaps/clicks),
  initializes fresh sources as `AL_INITIAL` so the first block/disk sound is
  not dropped, and adds `ALC_SOFT_HRTF` binaural rendering (ITD, head-shadow
  ILD/low-pass, front/back/elevation cue) used by Minecraft's **Directional
  Audio** option. Host self-checks cover these; audio hardware-confirmed on
  PS4. The 1.12 release rebuilds `libopenal.so` with the mixer thread at highest
  FIFO priority so FPS drops do not starve audio output (hardware-confirmed on
  PS4).
- **CI and version tooling**: `.github/workflows/host-tests.yml` runs `make test`
  and `python3 tools/check_version.py` on push, pull request and manual
  dispatch (Ubuntu, read-only token, concurrency cancel, clang installed if
  missing). `tools/check_version.py` checks the Makefile `VERSION` against the
  launcher fallbacks, host test expectation and current-version markers in
  `README.md`, `HANDOFF.md` and `native/README.md`; `make check-version` runs it
  locally.

### Round 4 (released in 1.11, hardware-confirmed)

These changes are merged into `main`, covered by `make test` and
`make check-version`, hardware-confirmed on PS4 and released as **v1.11**. The
release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26` (also uploaded
to `/data/pkg/`). Round 4 makes no native PRX source changes, so no PRX
rebuild/relink is required (the staged 1.10 native set is reused).

- **Crash report viewer**: **Settings → Crash report** inspects a profile's
  Minecraft `logs/latest.log` exception summary and newest
  `crash-reports/*.txt` file. The viewer is bounded (256 KiB latest-log tail,
  512 KiB crash report, 240 lines at 200 chars) and scrolls with the D-pad or
  left stick; **Cross** opens the GitHub bug report page and **Circle** goes
  back. Every displayed line is stripped of ANSI/control characters and
  redacted (token/secret/account patterns plus the active profile name/ID);
  the viewer never reads `account.json`, `settings.cfg`, `launcher.log` or
  `java.log`. A small atomic launch outcome marker at
  `/data/tessel/last_launch.cfg` (0644, profile/version/game dir/previous
  crash filename/error only, no secrets) survives the fresh-process relaunch;
  the report opens automatically after a launch failure or an unclean launch
  with crash evidence. Source files are read only from `<game_dir>/logs` and
  `<game_dir>/crash-reports` with symlink/name validation.
- **Background world manager and backups**: **Profiles → profile → Worlds**
  lists direct world folders under `<game_dir>/saves` (up to 64, newest first,
  bounded gzip-NBT `level.dat` parsing of `LevelName`/`LastPlayed`, seek-based
  directory sizes, symlink/non-directory entries skipped). Selecting a world
  opens **Back up world**, **Restore from backup** and **Delete world**; restore
  and delete require confirmation. Backups are full copies under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/world/` with a `manifest.txt`
  recording the world folder, profile, display name, timestamp and size.
  Backups are created through a staging folder, check free space with a 64 MiB
  reserve, and leave no partial backup/staging directory on failure or cancel.
  Restore stages and swaps the world folder (refusing a missing/mismatched
  manifest, symlink world path or insufficient space, and restoring the old
  folder on failure); delete recursively removes only the selected world
  without following symlinks and keeps all backups. Scans/copies/restores/
  deletes run on one background worker with progress snapshots and cooperative
  cancel, stopped before launch/teardown. On PS4 the free-space probe talks to
  the kernel with the raw `fstatfs`/`getfsstat`/`statfs` syscall instructions
  and parses the documented 472-byte FreeBSD-9 statfs layout because the
  OpenOrbis libc statvfs/statfs wrappers and `syscall()` stub are unusable;
  unknown space warns but still uses an ENOSPC-safe staged copy.
- **Resource pack manager**: **Profiles → profile → Resource packs** lists local
  direct children of `<game_dir>/resourcepacks` (up to 64 folders containing a
  regular `pack.mcmeta` or regular lowercase `*.zip` files; symlinks,
  non-regular entries, dot files and uppercase `.ZIP` are ignored). **Cross**
  enables/disables the selected pack by editing that profile's `options.txt`:
  enabling appends the canonical `file/<name>` id (creating `options.txt` with
  a `["vanilla"]` baseline if missing), disabling removes `file/<name>` and its
  legacy bare id without ever touching built-in ids such as `vanilla`. Unknown
  and duplicate lines, CRLF/LF endings and final-newline state are preserved
  byte-for-byte; only the **last** `resourcePacks:` line is read/replaced.
  Malformed JSON, files over 4 MiB and symlinked `options.txt` are refused.
  Before an actual change the existing file is copied atomically to
  `options.txt.bak` (no-op toggles do not rewrite or rotate the backup) and
  `options.txt` is written atomically. No packs are downloaded or bundled;
  changes take effect on the next Minecraft launch.
- **Profile play stats and settings backup**: profile detail now shows **Last
  played** (UTC, or `Never`) and **Play count**. A launch is counted when
  handing off to the JVM after all fallible profile/account/install checks,
  with saturating limits (1,000,000,000 plays; year-9999 timestamp), persisted
  in `/data/tessel/launch_profiles.cfg` as `play_count=<name>|<n>` and
  `last_played=<name>|<unix-seconds>`. **Settings → Back up settings** provides
  **Export settings** and **Import settings** (with an overwrite confirmation)
  for a single allowlisted file `/data/tessel/settings_backup.cfg` (0644,
  atomic write, 64 KiB text / 512-byte line limits). It contains only controls,
  diagnostic logging and launch profiles (including RAM, extra JVM options,
  Fabric loader fields, play stats and tombstones); it never contains account
  data, tokens, `client_id`/`settings.cfg`, the offline profile or arbitrary
  runtime files, and import never touches game folders, worlds, screenshots,
  mods or account files. Imports are fully validated before writing and apply
  the three config files atomically with rollback to previous contents if a
  later save fails; unknown backup keys are ignored and not re-exported.
- **Optional Fabric API installer**: **Profiles → Fabric profile → Install
  Fabric API** asks for confirmation and runs on a worker. It requires a
  Fabric profile, fetches official Maven metadata from
  `https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/maven-metadata.xml`,
  selects the highest numeric Fabric API version with an exact `+<mc>` suffix
  for the profile version, downloads the jar and its `.sha1` sidecar from
  `maven.fabricmc.net` only (existing strict HTTPS/Fabric allowlist, no
  redirects/ports/userinfo), verifies SHA-1 and the size cap, and atomically
  moves the verified jar into `<profile_game_dir>/mods/fabric-api-<version>.jar`.
  It refuses a conflicting other `fabric-api-*.jar`; an existing identical
  target is accepted only when its SHA-1 matches and is otherwise reported
  without overwriting/deleting it. No other mods are downloaded, mixed into or
  deleted from `mods/`; installing Fabric Loader remains separate/optional.
- **Version compatibility sweep**: `tests/version_sweep_test.cpp` runs against
  real, unmodified Mojang metadata fixtures under
  `tests/fixtures/version_sweep/` (one 57-entry manifest excerpt with 12 real
  space-containing IDs plus 23 version JSONs from `rd-132211` to `26.4.1`,
  each verified by raw-bytes SHA-1 against the manifest; metadata only, no game
  jars, no network). Round 4 shipped 21 version JSONs; Round 5 added unmodified
  `1.20.4` (LWJGL 3.3.2) and `26.3-snapshot-1` (LWJGL 3.4.1 + GLFW, unsupported)
  fixtures to pin the extended classifier. It pins manifest/version/asset-index/
  log-config parsing, duplicate base-library handling and Linux native-artifact
  counts across old releases to the newest snapshots. At 1.11,
  `version_native_plan()` classified `26.3`/`26.4` (LWJGL 3.4.x with
  `lwjgl-sdl`) as modern SDL3, exact LWJGL `3.2.2` (`1.14.4`/`1.16.5` era) as
  legacy `/data/tessel/natives-lwjgl/3.2.2/`, and GLFW-based LWJGL 3 and LWJGL 2
  as unsupported categories; Round 5 below extends this with GLFW sets and
  explicit refusal instead of a main-set fallback. The hardware-confirmed scope
  in 1.12 covers 26.x modern SDL3 (26.4.1/26.3), the exact LWJGL 3.2.2 legacy
  set (1.16.5) and the tested GLFW versions 1.13.2, 1.14.2, 1.20.1, 1.20.4 and
  1.21.11. Profile validation was also
  fixed to accept real manifest version IDs containing spaces and `+` (for
  example `1.14 Pre-Release 1`, `3D Shareware v1.34`) while rejecting
  leading/trailing spaces and `..`, and Fabric loader versions now share the
  Fabric-value validator.

### Round 5 (released in 1.12, hardware-confirmed)

These changes are merged into `main`, covered by `make test` and
`make check-version`, hardware-confirmed on PS4 and released as **v1.12**. The
release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f` (also uploaded
to `/data/pkg/`). Package hashes can differ between rebuilds of the same source
because of PKG container metadata; the released file is the hardware-tested
build (a fresh build from the same commit was extracted and verified
byte-identical to the released package across all 44 files).

- **GLFW native sets and version gating**: `src/mc_version.{cpp,h}`
  now returns a full classification (`McNativeClassification`) from each
  version JSON's allowed Linux x86_64 `org.lwjgl:lwjgl` version and windowing
  module (`lwjgl-sdl` vs `lwjgl-glfw`). Ambiguous metadata (for example both
  windowing modules or a disallowed windowing entry) is never mapped. Mapping:

  | Family | Confirmed Minecraft version | Native directory | Staged assets used |
  | --- | --- | --- | --- |
  | **Hardware-confirmed modern SDL3** | 26.4.1/26.3 | `/data/tessel/natives/` | 1.10/1.11 modern SDL3 set with rebuilt shared `libopenal.so` (hardware-confirmed) |
  | **Hardware-confirmed legacy** | 1.16.5 (exact LWJGL `3.2.2`) | `/data/tessel/natives-lwjgl/3.2.2/` | 3.2.2 set from 1.10/1.11 with rebuilt shared `libopenal.so` (hardware-confirmed) |
  | **Hardware-confirmed — LWJGL `3.1.6`** | 1.13.2 | `/data/tessel/natives-lwjgl/3.1.6/` | new `liblwjgl316*`, existing `libglfw322.so` as `libglfw.so`, existing GL/JNA plus rebuilt shared `libopenal.so` |
  | **Hardware-confirmed — LWJGL `3.2.1`** | 1.14.2 | `/data/tessel/natives-lwjgl/3.2.1/` | new `liblwjgl321*`, existing `libglfw322.so` as `libglfw.so`, existing GL/JNA plus rebuilt shared `libopenal.so` |
  | **Hardware-confirmed — LWJGL `3.3.1`** | 1.20.1 | `/data/tessel/natives-lwjgl/3.3.1/` | new `liblwjgl331*`, new `libglfw340.so` as `libglfw.so`, new `liblwjgl_tinyfd33.so` as `liblwjgl_tinyfd.so`, existing GL/JNA plus rebuilt shared `libopenal.so` |
  | **Hardware-confirmed — LWJGL `3.3.2`** | 1.20.4 | `/data/tessel/natives-lwjgl/3.3.2/` | new `liblwjgl332*`, `libglfw340.so`, `liblwjgl_tinyfd33.so`, existing GL/JNA plus rebuilt shared `libopenal.so` |
  | **Hardware-confirmed — LWJGL `3.3.3`** | 1.21.11 | `/data/tessel/natives-lwjgl/3.3.3/` | new `liblwjgl333*`, `libglfw340.so`, `liblwjgl_tinyfd33.so`, existing `libfreetype.so`, GL/OpenAL/JNA |

  **Unsupported** versions are refused clearly, with no launch, crash report
  or play-count increment: LWJGL 2 clients (1.12.2 and earlier, including
  alpha/beta and early legacy metadata), old LWJGL 3.1.2 snapshots, the LWJGL
  `3.3.6` outlier (`25w43a`), LWJGL 3.4.1 GLFW builds (`26.1`, `26.2`,
  `26.3-snapshot-1`..`3`), and other unknown or ambiguous GLFW families. The
  reasons are no compatible PS4 native set/shim for those LWJGL ABIs and/or
  unverified/ambiguous windowing metadata; the launcher shows a
  `Minecraft <version> is not supported yet (<reason>)` message instead of
  falling back to the modern set. `src/mc_download.cpp` refuses before
  downloading `client.jar` (version JSON may still be cached);
  `src/main.cpp` refuses on Play/Play Offline, auto-install, Fabric install
  checks and Versions-page installs, and does not write a launch marker or
  increase `play_count`. Missing native files report
  `Minecraft <version> native files are missing - reinstall package`.
- **GLFW graphics backend selection**: `mc_launch.cpp`'s performance
  `options.txt` profile keeps `preferredGraphicsBackend:"vulkan"` for modern
  SDL3 and hardware-confirmed legacy 3.2.2 sets, and selects
  `preferredGraphicsBackend:"opengl"` for the GLFW sets so they
  try the GLFW/OpenGL path. `natives_sync` syncs the new GLFW sets as
  additive optional sets: each is installed only when its unique core assets
  are present in `/app0/assets/`; an absent optional set is skipped without
  touching its destination, while a partially staged set fails loudly. The
  modern SDL3 and legacy 3.2.2 sets remain required. `natives_set_ready()`
  verifies every destination file for the classified plan before launch.
  On a same-version reinstall, small shared PRXs (`libopenal.so`, `libGL.so.1`,
  `libjnidispatch.so`, `libfreetype.so`) and the small optional GLFW sets are
  content-verified by SHA-1 so rebuilt same-version PRXs replace stale copies
  without bumping the package version; large modern/legacy PRXs remain
  stamp-skipped.
- **Native shim additions (guarded)**: `native/src/glfw_shim.c` adds a
  compile-time `TESSEL_GLFW_EXTENDED` path for GLFW 3.3+/3.4 APIs needed by the
  LWJGL 3.3.x sets (`glfwInitAllocator`, `glfwInitVulkanLoader`,
  `glfwGetCocoaWindow`, title storage/query, `GLFW_NO_API` handling, version
  reported as 3.4.0). `native/src/tinyfd_shim.c` adds `TESSEL_TINYFD_33`
  global getter/setter JNI entries for LWJGL 3.3+. The legacy
  `libglfw322.so` and `liblwjgl_tinyfd322.so` builds are untouched; the new
  guarded builds are staged as `assets/libglfw340.so` and
  `assets/liblwjgl_tinyfd33.so`. `native/src/lwjgl316_threadlocal.c` is an
  owned JVMTI-free replacement for LWJGL 3.1.6's ThreadLocalUtil native
  methods (the Orbis JDK provides no usable JVMTI env; the replacement copies
  the JNI function table using GetVersion-derived sizing like LWJGL 3.2.1+),
  compiled only into `liblwjgl316.so`. `THIRD_PARTY_NOTICES.md` records the
  external LWJGL 3.1.6/3.2.1/3.3.1–3.3.3, dyncall and GLFW 3.3/3.4 ABI
  notices.
- **PS4-testing crash-viewer and audio fixes**: `src/crash_report.cpp` now
  skips known handled timestamped multiline warning blocks and their stack
  continuation lines (JNA/OSHI hardware info, offline auth 401, Realms
  connection failures, unsupported FreeBSD narrator, LWJGL version warnings),
  preventing false crash/error pages after normal exits on 1.20.1/1.20.4/
  1.21.11 while still detecting real exceptions/crashes in
  `tests/crash_report_test.cpp`. `native/src/openal_fake.c` raises the software
  mixer thread to `ORBIS_KERNEL_PRIO_FIFO_HIGHEST` so heavy frames/FPS drops do
  not starve the 512-frame `sceAudioOutOutput` pacing (audible distortion on all
  versions); the shared `assets/libopenal.so` was rebuilt and hardware-confirmed
  on PS4.
- **What's new page and profile colors**: `src/whats_new.{cpp,h}` compiles the
  owned release notes (Round 5 notes at that release; updated for the Round 6
  test package in 1.13; runtime `TESSEL_VERSION` substitution via `{VERSION}`,
  no hard-coded note version). On upgrade/prior install the page
  opens once automatically; fresh installs and downgrades seed it silently, and
  it defers while the crash report is open. Reopen via **Settings → What's
  new**; D-pad/left stick scrolls and **Cross** or **Circle** closes. Seen
  state lives in atomic 0644 `/data/tessel/whats_new.cfg` as bounded
  `last_seen_version=<version>` (regular/no-follow, symlink rejected, never
  secrets; excluded from `settings_backup.cfg`). Profiles gain 8 accent colors
  (Blue default, Teal, Green, Amber, Orange, Pink, Purple, Gray) via
  **Profiles → profile → Profile color**; color dots appear in profile lists
  and detail headers. Non-default colors persist as
  `color=<name>|<token>` in `launch_profiles.cfg` (old configs default to
  Blue); settings export/import includes `profile.color=<name>|<token>` for
  non-default colors and validates/rejects malformed entries. Also fixes the
  Settings panel dispatch bug where some Settings selections showed the wrong
  right-panel content.
- **World backup hash manifests and safety backups**: `src/worlds.{cpp,h}`
  creates version-2 backups under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/{world,manifest.txt,files.sha1}`.
  `manifest.txt` (version 2) records world/display/profile, created time,
  bytes, files, `tree_sha1` and `origin=manual|safety-restore|safety-delete`;
  `files.sha1` starts with `tessel-world-files=1` and stores lines of
  `<sha1> <size> <canonical-url-encoded-relative-path>` sorted by path, with
  per-file SHA-1 and exact size (bounds: 65,536 files, 16 MiB sidecar, 4 KiB
  manifest/line, 1024-byte raw relative path). The manifest's
  `tree_sha1` binds the sidecar bytes and its `bytes`/`files` totals to the
  manifest. Restore verifies the sidecar/manifest structure and streams the
  staged copy through per-file SHA-1/size checks before touching the world;
  tampered, missing, truncated, symlinked or traversal-crafted manifests fail
  without changing the world. Before restoring over an existing world and
  before deleting a world, an automatic hashed safety backup is created
  (`origin=safety-restore` / `origin=safety-delete`); if that safety backup
  fails/cancels, restore/delete aborts and the original world stays intact.
  Restoring into a missing world creates no safety backup. Legacy v1 backups
  remain listable/restorable as unverified legacy backups with a UI/status
  warning (`Restored legacy backup ... (unverified)`), and v2 backups still
  require a valid sidecar. Listing reports manifest version, hashes/legacy and
  origin; backup detail shows `Integrity: SHA-1 manifest (verified on restore)`
  or `Integrity: Legacy backup (no file hashes)`, plus the automatic safety
  origin. Background world jobs report stages (`Measuring world...`,
  `Backing up world...`, `Creating safety backup...`, `Verifying backup...`,
  `Restoring legacy backup...`, `Restoring backup...`, `Deleting world...`)
  and keep recursion/path/copy buffers heap-safe for PS4 worker stacks.
- **Round 5 host tests and CI**: `tests/whats_new_test.cpp` is added to the
  serial `Makefile` `test:` recipe; Round 5 also extends
  `tests/mc_version_test.cpp`, `tests/version_sweep_test.cpp`,
  `tests/natives_sync_test.cpp`, `tests/mc_launch_test.cpp`,
  `tests/profiles_test.cpp`, `tests/settings_backup_test.cpp`,
  `tests/worlds_test.cpp` and `tests/world_manager_test.cpp`.
  `.github/workflows/host-tests.yml` is unchanged and still runs `make test` +
  `python3 tools/check_version.py`; no new CI dependencies were added.

### Round 6 (1.13 test package on `round6`, pending PS4 hardware confirmation)

Round 6 is the **1.13 test package** on branch `round6` (not released). It is
covered by `make test` and `make check-version`, rebuilds `libSDL3.so` plus the
GLFW shim PRXs (`libglfw322.so`/`libglfw340.so`) for menu text-field IME
opening, and is **pending PS4 hardware confirmation** (no package hash yet).
All other 1.12 staged native PRXs/assets and the runtime bundle are reused
unchanged. **v1.12** remains the latest released/hardware-confirmed package.

- **Background GitHub release update checker**: `src/update_checker.{cpp,h}`
  checks only
  `https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest` over HTTPS
  (TLS verification stays on, no tokens/account data are sent, redirects are
  disabled, 64 KiB response cap) through a dedicated GitHub API allowlist in
  `src/http_policy.{cpp,h}` that is separate from the installer/download
  allowlist. It parses `tag_name`/`html_url`, validates the release page URL
  (`https://github.com/<owner>/<repo>/releases/tag/<tag>`) and compares numeric
  versions (for example `1.12`/`1.12.0`). The request runs on an `AsyncJob`
  background worker and is polled by the UI without blocking; it never
  downloads or installs anything. **Settings → Check for updates** starts a
  manual check and shows the result with the release page URL when a newer
  release is available (or the up-to-date/failed/cancelled state).
  **Settings → Quiet startup check** toggles the default-on startup check saved
  as `quiet_check=0/1` in atomic 0644 `/data/tessel/update_check.cfg`
  (missing/corrupt files default to on; the file is excluded from settings
  backup). At startup the quiet check runs in the background; an available
  update shows a one-line notice with the release URL, while offline/non-200/
  invalid responses stay silent in the UI. The checker is stopped before
  launch/teardown.
- **Version status labels and experimental warning**: `src/mc_version.{cpp,h}`
  has one authoritative `MC_CONFIRMED_VERSIONS` list (the eight IDs `26.4.1`,
  `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`, `1.21.11`).
  Versions are labeled **Confirmed** (on that list), **Experimental** (maps to
  a supported native family but is not hardware-confirmed), or **Not supported
  yet** (unsupported family/unknown). The Versions list shows the per-version
  status label under each ID; version detail shows a status/warning line;
  profile detail, the Play panel and the loading screen show a one-line
  experimental warning (`Experimental: Minecraft <id> is not hardware-confirmed
  on PS4.`), and launch logs/status repeat it. For manifest entries without
  cached version JSON, status is estimated conservatively from the version
  ID/type; cached version JSON classification remains authoritative on
  launch/install. The label is informational and does not change native-set
  selection or refusal behavior.
- **26.1/26.2 audit (not supported yet)**: `26.1`/`26.2` require the LWJGL
  `3.4.1` **GLFW** stack, including mandatory GLFW 3.4.1 IME/preedit ABI and
  `GLFWVulkan` wrappers that are not implemented; this is not a cheap remap and
  is deferred to staged future work. `26.1` also carries FFM/unsafe
  compatibility risk on the Orbis OpenJDK runtime. They remain **Not supported
  yet**. `26.3` snapshots that add `lwjgl-tinyfd`/`lwjgl-spng` modules were
  flagged as native-set gaps (no staged modules for them); do not treat all
  modern snapshots as ready or as confirmed — they classify as Experimental
  (modern SDL family) and may not work until those modules are staged.
  `26.4.1`/`26.3` stay the confirmed modern SDL3 set.
- **GLFW 3.3.2 freetype mapping fix**: `src/natives_sync.cpp` now includes the
  existing staged `libfreetype.so` in the `natives-lwjgl/3.3.2/` set (it was
  already present for `3.3.3`), fixing missing freetype for 1.20.2–1.20.4-era
  snapshots such as `24w03a`..`24w14potato` that classify as LWJGL `3.3.2`.
  No PRX is rebuilt for freetype: the existing 1.12 `assets/libfreetype.so` is
  used and is content-verified by SHA-1 on same-version sync like the other
  small shared PRXs; `natives_set_ready()` requires it in the 3.3.2 set.
- **Menu IME for GLFW versions**: modern GLFW clients such as
  `26.1-snapshot-7` request the standard I-beam cursor while hovering an
  editable `EditBox`; `native/src/glfw_shim.c` now keeps shape-aware
  `glfwCreateStandardCursor` tokens and, on a Cross click over an I-beam field
  in cursor mode, calls `SDL_StartTextInput` immediately after Minecraft's
  synchronous click/focus callback. For older GLFW clients without cursor
  shape signals, `native/src/sdl3_shim.c` probes on the menu Cross press
  (30 ms later) with Ctrl+A/C; if the newly focused EditBox writes its selected
  text through Minecraft's clipboard path, the captured text is reused directly
  as IME prefill and the IME opens as soon as Cross is released. Clicking Add
  Server's address or a Create World name field therefore pops the default PS4
  system keyboard without any extra button. Touchpad in menu/cursor mode
  remains an optional manual fallback; in-world Touchpad stays player list
  (`Tab`), and the legacy GLFW chat/command `T`/`/` trigger is unchanged.
  Rebuilt PRXs: `assets/libSDL3.so` (`d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`),
  `assets/libglfw322.so` (`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`),
  `assets/libglfw340.so` (`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`);
  `tests/native_ime_trigger_test.py` checks the source wiring.
- **Prefilled redacted GitHub bug report**: `src/crash_report.{cpp,h}` adds
  `crash_build_issue_url()`. **Settings → Crash report** → **Cross** now opens
  a bounded (`<= 1800` bytes) GitHub new-issue URL with `title` and `body`
  prefilled from the viewer's already-redacted launch error/crash summary/log
  lines plus Tessel and Minecraft versions; **Settings → Report a bug** opens
  a generic template with the Tessel version. Fields are re-redacted and
  scrubbed of email addresses, IPv4 addresses and absolute filesystem paths;
  profile names/IDs, game directories and log paths are not included. Titles
  are capped at 110 bytes, body lines at 170 bytes (at most 30), UTF-8-safe and
  percent-encoded; the launcher log records only the base URL and byte length,
  never the query text. The prefilled-issue idea was inspired by AliLauncher's
  crash-report issue flow (MIT, AliHashemYT); this implementation is
  independent Tessel code and no AliLauncher code is bundled.
- **First-launch performance options fix (hardware testing)**: a new profile
  with no `options.txt` previously skipped `mc_options_apply_perf()`, so the
  game created defaults (12–16 chunks, Fancy graphics, 120 FPS cap); 1.18.2 was
  extremely slow (5m47s spawn generation, repeated `Can't keep up`). The
  launcher now writes the console profile (`renderDistance:6`,
  `simulationDistance:5`, `maxFps:60`, Fancy visuals kept, plan-aware graphics
  backend) atomically when `options.txt` is missing.
- **Round 6 host tests and CI**: `tests/update_checker_test.cpp` (version/tag/
  release JSON/URL parsing, settings load/save/cycle, request shape/allowlist,
  async states, cancel/stop/restart) and the `tests/http_policy_test.cpp`
  update-allowlist cases are wired into `make test`.
  `tests/mc_version_test.cpp`/`tests/version_sweep_test.cpp` cover
  `MC_CONFIRMED_VERSIONS`, status labels, manifest-only estimates and the
  experimental warning; `tests/natives_sync_test.cpp` asserts the 3.3.2
  freetype mapping; `tests/crash_report_test.cpp` covers the bounded prefilled
  issue URL (title/body encoding, 30-line/170-byte/110-byte/1800-byte caps,
  token/path/email/IPv4 scrubbing, generic and UTF-8 cases, small buffers);
  `tests/whats_new_test.cpp` checks the Round 6 test-package notes;
  `tests/native_ime_trigger_test.py` checks the menu text-field IME trigger
  and preserved in-world chat/Tab mappings. `tools/check_version.py` now also
  verifies the README
  hardware-confirmed list matches `MC_CONFIRMED_VERSIONS`;
  `tests/version_check_test.py` covers that check.
  `.github/workflows/host-tests.yml` is unchanged.

Known limitations:

- Round-3 features above (Fabric install/launch, per-profile settings/screenshots,
  background SHA-1 verification, rebuilt TLS/contract/diagnostics PRXs, OpenAL
  3D/HRTF and the hardware-testing audio/launcher fixes) are covered by
  `make test` and hardware-confirmed on PS4 for 1.10.
- Round-4 features above (crash report viewer, world manager/backups, resource
  pack manager, play stats/settings backup, optional Fabric API installer and
  version compatibility sweep) are covered by `make test` and
  `make check-version`, hardware-confirmed on PS4 and released as **v1.11**
  (SHA-256
  `906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26`).
- Round-5 features above (What's new, profile colors, world hash manifests and
  safety backups, explicit unsupported-version refusal and the GLFW version
  families) are covered by `make test` and `make check-version`, hardware-
  confirmed on PS4 and released as **v1.12** (SHA-256
  `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`).
- Round-6 changes above (background GitHub release update checker with quiet
  startup toggle, version status labels/experimental launch warning, the
  GLFW 3.3.2 `libfreetype.so` mapping fix and the rebuilt `libSDL3.so`
  menu text-field IME trigger) are covered by `make test` and `make check-version`
  in the **1.13** test package on `round6` and are **pending PS4 hardware
  confirmation** (not released; no package hash yet). Other staged PRXs/assets
  remain the 1.12 files unchanged.
- Minecraft Java has no native gamepad input API. The SDL shim reads the PS4 pad
  and translates it to SDL mouse/keyboard events; the controls are controller-like
  but are not exposed to Minecraft as a native gamepad.
- If relaunch is rejected, Tessel falls back to clean `"exit"` and finally
  `_exit(0)` rather than idling indefinitely.
- Online Play requires a Mojang-approved Entra client ID (see sign-in setup below).
- Supported versions (matching `src/mc_version.cpp`):
  - **Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** 26.4.1, 26.3, 1.16.5, 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11
  - **Confirmed family mappings:** 26.4.1/26.3 (modern LWJGL 3.4.x with `lwjgl-sdl`,
    `/data/tessel/natives/`), 1.16.5 (legacy exact LWJGL 3.2.2 at
    `/data/tessel/natives-lwjgl/3.2.2/`), and the GLFW-based **1.13.2**
    (LWJGL `3.1.6` → `/data/tessel/natives-lwjgl/3.1.6/`), **1.14.2**
    (LWJGL `3.2.1` → `/data/tessel/natives-lwjgl/3.2.1/`), **1.20.1**
    (LWJGL `3.3.1` → `/data/tessel/natives-lwjgl/3.3.1/`), **1.20.4**
    (LWJGL `3.3.2` → `/data/tessel/natives-lwjgl/3.3.2/`) and **1.21.11**
    (LWJGL `3.3.3` → `/data/tessel/natives-lwjgl/3.3.3/`) families. The
    GLFW families use OpenGL (`preferredGraphicsBackend:"opengl"`). Only the
    eight IDs on the authoritative list show **Confirmed**.
  - **Experimental (mapped but not hardware-confirmed):** other IDs that map to
    a supported native family (for example 1.13/1.13.1, 1.14 Pre-Release
    families, 1.14.4/1.15–1.18.2 legacy 3.2.2, 1.19–1.20.2, 1.20.5–1.21.11,
    and matching snapshots such as `24w14potato`, `25w*` except `25w43a`,
    `26.1-snapshot-7`, `26.3-snapshot-4+`). They show **Experimental**, launch
    with an `Experimental: Minecraft <id> is not hardware-confirmed on PS4.`
    warning when their native set is present, and are not claimed as confirmed.
    Caveat: `26.3` snapshots requiring the unstaged `lwjgl-tinyfd`/`lwjgl-spng`
    modules are known native-set gaps — treat them as experimental/unsupported
    and do not rely on them without staged modules.
  - **Not supported yet:** LWJGL 2 clients (1.12.2 and earlier, including
    alpha/beta/early legacy metadata), old LWJGL 3.1.2 snapshots, the LWJGL
    `3.3.6` outlier (`25w43a`), LWJGL 3.4.1 GLFW builds (`26.1`, `26.2`,
    `26.3-snapshot-1`..`3`), and other unknown/ambiguous families. `26.1`/
    `26.2` remain unsupported after the Round 6 audit (GLFW 3.4.1 mandatory
    IME/preedit ABI and GLFWVulkan wrappers not implemented; `26.1` FFM/unsafe
    risk). The launcher shows `Minecraft <version> is not supported yet (...)`
    and does not launch, install `client.jar`, open a crash report or count a
    play.
- Redesigned launcher UI (`src/launcher_ui.h`) with alpha-blended FreeType text
  (`src/text_render.cpp`) and the loading screen (`src/loading_screen.{cpp,h}`)
  are included and hardware-confirmed in 1.09.
- Verbose native diagnostic logging (`sdl.log`, `mesa.log`, `vk_shim.log`,
  `gl.log`) is off by default; enable **Settings → Diagnostic logging** when
  troubleshooting (saved to `/data/tessel/diagnostics.cfg`). The legacy
  `glfw.log`/`dlopen.log`/`openal.log`/`jit.log` paths use the same gate in the
  rebuilt 1.10 PRXs bundled in the release package (see Round 3); Round 4 had
  no native PRX changes (1.11 reused that set), while the 1.12 release adds the
  staged Round 5 GLFW/TinyFD PRXs and the rebuilt shared `libopenal.so` (same
  diagnostics gate; other 1.10/1.11 PRX binaries unchanged).

## Layout

### Launcher and Java/runtime glue (`src/`)

- `src/main.cpp` — launcher main loop, input, Play/Play Offline, async job polling,
  auth/install/download workers and post-game relaunch handoff
- `src/launcher_ui.h` — PS-style launcher renderer built on Scene2D rects +
  FreeType; Round 6 adds Confirmed/Experimental/Not supported version labels,
  the experimental launch warning, and Settings Check for updates / Quiet
  startup check pages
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
- `src/http_policy.{cpp,h}` — pure URL/host allowlist (Mojang + official
  Fabric hosts), header/range/resume/size and temp-sweep policy helpers
  (host-testable)
- `src/fabric.{cpp,h}` — background Fabric Loader install worker (Fabric Meta
  loader list/profile JSON, verified Fabric/Mojang libraries, creates/selects a
  Fabric profile and user `mods/` folder)
- `src/fabric_codec.{cpp,h}` — pure Fabric Maven/profile/loader-list/sidecar
  parsers, Fabric API version picking and validators (host-testable)
- `src/fabric_api.{cpp,h}` — optional background Fabric API installer (official
  `maven.fabricmc.net` metadata/jar/SHA-1 sidecar into the profile `mods/`
  folder; never deletes or downloads other mods)
- `src/fs_util.h` — PS4 stat ABI helpers (seek-based size, masked mode) and
  unique atomic temp-file creation
- `src/mc_version.cpp` — pure version manifest / version JSON / asset index
  parsers and conservative `version_native_classify()` / `version_native_plan()`
  LWJGL/native-set classification, plan directory/label helpers, unsupported
  status text, and the single authoritative `MC_CONFIRMED_VERSIONS` list with
  manifest-only status classification/labels and experimental warning helpers
  (host-testable)
- `src/mc_download.cpp` — version JSON + verified `client.jar` download with
  `.part` resume and stale-temp sweep; refuses unsupported versions or missing
  native sets after saving version JSON and before downloading `client.jar`
- `src/mc_install.cpp` — background install job (libraries, asset index, log
  config, assets) and background full SHA-1 re-verification; fsynced atomic
  `.tessel-installed` marker written only after verification; session negative
  migration cache and legacy-layout SHA-1 migration; corrupt markers never
  repaired
- `src/mc_launch.cpp` — account parser, classpath builders (including version-aware
  library selection), JVM/game args, plan-aware PS4 performance `options.txt`
  profile (Fancy visuals kept; Vulkan for modern/legacy, OpenGL for GLFW)
- `src/jvm_runner.cpp` — loads the Orbis JDK `libjvm.prx` and invokes
  `net.minecraft.client.main.Main`
- `src/profiles.cpp`, `src/profiles.h` — launch profiles (name, Minecraft
  version, vanilla/Fabric loader fields, RAM, extra JVM args, `last_played`,
  `play_count` and accent `color`),
  active-profile persistence (`/data/tessel/launch_profiles.cfg`),
  installed-version sync, auto-sync tombstones, rename/delete metadata and
  per-profile game folders
- `src/whats_new.{cpp,h}` — compiled Round 6 test-package notes with runtime
  `TESSEL_VERSION` substitution, numeric version comparison, one-shot
  show/seed decision table and atomic `/data/tessel/whats_new.cfg` seen marker
  (host-testable)
- `src/update_checker.{cpp,h}` — optional background GitHub release update
  checker: version/tag/release JSON parsing, validated release URL, quiet-check
  `/data/tessel/update_check.cfg` settings and AsyncJob-backed network check
  (host-testable; never downloads/installs anything or sends tokens)
- `src/profile_jvm.h` — shared per-profile RAM/JVM-argument validation and
  reserved-flag rejection (host-testable)
- `src/settings_backup.{cpp,h}` — allowlisted controls/diagnostics/profiles
  backup encode/decode (including profile colors as `profile.color=`), atomic
  `/data/tessel/settings_backup.cfg` read/write and rollback-safe apply
  (host-testable)
- `src/crash_report.{cpp,h}` — bounded crash-report/latest-log reader,
  sanitizing/redaction helpers and `/data/tessel/last_launch.cfg` launch
  outcome marker (host-testable)
- `src/resource_packs.{cpp,h}` — local resource pack listing/path validation
  and line-preserving `options.txt` toggle with `options.txt.bak` (host-testable)
- `src/worlds.{cpp,h}`, `src/world_level.{cpp,h}` — world listing, gzip-NBT
  `level.dat` metadata parser, timestamped v2 backup manifest (`manifest.txt` +
  `files.sha1` per-file/tree SHA-1 sidecar), automatic safety backups before
  restore/delete, legacy v1 restore warning, and create/restore/delete helpers
  (host-testable)
- `src/world_manager.{cpp,h}` — single background world worker with progress
  snapshots/stages, cancellation and UI-thread snapshots; passes profile and
  backup root for safety backups
- `src/disk_space.{cpp,h}` — POSIX host free-space helper and raw PS4
  `fstatfs`/`getfsstat`/`statfs` probe plus pure 472-byte FreeBSD-9 statfs
  parser (host-testable)
- `src/screenshots.{cpp,h}` — pure screenshot listing/path validation/dimension
  caps/aspect-fit helpers (host-testable)
- `src/screenshot_image.{cpp,h}` — worker-side PNG load/decode for the launcher
  screenshot viewer
- `src/controls.cpp`, `src/controls.h` — persisted controller mapping settings
  (`/data/tessel/controls.cfg`)
- `src/launcher_ime.cpp`, `src/launcher_ime.h` — native launcher access to the
  default PS4 system IME dialog (offline-account rename, profile rename and
  extra JVM options)
- `src/diagnostics.cpp`, `src/diagnostics.h` — persisted verbose diagnostic logging
  toggle (`/data/tessel/diagnostics.cfg`), consumed by the native shims
- `src/natives_sync.cpp`, `src/natives_sync.h` — copies bundled modern/legacy and
  additive GLFW native PRXs from `/app0/assets/` into
  `/data/tessel/natives*` on first launch or version change; verifies required
  destination files per native plan (`natives_set_ready`)
- `src/runtime_sync.cpp`, `src/runtime_sync.h` — extracts the bundled JRE/jdkpatch
  archive (`assets/jre-runtime.bundle`) into `/data/tessel/` on first launch or
  version change
- `tools/make_runtime_bundle.py` — host helper that builds `assets/jre-runtime.bundle`
  from a deployed Orbis OpenJDK 25 runtime and jdkpatch directory
- `tools/check_version.py` — version consistency checker (`make check-version`)
  anchored on the Makefile `VERSION`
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
  (1.12 release: high-priority mixer thread to avoid FPS-drop distortion)
  with 3D panning, distance models, cone attenuation, `ALC_SOFT_HRTF` binaural
  rendering and validated API getters
- `native/src/jnidispatch.c` — JNA native entry points
- `native/src/ffi_orbis.c`, `ffi_stub.c` — libffi platform/link glue
- `native/src/gl_shim.c` — minimal `libGL.so.1` proc-address bridge, including
  `glXGetProcAddress`/`glXGetProcAddressARB` aliases for LWJGL 3.2.x
- `native/src/glfw_shim.c` — GLFW 3.3 C ABI shim over libSDL3 for legacy
  LWJGL 3.2.2 clients; compile-time `TESSEL_GLFW_EXTENDED` adds GLFW 3.3+/3.4
  ABI entries for `libglfw340.so` (old `libglfw322.so` path unchanged)
- `native/src/lwjgl316_threadlocal.c` — owned JVMTI-free ThreadLocalUtil JNI
  replacement compiled only into `liblwjgl316.so` (uses a
  GetVersion-sized JNI function-table copy instead of the NULL JVMTI env on
  Orbis)
- `native/src/tinyfd_shim.c`, `dyncall_wx_orbis.c`, `orbis_crashlog.c` — legacy
  LWJGL 3.2.2 tinyfd/dyncall support and opt-in crash logger; compile-time
  `TESSEL_TINYFD_33` adds LWJGL 3.3+ global getter/setter JNI surface for
  `liblwjgl_tinyfd33.so` (old `liblwjgl_tinyfd322.so` path unchanged)
- `native/src/orbis_contract.c`, `orbis_tls.c` — Orbis JDK PRX contract
  (musl thread-lock enable + ABI offset check) and external 16 KiB per-thread
  TLS allocator with 128 recyclable slots
- `native/src/tessel_diag.h` — shared `diagnostics.cfg` parser/gate with
  launcher-parity semantics used by the SDL3, Vulkan, GL, GLFW, LWJGL, OpenAL,
  tinyfd and dyncall shims
- `native/src/profiles/default_offline.json` — local offline profile defaults
- `native/patch_tls_relocs.py` — patches PRX `R_X86_64_DTPMOD64` relocations to
  `NONE` and rejects unsupported TLS relocations before `create-fself`
- `native/README.md` — native stack and PRX build/link notes

### Build, assets, tests, docs

- `Makefile` — OpenOrbis launcher/package build → `IV0000-TESS00001_00-TESSEL0000000000.pkg`
- Host self-checks run by `make test` (pure helpers, isolated temp fixtures):
  `auth_codec_test.cpp`, `auth_refresh_test.cpp`, `mc_version_test.cpp`,
  `version_sweep_test.cpp` (real Mojang metadata fixtures under
  `tests/fixtures/version_sweep/`), `mc_launch_test.cpp`,
  `controls_test.cpp`, `profiles_test.cpp`, `settings_backup_test.cpp`,
  `install_marker_test.cpp`, `async_job_test.cpp`, `http_policy_test.cpp`,
  `diagnostics_test.cpp`, `natives_sync_test.cpp`, `runtime_sync_test.cpp`,
  `fabric_codec_test.cpp`, `fabric_api_test.cpp`, `screenshots_test.cpp`,
  `resource_packs_test.cpp`, `crash_report_test.cpp`, `whats_new_test.cpp`,
  `update_checker_test.cpp`, `world_level_test.cpp`, `worlds_test.cpp`,
  `world_manager_test.cpp`, `fs_util_test.cpp`, `native_diag_test.cpp`,
  `loading_screen_test.cpp`, `relaunch_test.cpp`, `text_render_utf8_test.cpp`,
  `runtime_bundle_tool_test.py`, `exit_hook_class_test.py`,
  `native_ime_trigger_test.py`, `musl_libc_abi.py`,
  `version_check_test.py`, plus `openal_fake.c` with `OPENAL_HOST_TEST`
  (including 3D panning/cone/HRTF/API checks). Round 5 extends the mc_version/
  version_sweep/natives_sync/mc_launch/profiles/settings_backup/worlds/
  world_manager tests for GLFW classification/native sets,
  profile colors, What's new and world hash/safety backups. Round 6 adds
  `update_checker_test.cpp` and extends `http_policy_test.cpp` (update
  allowlist), `mc_version_test.cpp`/`version_sweep_test.cpp` (status
  labels/experimental warning), `natives_sync_test.cpp` (3.3.2 freetype),
  `whats_new_test.cpp` (test-package notes), `native_ime_trigger_test.py`
  (menu text-field IME trigger vs in-world Touchpad/chat triggers) and
  `tools/check_version.py`/`version_check_test.py` (README confirmed list vs
  `MC_CONFIRMED_VERSIONS`).
- `tools/check_version.py` + `make check-version` — release-version consistency
  check; `.github/workflows/host-tests.yml` runs host tests and version check in
  GitHub Actions
- `Makefile` targets: `make`, `make test`, `make check-version`, `make clean`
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
make test          # host-side launcher/helper self-checks (Round 6 suite)
make check-version # verify VERSION/confirmed-list consistency across Makefile/tests/docs
```

`make test` compiles host C/C++ checks with `clang`/`clang++` and runs Python
scripts (`python3`). `tests/musl_libc_abi.py` skips cleanly when the OpenOrbis
toolchain `libc.a` is unavailable (e.g. on a CI runner without the toolchain).
The GitHub Actions **Host tests** workflow runs `make test` and the version
check on Ubuntu; no workflow changes were needed for Round 5 or Round 6 (all
new tests are wired into the `Makefile` `test:` recipe and use only existing
host tools and committed metadata fixtures). The 1.12 release is
hardware-confirmed on PS4; the 1.13 test package is pending PS4 confirmation.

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
1.07+ (including 1.09) also bundles the legacy LWJGL 3.2.2 native set, synced to
`/data/tessel/natives-lwjgl/3.2.2/`. The 1.09 package bundles the rebuilt native
PRXs in `assets/` (SDL3, Vulkan, LWJGL and legacy set, GL, OpenAL, JNA); the
version bump makes the launcher sync them into `/data/tessel/natives/` and the
legacy directory. The 1.09 package also includes the 1.16.5 GLFW IME bridge
(chat/command key opens the PS4 keyboard) and the Triangle/Options controller
edge-latch fix for reliable menu transitions. The 1.12 release adds 17 flat
staged `assets/` files for the GLFW families (`liblwjgl316*`,
`liblwjgl321*`, `liblwjgl331*`, `liblwjgl332*`, `liblwjgl333*`, each with
opengl/stb companions, plus `libglfw340.so` and `liblwjgl_tinyfd33.so`) and the
rebuilt shared `libopenal.so`; all other existing 1.10/1.11 PRXs remain staged
byte-identical. Round 6 (1.13 test package) rebuilds only the shared
`libSDL3.so` plus `libglfw322.so`/`libglfw340.so` for the menu text-field IME
trigger and reuses the other staged PRXs and runtime bundle unchanged. Minecraft
game files are never bundled: they are downloaded from Mojang's official servers,
either from **Versions** or automatically when pressing **Play**/ **Play Offline**
for a version that is not installed yet. Fabric Loader files are downloaded only
from official Fabric servers (`meta.fabricmc.net`/`maven.fabricmc.net`) and its
verified library allowlist; mods are user-supplied in the profile `mods/`
folder. During development, native PRXs can also be updated directly via FTP
without rebuilding the launcher package.

**1.13 test package:** the round-6 changes on branch `round6` pass `make test`
and `make check-version` and are a **test package pending PS4 hardware
confirmation** (not released; no package hash yet). It adds the background
GitHub release update checker with **Settings → Check for updates** and the
default-on **Settings → Quiet startup check** (`/data/tessel/update_check.cfg`,
silent offline), `Confirmed`/`Experimental`/`Not supported yet` version labels
with the single `MC_CONFIRMED_VERSIONS` list and experimental launch warning,
the GLFW 3.3.2 `libfreetype.so` sync mapping fix, and the rebuilt `libSDL3.so`
plus `libglfw322.so`/`libglfw340.so` menu text-field IME trigger. `26.1`/`26.2`
remain not supported after the audit
(GLFW 3.4.1 IME/preedit ABI + GLFWVulkan wrappers not implemented; `26.1`
FFM/unsafe risk). Other Round 6 assets reuse the 1.12 staged PRXs and runtime
bundle unchanged; `make` remains a serial PS4 package build.

**1.12 release (historical):** the round-5 changes pass `make test` and `make check-version`,
are hardware-confirmed on PS4 and released as **v1.12**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f` (also
uploaded to `/data/pkg/`). It adds the What's new page with
`/data/tessel/whats_new.cfg`, profile colors (`color=` + `profile.color=`
backup), world backup v2 SHA-1 manifests with automatic safety backups before
restore/delete, clear refusal for unsupported versions, and hardware-confirmed
GLFW-based support for Minecraft 1.13.2, 1.14.2, 1.20.1, 1.20.4 and 1.21.11.
PS4-testing fixes make the crash viewer ignore handled JNA/OSHI/auth/Realms/
narrator warning blocks (no false crash page after 1.20.1/1.20.4/1.21.11 exits)
and rebuild the shared `libopenal.so` with a highest-priority mixer thread for
FPS-drop audio distortion. Package build requires the 17 new staged `assets/`
PRXs, the rebuilt shared `libopenal.so`, the other staged existing PRXs and
runtime bundle; `make` remains a serial PS4 package build. Package hashes can
differ between rebuilds of the same source because of PKG container metadata;
the released file is the hardware-tested build.

**1.11 release (historical):** the round-4 launcher changes passed `make test` and
`make check-version`, were hardware-confirmed on PS4 and were released as
**v1.11**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26` (also
uploaded to `/data/pkg/`). It adds the redacted crash report viewer, background
world manager/backups, resource pack manager, profile play stats/settings
backup, optional official Fabric API installer and the version compatibility
sweep. Round 4 had no native PRX changes, so the staged 1.10 native set is
reused unchanged. Package hashes can differ between rebuilds of the same source
because of PKG container metadata; the released file is the hardware-tested
build.

**1.10 release (historical):** the round-3 launcher/native changes pass the host suite and
`make check-version`, are hardware-confirmed on PS4, and are released as
**v1.10**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` (also
uploaded to `/data/pkg/`); it bundles the rebuilt native PRXs from `assets/`
(TLS/contract/diagnostics, OpenAL 3D/HRTF/audio fixes, Fabric/profile/
screenshot/background-SHA-1 features). The package hash can differ between
rebuilds of the same source because of PKG container metadata; the released
file is the hardware-tested build.

**1.09 release (historical):** the round-2 launcher/native changes pass `make test` and are
released as **v1.09**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba`; it bundles
the rebuilt native PRXs from `assets/` (SDL3, Vulkan, GL, modern/legacy LWJGL,
OpenAL, GLFW, tinyfd) and the Orbis OpenJDK runtime. See the GitHub release
notes for the 1.09 summary.

## Runtime data on the console

- `/data/tessel/natives/` — native `.so` PRXs: `libvulkan.so.1`, `libSDL3.so`,
  `liblwjgl.so`, `liblwjgl_vma.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`,
  `libopenal.so`, `libfreetype.so`, `libshaderc.so`, `libspirv-cross.so`,
  `libjnidispatch.so`, `libGL.so.1`
- `/data/tessel/natives-lwjgl/3.2.2/` — legacy LWJGL 3.2.2 native set
  (`liblwjgl.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`, `liblwjgl_tinyfd.so`,
  `libglfw.so`, plus `libGL.so.1`, `libopenal.so`, `libjnidispatch.so`);
  hardware-confirmed on 1.16.5
- `/data/tessel/natives-lwjgl/3.1.6/` and
  `/data/tessel/natives-lwjgl/3.2.1/` — **hardware-confirmed in 1.12** GLFW
  sets (tested with 1.13.2 and 1.14.2):
  `liblwjgl.so`/`liblwjgl_opengl.so`/`liblwjgl_stb.so`
  from `liblwjgl316*`/`liblwjgl321*`, `libglfw.so` from `libglfw322.so`, plus
  shared `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` (no tinyfd/freetype)
- `/data/tessel/natives-lwjgl/3.3.1/` and
  `/data/tessel/natives-lwjgl/3.3.2/` — **hardware-confirmed in 1.12** GLFW
  sets (tested with 1.20.1 and 1.20.4): `liblwjgl*` from the matching family,
  `libglfw.so` from `libglfw340.so`, `liblwjgl_tinyfd.so` from
  `liblwjgl_tinyfd33.so`, plus shared GL/OpenAL/JNA
- `/data/tessel/natives-lwjgl/3.3.3/` — **hardware-confirmed in 1.12** GLFW set
  (tested with 1.21.11) as above plus existing `libfreetype.so`
- `/data/tessel/jre/25/` — Orbis OpenJDK 25 runtime (`lib/server/libjvm.prx` etc.)
- `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` +
  `/data/tessel/jvm_extra.txt` containing
  `--patch-module=jdk.net=/data/tessel/jdkpatch` — required because the launcher
  reports `-Dos.name=FreeBSD` for LWJGL while the Orbis JDK checks for `Orbis` in
  `ExtendedSocketOptions`
- `/data/tessel/versions/26.4.1/` — `client.jar`, version JSON and `.tessel-installed`
  completion marker (written only after all required files pass full SHA-1 +
  exact-size verification; unmarked legacy layouts are verified and migrated in
  the background)
- `/data/tessel/libraries/`, `/data/tessel/assets/`, `/data/tessel/game/`,
  `/data/tessel/tmp/` — `tmp/`, `tmp/jna/`, `tmp/lwjgl/`, `tmp/netty/` are
  created/tightened to mode 0700; download temp files use `.part` and unique
  `.tmp.<pid>.<seq>` names (orphaned `.tmp`/`.tmp.*` files are swept; `.part`
  resumes are kept)
- `/data/tessel/controls.cfg`, `/data/tessel/diagnostics.cfg`,
  `/data/tessel/launch_profiles.cfg` — launcher settings and profiles (including
  per-profile `ram=`/`jvm_args=`, `color=<name>|<token>` for non-default profile
  colors, Fabric loader fields, `play_count=`, `last_played=` and `noauto=`
  tombstones), written atomically via unique 0644 temp files
- `/data/tessel/settings_backup.cfg` — allowlisted settings export/import file
  (controls, diagnostic logging and launch profiles including `profile.color=`
  for non-default colors; 0644 atomic write; never contains account data,
  tokens, `client_id`, the offline profile or arbitrary runtime files;
  `whats_new.cfg` is intentionally excluded)
- `/data/tessel/whats_new.cfg` — bounded atomic 0644 What's new seen marker
  containing only `last_seen_version=<version>` (e.g. `1.13`); determines
  automatic once-per-update display and upgrade detection from prior install
  state; never contains secrets
- `/data/tessel/update_check.cfg` — Round 6 Quiet startup check preference
  (`quiet_check=0/1`; atomic 0644; missing/corrupt defaults On; bounded 256
  bytes; symlink/non-regular rejected; excluded from `settings_backup.cfg`;
  never contains account data or tokens)
- `/data/tessel/last_launch.cfg` — atomic 0644 launch outcome marker consumed by
  the crash report viewer on the next launcher start (profile/version/game dir,
  previous crash-report filename and redacted launch error only; cleared after a
  clean Minecraft return; never stores tokens or account data)
- `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/` — world backups containing
  `world/` (full copy of the world folder), `manifest.txt` (version 2: world
  folder, profile, display name, created timestamp, bytes, files, `tree_sha1`
  and `origin=manual|safety-restore|safety-delete`) and `files.sha1` (header
  `tessel-world-files=1`, sorted relative paths with per-file SHA-1 and exact
  size; legacy v1 backups without `files.sha1` remain restorable with an
  unverified warning); backups and automatic safety backups are kept until
  deleted manually
- `/data/tessel/fabric/<mc>/<loader>/` — Fabric profile metadata
  (`profile.json`) and verified loader libraries (`libs/`); no mods are bundled
  or downloaded automatically
- `/data/tessel/games/<profile>/mods/` and
  `/data/tessel/games/<profile>/screenshots/` — user-supplied Fabric mods,
  optional verified `fabric-api-<version>.jar` installed on request, and
  per-profile screenshots (default 26.4.1 uses `/data/tessel/game`)
- `/data/tessel/games/<profile>/saves/`, `resourcepacks/`, `options.txt` and
  `options.txt.bak` — per-profile worlds managed by the world manager,
  user-supplied local resource packs, and the line-preserving options backup
  made before resource-pack toggles; Minecraft also writes
  `logs/latest.log` and `crash-reports/*.txt` in the profile game folder for the
  crash report viewer (default profile uses `/data/tessel/game`)
- `/data/tessel/profiles/default_offline.json` — local offline profile
- `/data/tessel/settings.cfg` — user's Entra public client ID (never in repo)
- `/data/tessel/account.json` — saved account + refresh token (mode 0600, atomic
  temp+fsync+rename, never logged)
- `/data/tessel/versions/<id>/.tessel-installed` — fsynced atomic completion
  marker (only after a full SHA-1 pass); failed legacy-layout verification is
  cached per session; background verification invalidates it on mismatch

## Using the launcher / controls

Launcher: **D-pad or left stick** moves; **Cross** selects; **Circle** goes back.
**Play** uses the saved account; **Play Offline** launches the local offline
profile; **Accounts → Rename offline account** uses the PS4 system keyboard to
change the local offline player name (1-16 letters, numbers or underscores);
**Profiles** selects which version Play and Play Offline launch and opens a
profile detail page showing **Last played** / **Play count** with **Set active
profile**, **Memory (RAM)** (512–1536 MB), **Extra JVM options**, **Rename
profile**, **Delete profile** (keeps the game folder), **Worlds**,
**Screenshots** (aspect-fit preview + fullscreen Cross view), **Install Fabric
API**, **Resource packs** and **Profile color** (cycles 8 accent colors; dots
appear in profile lists/details; a profile is added automatically for every
version installed from **Versions**; each profile keeps its own game folder
under `/data/tessel/games/`, except the default 26.4.1 profile which keeps
`/data/tessel/game`); **Accounts** runs Microsoft device-code sign-in;
**Versions** downloads and installs verified game files and shows each version's
`Confirmed`, `Experimental` or `Not supported yet` label; **Square** toggles
snapshot entries on/off (hidden by default; snapshots such as `24w03a` are
Experimental). Unsupported versions or
missing native sets show a clear message and are not downloaded/launched);
**Settings → Install Fabric** installs Fabric Loader for the active version and
selects a `Fabric <version>` profile (user mods go in its `mods/` folder);
**Settings → Test network** performs an HTTPS GET to Mojang's version manifest;
**Settings → Check for updates** runs a manual GitHub release check and shows
the result/release URL; **Settings → Quiet startup check** toggles the default-on
background startup check (`/data/tessel/update_check.cfg`); **Settings → What's
new** reopens the release notes; **Settings → Report a bug** opens the GitHub
new-issue page in the PS4 web browser with a generic Tessel-version template
(Crash report prefill opens from the crash viewer). Opening Play/Play Offline
on an unsupported version shows
`Minecraft <version> is not supported yet (...)`
without launching, opening the crash viewer or incrementing the profile play
count; an Experimental version logs/shows the one-line
`Experimental: Minecraft <id> is not hardware-confirmed on PS4.` launch warning.

Round 4–6 launcher pages:

- **Worlds** (profile detail): D-pad/stick picks a world (name, size, last
  played); **Cross** opens **Back up world**, **Restore from backup** or
  **Delete world**. Backups are stored under `/data/tessel/backups/` and use a
  timestamped folder with `world/`, `manifest.txt`, and `files.sha1` hash
  manifest; restore and delete both show a confirmation screen. Restore verifies
  the v2 hash manifest before replacing the current world (legacy v1 backups
  restore with an unverified warning), creates an automatic hashed safety backup
  first, and keeps the selected backup; delete creates an automatic safety
  backup before permanently removing the world folder after confirmation and
  also keeps backups. If the safety backup fails or is cancelled, the world is
  left intact. Backup detail shows integrity status
  (`SHA-1 manifest (verified on restore)` or `Legacy backup (no file hashes)`)
  and whether it is an automatic safety backup. Operations run in the
  background with progress/stage messages and can be cancelled before
  completion; safety backups created before cancellation are kept.
- **Resource packs** (profile detail): lists local packs from the profile's
  `resourcepacks/` folder; **Cross** enables/disables the selected pack in
  `options.txt` (backing the previous file up as `options.txt.bak`; changes
  apply next launch). Tessel never downloads or bundles resource packs.
- **Install Fabric API** (Fabric profile detail): optional confirmation page
  that downloads only the official Fabric API jar + `.sha1` sidecar from
  `maven.fabricmc.net`, verifies SHA-1 and places it in the profile `mods/`
  folder. It never deletes existing mods and downloads no other mods.
- **Crash report** (Settings): scroll the redacted summary of the active
  profile's `logs/latest.log` and newest `crash-reports/*.txt` with the
  D-pad/stick; **Cross** opens a prefilled GitHub issue with the redacted
  summary (bounded/encoded, paths/emails/IPs scrubbed) and **Circle** goes
  back. The report also opens automatically after a failed launch or when the
  previous launch marker shows crash evidence. Displayed log/crash paths can be
  copied if needed; tokens/account secrets are redacted and account files are
  never read.
- **Back up settings** (Settings): **Export settings** writes
  `/data/tessel/settings_backup.cfg` (controls, diagnostic logging and launch
  profiles including play stats and `profile.color=` for non-default colors
  only); **Import settings** validates the file and asks **Import and overwrite
  settings?** before replacing `controls.cfg`, `diagnostics.cfg` and
  `launch_profiles.cfg`. Account data, tokens, `client_id`, the offline profile,
  game folders, worlds, screenshots, mods and `whats_new.cfg` are excluded and
  never touched by import/export.
- **Profile color** (profile detail): cycles the profile's accent color through
  Blue, Teal, Green, Amber, Orange, Pink, Purple and Gray; saves immediately as
  `color=<name>|<token>` (non-default only) in `launch_profiles.cfg` and appears
  as a colored dot in profile lists and detail headers.
- **What's new** (Settings): opens the compiled Round 6 test-package notes for
  the running `TESSEL_VERSION`; D-pad/left stick scrolls and **Cross** or
  **Circle** closes. The page also opens automatically once after an update or
  on an existing installation upgrading to 1.13, seeds silently on a fresh
  install or downgrade, and defers to the crash report if that opened first.
  Seen state is stored in `/data/tessel/whats_new.cfg`; the marker is left
  unwritten until the page can be shown so a deferred What's new appears next
  normal start.
- **Check for updates** (Settings): runs the background GitHub release check on
  demand and shows checking/update-available/up-to-date/failed/cancelled status
  plus the validated release page URL; it never downloads, installs or sends
  tokens/account data.
- **Quiet startup check** (Settings): toggles the default-on startup check saved
  to `/data/tessel/update_check.cfg`; changes take effect at the next start.
  Available updates show a notice, while failures/offline checks stay silent.

Minecraft (since Java Edition has no native gamepad support, the SDL shim translates
the PS4 pad):

- Menus/cursor mode: left stick or D-pad moves the pointer; Cross = left
  click/confirm; Circle = right click; Options = Escape; Triangle = inventory
  (`E`); Square = swap off-hand (`F`); L1/R1 = scroll wheel. Clicking a text
  field opens the PS4 system keyboard automatically; Touchpad also opens it for
  the focused field as a manual fallback on GLFW versions.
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
  to `/data/tessel/diagnostics.cfg` atomically. The legacy
  `glfw.log`/`dlopen.log`/`openal.log`/`jit.log` shims also read this gate (off
  by default) and log files use mode 0644.
- The in-game software cursor is a smooth anti-aliased white arrow with a dark
  outline and soft shadow (replacing the earlier chunky pixel arrow).
- Text fields use the **default PS4 system keyboard dialog**:
  **Cross = enter/select character, Circle = back/cancel, R2 = confirm text**.
  When editing an existing field (server name/address, etc.) the IME opens
  prefilled with the field's current text so it can be edited/backspaced, and
  confirming replaces the field with the edited value; R2 confirm also sends
  Enter (sending chat/closing the chat box). Clicking a text field opens the
  keyboard automatically in menus on legacy GLFW versions; tapping **Touchpad**
  with the field focused also opens it if needed (in-game chat opens the
  keyboard from D-pad right / `T`). Controlled by `native/src/sdl3_shim.c`.

## Logs on the console

Verbose native diagnostic logs (`sdl.log`, `mesa.log`, `vk_shim.log`, `gl.log`)
are off by default. The legacy `glfw.log`, `dlopen.log`, `openal.log` and
`jit.log` files use the same diagnostics gate and are also off by default in
the bundled 1.10-gated PRXs (reused unchanged by 1.11 and the 1.12 release
except the rebuilt shared `libopenal.so`; Round 5 adds the new GLFW/TinyFD
PRXs and Round 6 rebuilds `libSDL3.so` for the menu text-field IME trigger while
other PRXs stay unchanged). Round 6's update checker logs
only quiet/manual check start/result/error status summaries in `launcher.log`
(version/status lines; no tokens/account data, and the API request sends none).
**Settings → Crash report** shows a bounded, redacted summary of the active
profile's `<game_dir>/logs/latest.log` and newest `crash-reports/*.txt`; the
viewer's Cross action prefills a bounded, redacted GitHub issue (path/email/IP
scrubbed) while full log paths remain copyable; it never reads `account.json`,
`settings.cfg`, `launcher.log` or `java.log`. Enable **Settings → Diagnostic logging** in the launcher,
relaunch Minecraft, then fetch them:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
curl -sS -o sdl.log      ftp://<PS4_IP>:2121/data/tessel/sdl.log
curl -sS -o mesa.log     ftp://<PS4_IP>:2121/data/tessel/mesa.log
curl -sS -o java.log     ftp://<PS4_IP>:2121/data/tessel/java.log
```

Other useful files: `/data/tessel/game/logs/latest.log` and
`/data/tessel/game/crash-reports/*.txt` (Minecraft logs/crash reports for the
default profile; other profiles use their own game folder),
`/data/tessel/vk_shim.log`, `/data/tessel/gl.log`, `/data/tessel/dlopen.log`,
`/data/tessel/glfw.log`, `/data/tessel/openal.log`, `/data/tessel/jit.log`,
`/data/tessel/gc.log` (new log files use mode 0644; legacy shim logs are gated
by diagnostic logging).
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

The 1.09 launcher refreshes saved Microsoft tokens on a monotonic deadline
(including across restarts via persisted `ms_expires_at`/`ms_expires_in`) with
bounded backoff and preserves the account on transient failures; `invalid_grant`
clears the saved account and requires a fresh sign-in.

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

`main` holds the released, hardware-confirmed **v1.12** package (Round 5); the
`round5` branch was fast-forward merged into `main` and deleted. Branch
`round6` holds the **1.13** test package (Round 6), host-tested with `make test`
and `make check-version` and pending PS4 hardware confirmation (not released;
no package hash yet). The launcher/package version **1.13** is this Round 6 test
package; **v1.12** remains the latest released/hardware-confirmed version on
`main` (the 1.11 package remains available for rollback). It builds on the
native RenderPearl Vulkan stack, the merged `version-compat` legacy LWJGL 3.2.2
support, the loading screen work, the round-2 hardening released as v1.09
(relaunch, async workers, auth refresh, HTTP policy, file/stat ABI and log
gating), the round-3 work released as **v1.10** (Fabric profiles, per-profile
RAM/JVM/rename/delete and screenshot viewer, background SHA-1 integrity, native
TLS/contract/diagnostics parity, OpenAL 3D/HRTF/audio fixes, plus CI/version
tooling), the Round 4 features released as **v1.11** (redacted crash report
viewer, background world manager/backups, resource pack manager, play
stats/settings backup, optional Fabric API installer and version compatibility
sweep), and the Round 5 features released as **v1.12** (What's new page,
profile colors, world backup SHA-1 manifests and safety backups, hardware-
confirmed support for 1.13.2/1.14.2/1.20.1/1.20.4/1.21.11, PS4-testing
crash-noise filtering and high-priority OpenAL mixer fixes). Round 6 (1.13 test
package) adds the background GitHub release update checker + quiet startup
toggle, version status labels/experimental launch warning, and the GLFW 3.3.2
`libfreetype.so` mapping fix and the rebuilt `libSDL3.so` menu text-field IME
trigger (other PRXs/assets unchanged); `26.1`/`26.2` remain not supported after
the GLFW 3.4.1 audit.
