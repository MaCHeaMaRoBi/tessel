# Round 5 — Tessel 1.12 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Merged into `main` (commits `05d92fa`, `6554a84`, `12507f3`, `b6f99ef`,
`a9c3bce`, `385ff56`, `a337ae0`, `7ab80fc`, `4a288d8` and supporting
docs/tests/version-bump commits; `round5` was fast-forward merged and deleted)
at launcher/package version **1.12**. All Round 5 work is covered by
`make test` and `make check-version`, hardware-confirmed on PS4 and released as
**v1.12**. The release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg`
with SHA-256 `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`
(also uploaded to `/data/pkg/`). Package hashes can differ between rebuilds of
the same source because of PKG container metadata; the released file is the
hardware-tested build (a fresh build from the same commit was extracted and
verified byte-identical to the released package across all 44 files).

- **GLFW native sets and version gating**: `src/mc_version.{cpp,h}`
  adds `McNativeClassification` / `version_native_classify()` (exact allowed
  Linux x86_64 `org.lwjgl:lwjgl` family + `lwjgl-glfw`/`lwjgl-sdl` windowing
  module), `mc_native_plan_supported()`, labels/set IDs, `mc_native_plan_dir()`
  and `mc_native_unsupported_status()`. Hardware-confirmed mappings stay
  unchanged: 26.4.1/26.3 modern LWJGL 3.4.x + `lwjgl-sdl` →
  `/data/tessel/natives`; exact LWJGL 3.2.2 (1.16.5/1.14.3–1.18.2 era) →
  `/data/tessel/natives-lwjgl/3.2.2`. New **hardware-confirmed** mappings
  (tested versions: 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11): LWJGL 3.1.6
  (1.13–1.13.2; tested 1.13.2) → `/data/tessel/natives-lwjgl/3.1.6`; 3.2.1
  (1.14–1.14.2; tested 1.14.2) → `3.2.1`; 3.3.1 (1.19–1.20.1; tested 1.20.1)
  → `3.3.1`; 3.3.2 (1.20.2–1.20.4; tested 1.20.4) → `3.3.2`; 3.3.3
  (1.20.5–1.21.11 and matching snapshots; tested 1.21.11) → `3.3.3`.
  `26.3-snapshot-4`
  (`3.4.1` + `lwjgl-sdl`) remains modern SDL. Unsupported: LWJGL 2 (1.12.2 and
  earlier), alpha/beta/early legacy metadata, old LWJGL 3.1.2 snapshots, LWJGL
  3.3.6 outlier (`25w43a`), LWJGL 3.4.1 GLFW (`26.1`, `26.2`,
  `26.3-snapshot-1`..`3`) and unknown/ambiguous families. `main.cpp` verifies
  the classified native set is present (`natives_set_ready`) and refuses
  Play (online/offline), auto-install, Fabric-install checks and Versions installs
  with `Minecraft <id> is not supported yet (...)` or `... native files are
  missing - reinstall package`; planned refusals do not write launch markers,
  open the crash report, or increment `play_count`. `mc_download.cpp` refuses
  unsupported/missing-native versions after caching version JSON and before
  downloading `client.jar` (returns `MC_DOWNLOAD_UNSUPPORTED`/
  `MC_DOWNLOAD_MISSING_NATIVES`). Version-aware classpath construction omits
  LWJGL per-platform `*-natives-*.jar` entries so LWJGL 3.3+ loads the PS4 PRX
  from `org.lwjgl.librarypath` instead of extracting a Linux ELF into
  `/data/tessel/tmp/lwjgl` (found by 1.20.1 testing). `mc_launch.cpp` applies
  `preferredGraphicsBackend:"opengl"` for GLFW plans and keeps
  `"vulkan"` for modern SDL/legacy 3.2.2. `natives_sync.cpp` maps each set to
  its destination directory; GLFW sets are additive optional (skipped
  if their unique probe assets are absent; partial staging fails loudly) while
  modern/legacy remain required. When the native version stamp already matches,
  optional GLFW sets are content-verified (SHA-1) and repaired if a
  rebuilt package ships a same-version PRX hotfix; small shared PRXs
  (`libopenal.so`, `libGL.so.1`, `libjnidispatch.so`, `libfreetype.so`) are
  content-verified for required sets too (large modern/legacy PRXs remain
  stamp-skipped). Tests: `mc_version_test.cpp` (classification,
  directories, status text, ambiguous rules), `version_sweep_test.cpp`
  (fixtures extended with real unmodified `1.20.4` and `26.3-snapshot-1` JSONs
  — now 57 manifest entries, 23 version JSONs — plus edge cases),
  `mc_launch_test.cpp` (plan-aware backend), `natives_sync_test.cpp`
  (per-set sync/readiness/optional/partial/error paths).
- **What's new and profile colors**: `src/whats_new.{cpp,h}` adds compiled
  Round 5 notes (ASCII, `{VERSION}` substituted at runtime from `TESSEL_VERSION`;
  no hard-coded note version), bounded view/scroll helpers, numeric version
  parsing/comparison (`1.11` ↔ `1.12`), atomic 0644
  `/data/tessel/whats_new.cfg` (`last_seen_version=<version>`, max 256 bytes,
  regular/no-follow, symlink rejected, last valid line wins), prior-install
  detection from existing launcher state markers (`launch_profiles.cfg`,
  `controls.cfg`, `diagnostics.cfg`, `.tessel_runtime_version`,
  `natives/.tessel_natives_version`, `whats_new.cfg`) and show/seed/NONE
  decision table: upgrades/prior installs show once, fresh installs and
  downgrades seed silently. `main.cpp` auto-opens it after initialization unless
  the crash report opened first (then seen marker is left unwritten and shown on
  the next normal start); **Settings → What's new** reopens it; D-pad/stick
  scrolls, Cross/Circle closes. `whats_new.cfg` is intentionally excluded from
  settings backup. Profiles gain 8 accent colors (`PROFILE_COLOR_COUNT`:
  Blue default, Teal, Green, Amber, Orange, Pink, Purple, Gray) via
  `profiles_color_*`/`profiles_set_color`; **Profiles → profile → Profile
  color** cycles and persists non-default `color=<name>|<token>` lines in
  `launch_profiles.cfg` (old configs default Blue; rename/upsert preserve
  color). `settings_backup.cpp` allowlists `profile.color=<name>|<token>`
  (non-default only; malformed/unknown/invalid/duplicate profile errors
  rejected; old backups default Blue). UI adds colored dots in profile lists
  and detail headers and fixes the Settings panel dispatch bug (some selections
  showed the wrong panel). Tests: `whats_new_test.cpp`,
  `profiles_test.cpp` (palette/persistence/backward compatibility/rename/remove/
  invalid), `settings_backup_test.cpp` (`profile.color` allowlist/roundtrip/
  rejection).
- **World backup integrity and safety backups**: `src/worlds.{cpp,h}` upgrades
  backups to manifest v2 under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/{world,manifest.txt,files.sha1}`.
  `manifest.txt` records `version=2`, encoded world/display/profile, created
  timestamp, exact `bytes`/`files`, `tree_sha1` (SHA-1 of the sidecar bytes) and
  `origin=manual|safety-restore|safety-delete`. `files.sha1` has header
  `tessel-world-files=1` and sorted canonical URL-encoded relative paths with
  lines `<sha1> <size> <path>`, per-file SHA-1 and exact size (bounds: 65,536
  files, 16 MiB sidecar, 4 KiB manifest/line, 1024-byte raw relative path as
  defined in `worlds.h`); manifest counts/tree hash must match the sidecar.
  Restore validates sidecar/manifest structure, rejects
  tampered/missing/truncated/symlinked/traversal entries or mismatched world
  before touching the saved world, stages a copy with streaming SHA-1/size
  verification (`compare_manifest_entries`), creates an automatic hashed safety
  backup of an existing target world (`origin=safety-restore`), then swaps the
  folder and restores the old folder on swap failure. Delete first creates an
  automatic hashed safety backup (`origin=safety-delete`); if safety backup
  fails or is cancelled, delete/restore aborts and the world remains intact.
  Restoring into a missing world creates no safety backup. Legacy v1 backups
  (no hashes) remain listed as legacy and restorable unverified with warning
  (`*legacy_unverified_out`; UI/status notes); v2 backups require structural
  sidecar validity to be listed/restored. `world_manager` passes profile and
  backup root, reports stages via `WorldJobStatus.stage` and progress messages
  (measure/copy/verify/safety/swap/delete), and keeps buffers/recursion
  heap-safe for PS4 ~64 KiB worker stacks. UI shows integrity status, safety
  origin, stage titles, and safety backup IDs/warnings in completion/cancel
  messages; backups and safety backups are never deleted by restore/delete
  cleanup. Tests: `worlds_test.cpp` and `world_manager_test.cpp` cover v2
  manifest/sidecar/hash/tamper/symlink/traversal/missing-sidecar, legacy v1
  warning, safety backup creation/failure/low-space/cancel, restore missing
  target, delete safety ordering, suffix collisions and manager stages/messages.
