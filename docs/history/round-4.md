# Round 4 — Tessel 1.11 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Merged into `main` at launcher/package version **1.11**. All Round 4 features
are covered by `make test` and `make check-version`, hardware-confirmed on PS4
and released as **v1.11**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26` (also uploaded
to `/data/pkg/`). Round 4 makes **no native PRX source changes**, so no PRX
rebuild/relink is required; the staged 1.10 native PRX set is reused unchanged.
The package version bump changes the native-sync stamp, so the staged `assets/`
PRXs (and runtime bundle) must still be present when the 1.11 package is built.
Package hashes can differ between rebuilds of the same source because of PKG
container metadata; the released file is the hardware-tested build (a fresh
build from the same commit was extracted and verified byte-identical to the
released package across all 27 files).

- **Redacted crash report viewer**: `src/crash_report.{cpp,h}` (host-testable)
  reads only the selected profile's `<game_dir>/logs/latest.log` and newest
  direct regular `crash-reports/*.txt` file (timestamp/lexical descending; no
  `st_mtime`; symlinks/non-regular entries rejected). It bounds input/output
  (256 KiB latest-log tail, 512 KiB report, 240 lines at 200 chars,
  17 visible lines), strips ANSI/control/tab characters, and redacts
  token/secret/account-pattern values plus literal active profile name/ID; it
  never reads `account.json`, `settings.cfg`, `launcher.log` or `java.log`.
  `src/main.cpp` maintains an atomic 0644 launch marker at
  `/data/tessel/last_launch.cfg` (`CRASH_LAUNCH_STARTED`/`FAILED`, profile,
  version, game dir, previous crash filename, redacted error; no secrets/account
  data). The marker survives the fresh-process relaunch, is consumed on the next
  launcher start, and is cleared after a clean Minecraft return. **Settings →
  Crash report** shows the summary (D-pad/stick scroll, Cross opens GitHub bug
  report, Circle back); it auto-opens after a launch failure or when the previous
  launch left crash evidence. Crash-evidence scanning ignores known benign
  1.16.5 LWJGL 3.2.2/JDK 25 warning lines and INFO/WARN log lines carrying
  handled exception text (such as Realms notification auth failures, OSHI/JNA
  hardware-info warnings, offline auth 401 warnings and the FreeBSD narrator
  warning blocks), so a normal shutdown-hook relaunch does not trigger a false
  crash page. Host tests:
  `tests/crash_report_test.cpp`.
- **Background world manager and backups**: `src/world_level.{cpp,h}` provides
  a bounded gzip-NBT parser for `level.dat` (`LevelName` and `LastPlayed`, 1 MiB
  input / 256 KiB output caps, no symlink following).
  `src/worlds.{cpp,h}` lists direct child world directories under
  `<game_dir>/saves` (up to 64, newest first, seek-based sizes, corrupt metadata
  falls back to folder name), validates traversal/symlink cases, and implements
  timestamped backup/restore/delete: backups live under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/{world,manifest.txt}` with
  URL-encoded manifest values (world folder, profile, display name, created
  timestamp, size); same-second collisions get a numeric suffix; backup/create
  restore use staging folders and clean them on failure/cancel; restore
  verifies the manifest matches the world, refuses symlink world paths and
  restores the old folder on failure; delete recursively removes a world
  without following symlinks and never touches backups. A 64 MiB reserve is
  added to the required free space. `src/disk_space.{cpp,h}` implements the
  raw PS4 free-space probe (`fstatfs` 397, `getfsstat` 395, `statfs` 396
  syscall instructions and pure 472-byte FreeBSD-9 statfs parser: `f_bsize`
  @16, `f_blocks` @32, `f_bavail` @48) because OpenOrbis libc
  statvfs/statfs/`syscall()` are unusable; host tests use POSIX `statvfs`.
  Unknown free space warns but still permits an ENOSPC-safe staged copy.
  `src/world_manager.{cpp,h}` runs scans/backup/restore/delete on one background
  `AsyncJob` with mutex-protected progress/result snapshots, cooperative cancel
  and `world_manager_stop()` before launch/teardown; PS4 worker stacks are
  ~64 KiB, so backup copy buffers and large result lists are heap-allocated
  (a 64 KiB stack copy buffer crashed CE-34878-0 on the first copied file);
  `main.cpp` adds
  **Profiles → profile → Worlds** with world detail/options, backup list,
  restore confirmation and delete confirmation. Host tests:
  `tests/world_level_test.cpp`, `tests/worlds_test.cpp`,
  `tests/world_manager_test.cpp`.
- **Resource pack manager**: `src/resource_packs.{cpp,h}` (host-testable) lists
  local direct children of `<game_dir>/resourcepacks` (up to 64 folders with a
  regular `pack.mcmeta` or regular lowercase `*.zip`; symlinks, non-regular
  entries, dot files and uppercase `.ZIP` skipped; sorted). Enabled flags come
  from the effective (last) `resourcePacks:` line in the profile's
  `options.txt` (canonical `file/<name>` and legacy bare ids). Toggling a pack
  validates direct-child names, preserves unknown/duplicate lines, line endings
  (LF/CRLF) and final-newline state byte-for-byte, rewrites only the last
  `resourcePacks:` line, refuses malformed JSON, oversized (>4 MiB) or symlinked
  `options.txt`, creates a missing file on enable with a `["vanilla"]` baseline,
  and atomically copies the previous file to `options.txt.bak` before an actual
  change (no-op toggles do not rewrite/rotate the backup). Never downloads or
  bundles packs and never touches reserved built-in ids such as `vanilla`.
  **Profiles → profile → Resource packs** toggles packs with Cross; changes apply
  next launch. Host tests: `tests/resource_packs_test.cpp`.
- **Profile play stats and allowlisted settings backup**: profiles now carry
  `last_played` (Unix UTC seconds, 0 = never) and `play_count` (saturating at
  1,000,000,000 / year-9999 timestamp); `profiles_record_launch()` increments
  the counter when handing off to the JVM after all fallible profile/account/
  install checks, and `launch_profiles.cfg` persists
  `play_count=<name>|<n>` / `last_played=<name>|<seconds>`; profile detail shows
  last played and play count. `src/settings_backup.{cpp,h}` defines a single
  allowlisted file `/data/tessel/settings_backup.cfg` (`tessel_settings=1`,
  64 KiB text / 512-byte line caps, atomic 0644 write) containing only controls,
  diagnostics and launch profiles (RAM, JVM args, Fabric fields, play stats,
  tombstones). It never serializes account data, tokens, `client_id`/
  `settings.cfg`, the offline profile or arbitrary runtime files; unknown keys
  are ignored on decode/not re-exported, malformed/duplicate/missing-header
  files are rejected. **Settings → Back up settings → Export/Import settings**
  validates before applying; import requires **Import and overwrite settings?**
  confirmation and rewrites `controls.cfg`/`diagnostics.cfg`/
  `launch_profiles.cfg` via their atomic savers, rolling back earlier files if
  a later save fails. Game folders, worlds, screenshots, mods and account files
  are not touched. Host tests: `tests/profiles_test.cpp` (play stats),
  `tests/settings_backup_test.cpp`.
- **Optional Fabric API installer**: `src/fabric_codec.{cpp,h}` adds Fabric API
  version validation/picking (highest numeric version with exact `+<mc>`
  suffix), Maven URLs/filename rules and `.sha1` sidecar parsing, all restricted
  to the official `maven.fabricmc.net`/existing Fabric HTTPS allowlist.
  `src/fabric_api.{cpp,h}` runs on an `AsyncJob`: fetches
  `https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/maven-metadata.xml`,
  downloads the jar and `.jar.sha1` sidecar from `maven.fabricmc.net` only,
  verifies SHA-1 and size caps, uses `.part` + atomic rename and fsyncs the
  parent directory into `<profile_game_dir>/mods/fabric-api-<version>.jar`.
  It requires a Fabric profile and confirmation (**Profiles → Fabric profile →
  Install Fabric API**), refuses conflicting other `fabric-api-*.jar` files,
  accepts an existing target only when its SHA-1 matches (otherwise reports
  without overwriting/deleting), and never downloads/deletes other user mods.
  Host tests: `tests/fabric_api_test.cpp`, with existing
  `tests/fabric_codec_test.cpp` and `tests/http_policy_test.cpp` covering the
  shared parser and allowlist paths.
- **Version compatibility sweep and validation fixes**: `src/mc_version.{cpp,h}`
  adds conservative `version_native_plan()`/`mc_native_plan_name()`;
  `main.cpp` selects `/data/tessel/natives-lwjgl/3.2.2` for exact LWJGL 3.2.2
  clients and logs the classification/fallback for other LWJGL families instead
  of silently pretending the modern SDL3 set is compatible.
  `profiles_valid_version()` now matches real manifest IDs (spaces and `+`
  allowed, leading/trailing spaces and `..` rejected) and Fabric loader values
  use `fabric_loader_version_valid()`. `tests/version_sweep_test.cpp` exercises
  real unmodified Mojang metadata fixtures in `tests/fixtures/version_sweep/`
  (a 57-entry manifest excerpt including 12 real space-containing IDs plus 21
  version JSONs from `rd-132211` to `26.4.1`, raw-bytes SHA-1 verified against
  the manifest, metadata only/no game jars/no network). Findings: `26.3`/`26.4`
  (LWJGL 3.4.x with `lwjgl-sdl`) classify as modern SDL3 natives; exact LWJGL
  `3.2.2` (`1.14.4`/`1.16.5` era) classifies as legacy 3.2.2; GLFW-based LWJGL 3
  (`1.13.2`/`1.14`/`1.14 Pre-Release 1`, `1.19.4`–`1.21.4`, `25w43a`,
  `26.1`/`26.2`) and LWJGL 2 (`1.7.10`/`1.12.2` and older) are explicitly
  unsupported categories (logged main-set fallback). Duplicate base-artifact
  counts and Linux native-artifact
  counts across releases are pinned. Verified scope at 1.11 remained 26.x
  modern SDL3 (hardware-confirmed 26.4.1/26.3) and the 1.16.5-era LWJGL 3.2.2
  legacy set (hardware-confirmed 1.16.5); other versions were outside verified
  scope. Round 5 below supersedes the main-set fallback with explicit refusal
  and adds hardware-confirmed GLFW sets (tested versions 1.13.2, 1.14.2,
  1.20.1, 1.20.4, 1.21.11), with exact supported/unsupported lists.
- **Tests/CI**: all new host tests are wired into the serial `Makefile` `test:`
  recipe (`crash_report_test.cpp`, `world_level_test.cpp`, `worlds_test.cpp`,
  `world_manager_test.cpp`, `resource_packs_test.cpp`,
  `settings_backup_test.cpp`, `fabric_api_test.cpp`,
  `version_sweep_test.cpp`; `profiles_test.cpp` extended for play stats and
  real-ID validation). `.github/workflows/host-tests.yml` is unchanged and
  still runs `make test` + `python3 tools/check_version.py`; no new CI
  dependencies were added. `make test` now runs all host test files (27 C++
  tests, 3 Python self-checks and `tests/musl_libc_abi.py`), the
  `OPENAL_HOST_TEST` self-check and `tools/check_version.py`.

## Release summary (from old HANDOFF Active / known issues)

- **1.11 release (hardware-confirmed; historical)**: version 1.11 is bumped consistently in
  the Makefile/tests/docs and `make test` + `make check-version` pass on `main`.
  Features are the redacted crash report viewer + `/data/tessel/last_launch.cfg`,
  background world manager with backups under `/data/tessel/backups/` and raw
  PS4 free-space probe, per-profile resource pack manager with `options.txt.bak`,
  profile `last_played`/`play_count` + allowlisted
  `/data/tessel/settings_backup.cfg`, optional official Fabric API installer,
  and the real-metadata version compatibility sweep/profile validation fixes.
  Released as **v1.11** with package SHA-256
  `906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26`. Hardware
  testing found and fixed: stale glyph cache blanking launcher text on relaunch
  (`fb6b884`), OpenOrbis `lstat()` stub hiding worlds and other file checks
  (`8ec4851`), benign 1.16.5 LWJGL/Realms log noise opening a false crash page
  (`19aa882`), and a 64 KiB worker-stack copy buffer crashing world backup with
  `CE-34878-0` (`ce5dad6`). No native PRX changes.

## Host-testable seams (from old HANDOFF Key technical facts)

- Round-4 host-testable seams: `src/crash_report.{cpp,h}` (bounded log/crash
  reader, redaction, `/data/tessel/last_launch.cfg` marker),
  `src/world_level.{cpp,h}` (bounded gzip-NBT `level.dat` parser),
  `src/worlds.{cpp,h}` (listing/backup manifest/create/restore/delete helpers),
  `src/world_manager.{cpp,h}` (one background worker + snapshots),
  `src/disk_space.{cpp,h}` (pure 472-byte PS4 statfs parser/host query),
  `src/resource_packs.{cpp,h}` (pack list + line-preserving `options.txt`
  toggle/backup), `src/settings_backup.{cpp,h}` (allowlisted backup
  encode/decode/apply), `src/fabric_api.{cpp,h}` + `src/fabric_codec.{cpp,h}`
  (official Fabric API version/URL/sidecar validation),
  `src/mc_version.{cpp,h}` (`version_native_plan()`), and the real-metadata
  fixtures under `tests/fixtures/version_sweep/`. `make test` compiles/runs
  `tests/crash_report_test.cpp`, `tests/world_level_test.cpp`,
  `tests/worlds_test.cpp`, `tests/world_manager_test.cpp`,
  `tests/resource_packs_test.cpp`, `tests/settings_backup_test.cpp`,
  `tests/fabric_api_test.cpp`, `tests/version_sweep_test.cpp` and the extended
  `tests/profiles_test.cpp`, in addition to the existing suite.
