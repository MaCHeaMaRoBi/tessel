# Round 3 — Tessel 1.10 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Implemented on branch `round3`, fast-forward merged into `main`, and released as
**v1.10** at launcher/package version **1.10**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` (also at
`/data/pkg/`) and bundles the rebuilt round-3 native PRXs from `assets/`. It is
hardware-confirmed on PS4, including the audio/launcher fixes found during
testing. The package hash can differ between rebuilds of the same source
because of PKG container metadata; the released file is the hardware-tested
build.

- **Fabric profile install**: `src/fabric_codec.{cpp,h}` (host-testable) parses
  Fabric Meta `/v2/versions/loader/<mc>` (stable loader preference), loader
  profile JSON, Maven coordinate paths and `.sha1` sidecars, and validates every
  library URL against the strict Fabric/Mojang HTTPS allowlist
  (`meta.fabricmc.net`, `maven.fabricmc.net` + existing Mojang hosts, no
  redirects/ports/userinfo). `src/fabric.{cpp,h}` runs the install on an
  `AsyncJob` worker: fetches loader list + profile JSON, downloads libraries
  with SHA-1/size verification (using the Maven `.sha1` sidecar when profile
  JSON omits hash/size), stores metadata/libs under
  `/data/tessel/fabric/<mc>/<loader>/`, creates `<profile_game_dir>/mods`, and
  `main.cpp` upserts/selects the `Fabric <mc>` profile (loader=`fabric`,
  `fabric_loader=<version>`). Auto-installs the vanilla base version first if
  missing; Play on a Fabric profile auto-completes missing Fabric files; launch
  uses Fabric profile `mainClass` + jvm args over the vanilla classpath. No
  loader/mods are bundled and no mods are downloaded; mods are user-supplied in
  the profile `mods/` folder. Host tests: `tests/fabric_codec_test.cpp`,
  `tests/http_policy_test.cpp` (Fabric allowlist), `tests/profiles_test.cpp`,
  `tests/mc_launch_test.cpp`.
- **Per-profile settings, rename/delete, screenshot viewer**:
  `src/profiles.{cpp,h}`/`src/profile_jvm.h` add per-profile `ram_mb` (512–1536,
  default 768; 1024 in 1.14 fresh installs OOM'd and was reverted; UI cycles presets 512/768/1024/1280/1536) and validated extra
  `jvm_args` (<=8 tokens, <=63 chars, reserved heap/classpath/library/OS/module
  flags rejected), persisted as `ram=<name>|<mb>` / `jvm_args=<name>|<args>` in
  `/data/tessel/launch_profiles.cfg` (old 2/4-field lines remain compatible).
  `mc_launch_spec` substitutes `-Xmx<ram>M` and inserts extra options before
  required options. Profiles UI detail page supports set-active, RAM, JVM args
  via PS4 IME, rename (validated; safely moves the game folder, refuses to merge
  into an existing folder), delete (confirm; removes config only, keeps
  worlds/saves/mods/screenshots, cannot delete last profile, writes `noauto=`
  tombstone so installed-version sync does not re-add until explicit upsert),
  and Screenshots. `src/screenshots.{cpp,h}` lists up to 64 regular `*.png`
  files under `<game_dir>/screenshots` (timestamp filenames descending, ignores
  symlinks/non-files, never uses `st_mtime`), validates direct child names and
  bounds (4096 px side, 3840x2160 pixels, 32 MiB), and aspect-fits preview;
  `src/screenshot_image.{cpp,h}` decodes PNG on a worker for the list preview
  and fullscreen Cross view (D-pad/stick switches). Host tests:
  `tests/profiles_test.cpp`, `tests/mc_launch_test.cpp`,
  `tests/screenshots_test.cpp`.
- **Background SHA-1 install integrity**: `src/mc_install.{cpp,h}` streams every
  managed file (libraries, asset index, assets, log config, client.jar) through
  SHA-1 + exact size. Markers (`.tessel-installed`) are written only after a
  full pass; `mc_install_verify_start` runs full re-verification of marker-valid
  active profiles on an `AsyncJob` worker at launcher start (fail removes marker
  only if no marker epoch/install superseded it, clears session migration cache
  so next Play repairs), and verifies/marks missing-marker legacy layouts only
  on pass; corrupt markers are reported, never trusted/repaired. UI fast path
  `mc_install_version_installed` checks marker only; download retry replaces a
  corrupt `.part`/destination once on SHA-1 mismatch. Host tests:
  `tests/install_marker_test.cpp` covers marker format/corrupt/odd IDs, legacy
  migration, SHA-1 tamper per file kind, background pass/tamper/cancel/epoch
  safety/stop, profiles fast path and download retry.
- **Native TLS/contract/diagnostics parity**: `native/src/orbis_tls.c` expands to
  128 TLS slots (16 KiB blocks), observes thread exit via an Orbis pthread key
  destructor with a generation token (late destructor cannot free a reused
  slot), tolerates key-create/set failure (slot lasts thread lifetime), and
  clamps offsets >= 16 KiB to 0. `native/src/orbis_contract.c` enables musl
  thread locks from an init-array constructor using named constant
  `TESSEL_MUSL_LIBC_THREADS_MINUS_1_OFFSET = 0x0c`; `tests/musl_libc_abi.py`
  verifies OpenOrbis `libc.a` `__libc` size 0x70 and `__lock`'s PC32 relocation
  target 0x0c (skips cleanly without toolchain/host binutils). `tessel_diag.h`
  now matches launcher `diagnostics_load` within the 511-byte read window:
  `verbose_logs`/`enabled` keys, trimmed key/value, exact case-insensitive
  `1/on/true/yes`, last recognized line wins, 255-byte `fgets` chunking.
  `tests/native_diag_test.cpp` + `tests/diagnostics_test.cpp` cover parity and
  launcher-saved files. Rebuilt PRXs are staged in `assets/` and bundled in the
  1.10 release; hardware-confirmed on PS4.
- **OpenAL 3D/API fixes**: `native/src/openal_fake.c` adds stereo panning for
  mono spatialized sources (center unity; `AL_NONE`/relative/stereo unchanged),
  cone attenuation (`AL_DIRECTION`, `AL_CONE_INNER_ANGLE`, `AL_CONE_OUTER_ANGLE`,
  `AL_CONE_OUTER_GAIN`), per-source/global distance models
  (`AL_EXT_source_distance_model`, `AL_EXT_LINEAR_DISTANCE`,
  `alDistanceModel`/`alSourcei(AL_DISTANCE_MODEL)`), scalar/vector setters and
  getters (`alSourcefv`, `alGetSource3i`, listener position/3f),
  `alSpeedOfSound`, and stricter validation/error codes; `alGetListener*`
  round-trips. OpenAL host self-check (`-DOPENAL_HOST_TEST`) covers resampling,
  queue/processed/unqueue, deferred delete, linear/inverse attenuation, panning,
  listener rotation/relative sources, stereo bypass, cone, HRTF, API getters and
  error sticky-first. The 1.10 mixer also fixes `sceAudioOutOutput` success-return
  pacing (removing periodic 256-frame silent gaps/music clicks), initializes
  fresh sources as `AL_INITIAL` so the first block/disk sound is not dropped,
  and adds `ALC_SOFT_HRTF` binaural rendering (ITD, head-shadow ILD/low-pass,
  front/back/elevation cue) for Minecraft's **Directional Audio** option. PS4
  audio hardware-confirmed.
- **CI/version tooling**: `.github/workflows/host-tests.yml` runs on push, pull
  request and manual dispatch with read-only `contents` permission, concurrency
  cancel, `ubuntu-latest`, 15-minute timeout, ensures clang/clang++ then runs
  `make test` and `python3 tools/check_version.py` (call `make check-version`
  locally). `tools/check_version.py` checks Makefile `VERSION` against
  `src/mc_launch.cpp`/`src/launcher_ui.h` fallbacks, `tests/mc_launch_test.cpp`
  expectation, and explicit current-version markers in `README.md`,
  `HANDOFF.md`, `native/README.md`; historical 1.08/1.09 notes are ignored.
  `tests/version_check_test.py` covers valid tree, per-site mutation failures,
  malformed/missing files and workflow text/schema sanity.

## Release summary (from old HANDOFF Active / known issues)

- **1.10 release (hardware-confirmed; historical)**: version 1.10 in Makefile/tests/docs;
  released as **v1.10** with package SHA-256
  `1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` (also at
  `/data/pkg/`); bundles the rebuilt round-3 PRXs (TLS/contract/diagnostics +
  OpenAL 3D/HRTF/audio fixes and the rest of the rebuild set) in `assets/`.
  Hardware-confirmed on PS4: Fabric install/launch, per-profile RAM/JVM options,
  rename/delete/tombstone/game-folder moves, screenshot list/preview/fullscreen,
  background SHA-1 pass/tamper repair/legacy migration, diagnostics parity,
  OpenAL panning/cone/3D/HRTF, and the hardware-testing audio/launcher fixes
  (output pacing, first-source state, Fabric install-check stack use). Package
  hashes can differ between rebuilds of the same source because of PKG container
  metadata; the released file is the hardware-tested build.

## Staged 1.10 asset hashes and JDK patch (from old HANDOFF environment list)

- Bundled `assets/` native PRXs (staged locally, gitignored; the package
  syncs them to `/data/tessel/natives/`, the legacy directory and the
  GLFW directories on first launch or version change). **1.10
  release staged hashes (historical hardware-confirmed; these are the PRXs
  deployed on the console and bundled in the 1.10 package; Round 4/1.11 made no
  native PRX changes and the 1.12 release keeps all of these binaries
  byte-identical except the rebuilt shared `libopenal.so` listed under Round 5
  below):**
  - `assets/libSDL3.so` = `bec8ff9c06c288a8a610c90c45d2872f0b217ee991aae785cb66edfe9702323a`
  - `assets/libvulkan.so.1` = `3400c9445d874dcf4102c9e55b23c8fb5d9f98e8fa10d9e6819b78f977626682`
  - `assets/liblwjgl.so` = `ebbf8e247b71ed0d7dbcd9bcc54d776c2fd3549ad682ff0593b5e5cebc7f1900`
  - `assets/libopenal.so` = `e81a622e05c433991b721df270dc67107790d2ccc4ccafb05dda1d78ab1cd0cf` (historical 1.10/1.11; replaced in the 1.12 release by the rebuilt high-priority mixer below)
  - `assets/libGL.so.1` = `d5f4e59dc37f35ebd395a4842d6d87abbbf2f403cd899c5ddff471b69e53a00b`
  - `assets/libjnidispatch.so` = `27fd67ebdf31a3592d92736d30974578adc0e1bd79b78d40181994b97e65ce14`
  - `assets/libshaderc.so` = `1a3c40584e0c2012ade989d5ade85145574aeea36a854bdc05ab6d63d9ec3b9e`
  - legacy: `liblwjgl322.so` = `925bba84b2f43a8c54bcf60b38000293705f2907448e244289e680681425fe1f`,
    `libglfw322.so` = `cabcafa100c0f3f51a11ee98fbc1a046c5bb875029f11d9a9480d2da75eef008`,
    `liblwjgl_opengl322.so` = `aaab2a1f725df16ae83cf8e5af09062cf234bcc370ed5e57020841e44052eda3`,
    `liblwjgl_stb322.so` = `826173606092e1260b1365f91b5d53a33000694432f4727a00b5544530043bb1`,
    `liblwjgl_tinyfd322.so` = `47c9a9a0a5ef0a4cd6d35c90828db9987ba57f0b039ec96fa6fde44c3a9fb1bb`
  - unchanged in 1.12 (same staged files/hashes as 1.10/1.11):
    `assets/liblwjgl_opengl.so` = `81c08dcfa2ae668a76ef8a1f8a5b569597c4e98be0067582c84c607640025f13`,
    `assets/liblwjgl_stb.so` = `318a9103221b065acdc4c175fbf109033da57c1c9739aecef37b00db056e1428`,
    `assets/liblwjgl_vma.so` = `acf76acf8305db40f5f2ad049ef15c030f800189211692d6a8af011a4cb19998`,
    `assets/libfreetype.so` = `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061`,
    `assets/libspirv-cross.so` = `390d2321ca5eceeb28a0bf96fa7920c0fd7f70deb544656b33bb3bc2b73c3329`;
    the legacy 3.2.2 set and all other 1.10/1.11 assets above are unchanged
  - `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` = `583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`
  - `/data/tessel/jvm_extra.txt` contains `--patch-module=jdk.net=/data/tessel/jdkpatch`

## Host-testable seams (from old HANDOFF Key technical facts)

- Round-3 host-testable seams: `src/fabric_codec.{cpp,h}` (Fabric
  profile/loader/Maven/sidecar parsing + official-host validation),
  `src/profile_jvm.h` (per-profile RAM/JVM-arg validation),
  `src/profiles.{cpp,h}` (Fabric fields, RAM/JVM persistence, rename/delete/
  tombstones, game-dir moves), `src/screenshots.{cpp,h}` (list/path/dims/fit),
  `src/mc_install.{cpp,h}` (full SHA-1 verification/background worker/marker
  epoch), `native/src/tessel_diag.h` (launcher-parity parser),
  `native/src/openal_fake.c` (`OPENAL_HOST_TEST` 3D/API self-check),
  `tests/musl_libc_abi.py` (toolchain `__libc`/`__lock` ABI), and
  `tools/check_version.py` (version consistency). `make test` compiles/runs
  these plus `tests/fabric_codec_test.cpp`, `tests/screenshots_test.cpp`,
  `tests/profiles_test.cpp`, `tests/install_marker_test.cpp`,
  `tests/native_diag_test.cpp`, `tests/http_policy_test.cpp`,
  `tests/mc_launch_test.cpp`, `tests/musl_libc_abi.py`,
  `tests/version_check_test.py` and `tools/check_version.py`, plus the
  existing suite.