- **Native shim additions (guarded)**: `native/src/glfw_shim.c` adds
  `TESSEL_GLFW_EXTENDED` API surface for GLFW 3.3+/3.4 (`glfwInitAllocator`,
  `glfwInitVulkanLoader`, `glfwGetCocoaWindow`, title storage/query,
  `GLFW_NO_API` handling, version 3.4.0) used only for
  `assets/libglfw340.so`; `native/src/tinyfd_shim.c` adds `TESSEL_TINYFD_33`
  global getter/setter JNI entries used only for
  `assets/liblwjgl_tinyfd33.so`. `native/src/lwjgl316_threadlocal.c` is an
  owned replacement for LWJGL 3.1.6's JVMTI-dependent ThreadLocalUtil JNI
  methods, compiled only into `assets/liblwjgl316.so`; PS4 testing of 1.13.2
  found `jvmti` NULL on the Orbis JDK (SIGSEGV during GL capability setup) and
  the replacement copies the JNI function table using GetVersion-derived
  sizing like LWJGL 3.2.1+ instead of touching JVMTI. Legacy `libglfw322.so`
  and `liblwjgl_tinyfd322.so` are untouched. 17 new PRXs are staged flat in
  `assets/` (hashes below); existing 1.10/1.11 PRX hashes remain unchanged
  except the rebuilt shared `libopenal.so` (hash below).
  `THIRD_PARTY_NOTICES.md` records LWJGL 3.1.6/3.2.1/3.3.1–3.3.3, dyncall and
  GLFW 3.3/3.4 ABI notices plus the owned ThreadLocalUtil replacement.
- **PS4 testing fixes in the 1.12 release**:
  - `src/crash_report.cpp` now skips timestamped handled multiline warning
    blocks whose stack continuation lines previously looked like crash
    evidence (JNA/OSHI hardware-info warnings, offline auth 401 `Failed to
    verify authentication` / `Failed to fetch user properties`, Realms
    connection warnings, `Failed retrieving storage space for ...`, the
    FreeBSD narrator warning and LWJGL version warnings), so normal exits on
    1.20.1/1.20.4/1.21.11 no longer open a false crash page. Real uncaught
    crashes after those blocks are still detected; regression fixtures in
    `tests/crash_report_test.cpp` cover the 1.20.1/1.20.4/1.21.11 logs.
  - `native/src/openal_fake.c` runs the software mixer thread at
    `ORBIS_KERNEL_PRIO_FIFO_HIGHEST` so the 512-frame/48 kHz `sceAudioOut`
    pacing is not starved during heavy render/GC frames (fixing audio
    distortion/crackle when FPS drops on all versions). `assets/libopenal.so`
    was rebuilt from the same Orbis recipe
    (SHA-256 `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877`)
    and is staged; this shared PRX change is hardware-confirmed on PS4.
- **Tests/CI/docs**: `Makefile` `test:` includes `whats_new_test.cpp` and all
  Round 5 extensions; `.github/workflows/host-tests.yml` remains unchanged
  (`make test` + `python3 tools/check_version.py`); version bumped atomically
  to **1.12** across Makefile, fallbacks, `tests/mc_launch_test.cpp`, docs and
  `tests/version_check_test.py`. README/HANDOFF/native README document the
  1.12 release status, exact confirmed/unsupported version list and the staged
  PRX hashes. All Round 5 behavior is hardware-confirmed on PS4 in the 1.12
  release.

## Release summary (from old HANDOFF Active / known issues)

- **1.12 release (hardware-confirmed; historical)**: version 1.12 is bumped
  consistently in the Makefile/tests/docs and `make test` + `make check-version`
  pass on `main`. Includes What's new + `/data/tessel/whats_new.cfg`, profile
  colors + `profile.color=` backup, world backup v2 hashes/`files.sha1` +
  automatic safety backups + legacy v1 warning, explicit refusal for
  unsupported versions (LWJGL 2, alpha/beta/old 3.1.2, 3.3.6 `25w43a`, 3.4.1
  GLFW `26.1`/`26.2`/`26.3-snapshot-1`..`3`, unknown/ambiguous), and
  hardware-confirmed GLFW sets for 1.13.2 (3.1.6), 1.14.2 (3.2.1), 1.20.1
  (3.3.1), 1.20.4 (3.3.2) and 1.21.11 (3.3.3). 17 new PRXs plus the rebuilt
  high-priority shared `libopenal.so` are staged in `assets/` (hashes below);
  other existing 1.10/1.11 PRX hashes are unchanged. Hardware testing found and
  fixed: 1.13.2 SIGSEGV in stock 3.1.6 JVMTI-dependent ThreadLocalUtil
  (`a9c3bce`), 1.20.1 false crash page from handled OSHI/JNA/auth/narrator
  warning blocks (`a337ae0`), 1.20.4/1.21.11 false crash/error pages from
  handled user-properties/storage-space/Realms warning blocks (`7ab80fc`),
  1.20.1 LWJGL load failure from `*-natives-*.jar` Linux ELF extraction
  (`385ff56`), audio distortion when FPS drops via highest-priority OpenAL
  mixer thread (`4a288d8`), and same-version stale PRX updates via content
  verification (`5bda292`, `4a288d8`). Released as **v1.12** with package
  SHA-256
  `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`.

## Host-testable seams (from old HANDOFF Key technical facts)

- Round-5 host-testable seams: `src/whats_new.{cpp,h}` (compiled notes with
  runtime version substitution, version compare/decision table, atomic
  `/data/tessel/whats_new.cfg` marker, prior-install detection),
  `src/mc_version.{cpp,h}` (`version_native_classify()`, plan support/labels/
  directories, unsupported status text), `src/natives_sync.{cpp,h}`
  (`natives_set_ready()`, additive GLFW set sync), `src/profiles.{cpp,h}`
  (profile color palette/validators/persistence), `src/settings_backup.cpp`
  (`profile.color`), `src/worlds.{cpp,h}` (v2 manifest/`files.sha1`/tree hash/
  verify/safety backups/legacy warning), `src/world_manager.cpp` (stages/
  safety messages), and `src/mc_launch.cpp` (plan-aware
  `preferredGraphicsBackend`). `make test` adds `tests/whats_new_test.cpp` and
  extends `tests/mc_version_test.cpp`, `tests/version_sweep_test.cpp`,
  `tests/natives_sync_test.cpp`, `tests/mc_launch_test.cpp`,
  `tests/profiles_test.cpp`, `tests/settings_backup_test.cpp`,
  `tests/worlds_test.cpp` and `tests/world_manager_test.cpp`; metadata fixtures
  now include unmodified `1.20.4.json` and `26.3-snapshot-1.json` (57 manifest
  entries, 23 version JSONs).

## Staged 1.12 PRX hashes (from old HANDOFF environment list)

  - **1.12 release staged hashes (Round 5 GLFW/TinyFD PRXs and rebuilt
    `libopenal.so`; hardware-confirmed on PS4; existing 1.10/1.11 PRXs above
    remain unchanged except rebuilt `libopenal.so`). Round 6 (released in 1.13)
    rebuilds `assets/libSDL3.so`, `assets/libglfw322.so` and
    `assets/libglfw340.so` for the menu text-field IME trigger and reuses these
    other staged files and hashes unchanged:**
    - `assets/libopenal.so` = `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877`
    - `assets/liblwjgl316.so` = `a251dba53283121232386d6cfd465d4b7e9f96d6fb8c3ac43bbf03fb4149efed`
    - `assets/liblwjgl_opengl316.so` = `73eb3f7e53842875c00bf687c19d64a09ca085bf926d64386873a160efc4f7b8`
    - `assets/liblwjgl_stb316.so` = `817db9a6316a8a3c30c6e142dbea30766e756c497de39bd63168b558b38ce002`
    - `assets/liblwjgl321.so` = `830e90b489695fcdc5dc34c153859dcbc0a20dc00a429a70aa0c4c172e65824f`
    - `assets/liblwjgl_opengl321.so` = `d565d6e8c8e6d21aa626d35e1eb487dd7e4861e4f6c91f86ebe69c243775ca45`
    - `assets/liblwjgl_stb321.so` = `255f79a2406770dfdce78a134291a0d0f2380b65a7d20113e3992c8f5f154474`
    - `assets/liblwjgl331.so` = `702509d23060a891c20bab2cdde85641f5b31a5b4b3e3dbaf280b2ca86b1f98d`
    - `assets/liblwjgl_opengl331.so` = `aa53efe3c8594047a33348aaaa90264d542296a610de6439943e4ee751574978`
    - `assets/liblwjgl_stb331.so` = `40a4dacdbc8236987fdda7495eba3f1a35ee083796cb22dea678575f4ae6d227`
    - `assets/liblwjgl332.so` = `135142d7e7fcabfa8edc2778fb7c6afb167b3f99c7efc7bb3656529992d1ed53`
    - `assets/liblwjgl_opengl332.so` = `4029ffccbdd6b51635e96d12d864a6a9413ecc9c99ed200d1ac9f0477beac2d4`
    - `assets/liblwjgl_stb332.so` = `438d69de78b02a63b62d8201cdcd81d159024465354396df112f9fc75225b314`
    - `assets/liblwjgl333.so` = `6d4bbe74f2810fc16b723c6e064b22b160240875e993d463ecbdb0062d9f55ea`
    - `assets/liblwjgl_opengl333.so` = `85484fb07f6b87ba424d4ffe91b42e10929d7fb1d5df690cca836d6a23ae58f2`
    - `assets/liblwjgl_stb333.so` = `d5423fcfb86d4bb25dbb05f3fab7ddcb209fef8da49df123e45b32f2cd860fb1`
    - `assets/libglfw340.so` = `f8d09f667cd13086a64953dbc7bb4d25d52d86a124de7b2e582f298835c14601`
    - `assets/liblwjgl_tinyfd33.so` = `00e53a5fc99c93f260d13c1cdb65342eed0a9ac8c9d5a94c4580ce7fc2d716e2`

## Launcher UI note (from old HANDOFF Active / known issues)

- **Launcher UI**: Round 4 added the Crash report, Worlds/backups, Resource
  packs, Install Fabric API and Back up settings pages; Round 5 adds the What's
  new page, profile colors, world hash/safety status/progress and unsupported-
  version refusal messages. All Round 5 UI behavior is hardware-confirmed on
  PS4 in the 1.12 release; layout/readability can still be refined in future
  releases.

Round 6 rebuilt PRX hashes are listed in [round-6.md](round-6.md); Round 7 3.4.1 hashes are listed in [round-7.md](round-7.md). All other 1.12 hashes above remained unchanged.
