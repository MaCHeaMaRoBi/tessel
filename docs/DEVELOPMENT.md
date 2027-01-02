# Tessel — development notes & release history

This document preserves the detailed engineering notes that used to live in the main README. For the current hardware/test state see [`../HANDOFF.md`](../HANDOFF.md); for the native PRX stack see [`../native/README.md`](../native/README.md).

## Release history

### Round 22 (1.29 test package, unreleased)

- **Per-profile Native controller (mods):** Experimental setting, Off by default, shown only for exact `1.21.11` profiles (`native_controller=<profile>|off|on`, Off omitted; reset when a profile changes version). The profile page warns that a controller mod (first target: Legacy4J on Fabric) is required or the pad won't work in game; Touchpad still opens the PS4 keyboard. `prepare_launch()` writes `TESSEL_NATIVE_PAD=1` or `=0` fresh into `/data/tessel/launch_env.cfg` on every launch (removing a stale file on write failure) so the setting never carries over between launches or profiles.
- **Native shims:** `native/src/pad_state.h` defines the raw pad snapshot shared across PRXs. `libSDL3.so` gains default-visible `tessel_sdl_pad_state()` and, when `TESSEL_NATIVE_PAD=1`, skips all synthetic pad→mouse/keyboard output while preserving Touchpad→PS4 IME and neutral input while the IME owns the pad. `libglfw340.so` (1.21.11's GLFW 3.3.3 set) implements GLFW joystick/gamepad 0 from that snapshot (`PS4 Controller`, standard 15-button/6-axis layout, raw sticks/triggers), returns no joystick when off, and accepts gamepad mappings. The final 1.29 `libSDL3.so` rebuild adds controller button remapping (`3b63e538...`, old `178ac288...` -> `3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899`); `libglfw340.so` is unchanged since the final fullscreen fix (`7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f`). `assets/jre-runtime.bundle` was also rebuilt (`eeac80d5...` -> `63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`, 292 entries) for the LAN multicast patch. Old/new hashes are recorded in `HANDOFF.md` and `native/README.md`. This is host-tested only so far; PS4 confirmation is pending.
- **Controller button remapping (1.29):** **Settings → Controls → Button remapping** opens a new `P_CONTROLS_BINDINGS` page with separate **Menus** (`15` actions) and **In-game** (`16` actions) profiles selected by the first row. `src/controls.{h,cpp}` adds button/action name tables, exact default bindings (unchanged from the fixed layout, honoring `swap_triggers`/`swap_face` only at default resolution), explicit-only override storage (`menu_*`/`game_*` keys in `/data/tessel/controls.cfg`, missing keys keep defaults so old configs are unchanged), protected essential actions (`Click`, `Back`, `Keyboard`, `Right click`; `Pause`, `Attack`, `Use`), conflict checks/warnings, invalid-value sanitization and `Reset to default`. Non-protected duplicates are allowed with a warning and resolve deterministically first-listed-wins (protected actions are listed first); protected actions cannot share buttons and remain reachable, and hand-edited protected conflicts are repaired on load to protected defaults. `native/src/sdl3_shim.c` mirrors the same tables/defaults/protection in the pad pump; mode transitions (`SDL_SetWindowRelativeMouseMode`) release keys/buttons and set `g_pad_mode_reset` so the next pump seeds all action trackers to the new profile state (held physical buttons neither fire fresh presses nor leave synthetic keys/buttons latched); IME ownership still calls `reset_pad_edges()` and releases everything. Native controller (`TESSEL_NATIVE_PAD=1`) returns before any remap lookup, and launcher pad navigation is unchanged. `settings_backup.cpp` encodes/decodes validated `controls.bind.*` overrides. Tests: `tests/controls_test.cpp` (exact defaults, swap semantics, protected reachability/sanitization, legacy/default config save/load, conflict text), `tests/settings_backup_test.cpp` (binding backup roundtrip/validation) and `tests/round22_controls_lan_source_test.py`.
- **LAN discovery and fresh offline identity (1.29):** `java/java/net/MulticastSocket.java` (modified from OpenJDK 25 `java.net.MulticastSocket`; OpenJDK GPLv2+CE with Classpath Exception, SHA-256 `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`) is compiled into `jdkpatch/base/java/net/MulticastSocket.class` (SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`) and loaded by the existing `--patch-module=java.base=/data/tessel/jdkpatch/base` flag; no new launch flag or `preferIPv4Stack` override is added. It resolves a concrete IPv4-capable `NetworkInterface` (with wildcard fallback) and delegates join/leave with that explicit interface, avoiding Orbis `sun.nio.ch.Net.getInterface4`/`IP_MULTICAST_IF` `ENOPROTOOPT` failures in `DatagramSocketAdaptor.defaultNetworkInterface()` during Minecraft LAN discovery. No account, session or signature checks are changed. `runtime_sync.cpp` and `tools/make_runtime_bundle.py` add the new class to the critical bundle entries; `assets/jre-runtime.bundle` rebuilt with 292 entries (`63f05b90...`). `src/auth.cpp` now generates a fresh optional offline profile identity only when `/data/tessel/profiles/default_offline.json` does not exist: unique `Player_<random>` name (16 chars, unbiased alphabet) and RFC 4122 v4 UUID from `/dev/urandom` with clock/pid/address splitmix fallback; existing profile files, stored UUIDs and worlds are never rewritten, rename preserves the stored UUID (generating one only if absent), and writes fsync before atomic rename. `native/src/profiles/default_offline.json` updated to a sample non-fixed identity. **Known limitation (STOP):** online-mode servers still reject offline identities; no account/session/signature checks were patched and no mods were added. Tests: `tests/multicast_patch_test.py` (source contract plus host JDK 25 compile/join/leave probe), `tests/offline_profile_test.cpp`, `tests/runtime_sync_test.cpp`, `tests/runtime_bundle_tool_test.py`, `tests/round22_controls_lan_source_test.py` (source/hash/legal/no-forbidden-patch contracts).
- **Legacy4J save-cache fix (`saveCache: false`):** Legacy4J 1.21.11-1.9.1 defaults `saveCache` to true, redirecting Minecraft to `<gameDir>/current-world` and using Apache Commons IO 2.20.0 `FileUtils.copyDirectory` to copy worlds to/from `saves/`. That copy calls `BasicFileAttributeView.setTimes` then `File.setLastModified`; both fail on the Orbis runtime because OpenOrbis libc's `utimensat`/`futimesat` are `ENOSYS` stubs (`IOException: Cannot set the file time.`), so existing world loads abort and new worlds remain only in `current-world`. Before each launch, `prepare_launch()` calls `legacy4j_disable_save_cache()` (`src/legacy4j_compat.*`): when a Legacy4J `.jar` is present in `<gameDir>/mods`, it parses `config/legacy/client_options.json`, sets only `saveCache` to `false` (preserving every other setting), and creates a minimal `{"saveCache": false}` config on first launch when the file does not exist. Config writes are atomic with profile `0666` file / `0777` dir permissions and never touch `saves/` or `current-world/`. Verified in Legacy4J's classes: `LegacySaveCache.getLevelStorageSource()` returns the normal `saves/` source when `saveCache` is false; `CreationList` creates/imports via that source; `SaveRenderableList`/`LoadSaveScreen` skip the `current-world` copies; and `ClientMinecraftServerMixin`'s `saveLevel` only runs when `isCurrentWorldSource()` is true, so saves go straight to `saves/`. The Home/Play screen also performs a read-only scan of the active profile's `current-world/` and shows a warning with the world name and full location when a complete world (a direct real folder containing a regular `level.dat`) is left there; it never moves or deletes anything. Added host tests in `tests/legacy4j_compat_test.cpp` and source checks in `tests/legacy4j_savecache_source_test.py`.
- **Legacy4J fullscreen fix:** Legacy4J's `OptionsMixin` sets vanilla `overrideWidth=720` / `overrideHeight=408` when those options are 0, so Minecraft's fullscreen `glfwCreateWindow(..., monitor, ...)` requested 720x408. Real GLFW uses the monitor video mode for fullscreen, but the PS4 GLFW shim forwarded the requested size to SDL while EGL scan-out stayed 1920x1080, leaving a 720x408 bottom-left image. `prepare_launch()` now writes a separate `TESSEL_LEGACY4J_FULLSCREEN=1|0` flag on every launch based on `legacy4j_installed(game_dir)`, independent of the Native controller setting/version; profiles without Legacy4J receive `0` and behave as before. `libglfw340.so` reads that flag in `legacy4j_fullscreen_fix_enabled()`; when set, `glfwCreateWindow` and `glfwSetWindowMonitor` select the monitor video mode via `tessel_fullscreen_window_size()` (`native/src/display_modes.h`), resize the SDL window, and invoke the size callback. `libglfw340.so` was rebuilt (`234a48c4...` -> `2a3027af...` -> `7e12dca4...`); host test in `tests/display_modes_test.cpp`, source checks in `tests/legacy4j_fullscreen_source_test.py` and `tests/native_controller_source_test.py`.

- **Crash report cleanup (issue #25):** `crash_report.cpp` now skips Minecraft's handled startup block `Error while loading the narrator` followed by `com.mojang.text2speech.Narrator$InitializeException` (for example `Unsupported platform FreeBSD` on Orbis) when extracting `latest.log` and when checking crash evidence. The benign block no longer sets `has_crash_evidence`, no longer triggers the crash page after a non-clean exit, and is omitted from the latest-log view/summary, while real exceptions after it are still detected and shown. Host coverage in `tests/crash_report_test.cpp` uses the exact 26.4.1 FreeBSD narrator fixture.
- **Sharp anti-aliased icons and controller rings (launcher):** Lucide icons are now rasterized directly from the pinned SVGs (`tools/gen_lucide_icons.py` + `rsvg-convert`) into 8-bit anti-aliased alpha masks at exact launcher sizes: 28 px for menu/list icons, 26 px for `log-in`, 48 px for `user-round`. `use_nearest`/runtime scaling is gone: even whole-pixel stroke widths are applied before rasterization (2 px at 26/28 px, 4 px at 48 px), `lucide_bitmap(id, sz)` is an exact-size lookup, and `tessel_draw_alpha_mask()` / host `Scene2D::DrawAlphaMask()` alpha-blend each pixel exactly like text into the active frame buffer. Controller button circles (`glyph_cross`, `glyph_circle`, `glyph_dpad`) use the shared analytic `stroke_circle()` mask, preserving their existing radii, thickness and symbol design. The profile page's Native controller warning is now shown only when row `item == 16` is selected (`tests/ui_icons_aa_test.py`, `tests/round18_icons_test.py`).
- **Smooth circles, pills/rounded corners and crisp header (launcher):** all filled and stroked circles (`fill_circle`, `stroke_circle`; profile color dots, status/footer dots, avatars, controller rings) now use analytic `circle_coverage()` masks blended through `draw_alpha_mask()` like text instead of integer `isqrt_i` spans. The decorative backdrop arcs (`draw_arc`) now sample each pixel column at 4 subpixel x positions and accumulate vertical coverage for anti-aliased band/rim edges, keeping fast opaque `rect()` fills for fully covered interior rows (no `isqrt_i` left). Rounded rectangles, pills, progress bars, outlines and gradient fills (`round_rect`, `round_rect_vgrad`, `stroke_round_rect`, `panel`) use `round_rect_coverage()` signed-distance coverage with anti-aliased corner masks (`draw_round_corner_mask` / `draw_round_stroke_corner_mask`) and row masks for gradients; old `corner_inset()` stair-step spans are gone. Colors, sizes and layout are unchanged. The header wordmark/subtitle smudge was not fake bold, scaling or uneven letter spacing: the static backdrop was painted once, `draw_dynamic()` never reset the backdrop behind the left header text, and `tessel_draw_text_blended()` re-blended the glyph edges over the previous frame every frame, compounding coverage into a fake-bold look. `draw_dynamic()` now repaints that header backdrop slice each frame, and `repaint_panel_corners()` refreshes the anti-aliased corner squares of the header pill, right panel shell and footer drawn directly over the static backdrop; repeated frames are byte-identical in the host render (1 vs 12 dynamic frames) and the two-tone Mist/Lime wordmark is unchanged. Source checks in `tests/ui_aa_shapes_test.py` and updated `tests/ui_icons_aa_test.py`.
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
  **Memory (RAM)** (preset cycle 512–1536 MB, default 768 MB), edits validated
  **Extra JVM options** through the PS4 keyboard (short whitespace-separated
  token list; heap/classpath/library/OS/module-reserved flags rejected), shows
  **Screenshots**, renames the profile, or deletes it with confirmation. Settings
  persist in `/data/tessel/launch_profiles.cfg` (`ram=<name>|<mb>`,
  `jvm_args=<name>|<args>`). The per-profile **Online skins (needs internet)**
  setting is Off by default and persisted as `online_skins=<name>|<off|on>`
  (Off omitted); it is shown only for exact checked versions `1.21.11` and
  `26.4.1`. When enabled for an offline launch, `main.cpp` runs an AsyncJob
  probe (`src/online_skins.{cpp,h}`) against the exact official Services
  endpoints (`api.minecraftservices.com/publickeys` for 1.21.11,
  `discovery.minecraftservices.com/minecraft/client` for 26.4.1) using
  unauthenticated `http_services_probe_get` (5 s per-operation timeout, strict
  probe allowlist in `http_policy.cpp`, no auth headers/tokens). Reachable
  omits `--offlineDeveloperMode` via `mc_launch_spec(..., online_skins=1)`;
  unreachable/cancelled/failed keeps the flag and shows a loading-screen
  notice. Setting Off/other versions pass `online_skins=0` and keep 1.27
  arguments byte-identical. Online skins changes only the Services public-key
  loading needed for skins; vanilla account/session checks are unchanged. A PC
  guest on an offline account must join the PS4 world from the discovered
  **LAN** world entry, not **Add Server**/a saved direct-IP entry (direct joins
  require a signed-in PC account); the profile page shows this warning when
  the Online skins row is selected. Renaming moves the profile's game folder safely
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
  crash filename/previous `hs_err` snapshot/error plus a normal-JVM-exit flag,
  no secrets) survives the fresh-process relaunch; the shutdown hook and normal
  `run_jvm` return record the normal JVM exit, and the launcher snapshots
  `/data/tessel/hs_err_*.log` before launch. The report opens automatically
  after a launch/startup failure, a new crash report or `hs_err` file from that
  launch, or crash evidence after a non-clean exit. It does not auto-open after
  a clean exit: a timestamped `Stopping!` line, normal JVM exit, and no new
  crash report or `hs_err` snapshot change. Handled error blocks are not
  individually filtered; new crash reports still open even if `Stopping!` is
  logged afterward. The log remains viewable from **Settings → Crash report**.
  Source files are read only from `<game_dir>/logs` and
  `<game_dir>/crash-reports` (plus `hs_err_*.log` in `/data/tessel`) with
  symlink/name validation.
- **Modrinth conflict handling**: Browse Modrinth preflights every planned
  file before downloading. An existing unmanaged file whose SHA-512/SHA-1/size
  matches the planned file is adopted into `.tessel-modrinth.json` with
  `user_file: true` and counted as already installed (no download); removal
  forgets that entry without unlinking the user's file. For a required
  dependency without an exact `version_id`, if a Tessel-installed manifest
  version of that project is already present, fetches its version metadata and
  verifies it is compatible with the profile's Minecraft version and Fabric:
  compatible versions are kept with a short note and the install continues.
  If a newer/required version is needed, the worker stops in
  `MODRINTH_PHASE_CONFIRM_REPLACE` naming the old/new files; the UI asks with
  Cross to confirm (`modrinth_confirm_replace_begin`) or Circle to cancel.
  Confirmed replacements only touch Tessel-installed files (`user_file=false`),
  with same-path backup/rollback safety and old-file cleanup after the manifest
  saves. Conflicting `user_file` or unmanaged files are always refused with
  the filename named and never overwritten, duplicated or deleted;
  `tests/modrinth_install_test.cpp` reproduces the Sodium/Biomes O' Plenty
  Fabric API dependency case, an older compatible Fabric API being kept, and
  the ask-before-replace/user-added refusal paths.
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
  `1.20.4` (LWJGL 3.3.2) and `26.3-snapshot-1` (LWJGL 3.4.1 + GLFW, Experimental 3.4.1 set)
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
  and other unknown or ambiguous GLFW families; `26.3-snapshot-1`..`3` are
  Experimental on the GLFW 3.4.1 set). The
  reasons are no compatible PS4 native set/shim for those LWJGL ABIs and/or
  unverified/ambiguous windowing metadata; the launcher shows a
  `Minecraft <version> is not supported yet (<reason>)` message instead of
  falling back to the modern set. `src/mc_download.cpp` refuses before
  downloading `client.jar` (version JSON may still be cached);
  `src/main.cpp` refuses on Play (online/offline), auto-install, Fabric install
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
- **PS4-testing crash-viewer and audio fixes**: `src/crash_report.cpp`
  originally skipped known handled timestamped multiline warning blocks (JNA/
  OSHI hardware info, offline auth 401, Realms connection failures, FreeBSD
  narrator, LWJGL version warnings) to avoid false pages after normal exits;
  in 1.28 that per-error filtering was replaced by the clean-exit gate
  (`Stopping!` + normal JVM exit + no new crash report/`hs_err`), covered in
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

### Round 6 (1.13 release, hardware-confirmed; historical)

Round 6 was the **1.13 test package** on branch `round6`, merged into `main`,
hardware-confirmed on PS4 and released as **v1.13** (package SHA-256
`7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`). It is
covered by `make test` and `make check-version` and rebuilds `libSDL3.so` plus
the GLFW shim PRXs (`libglfw322.so`/`libglfw340.so`) for menu text-field IME
opening; all other 1.12 staged native PRXs/assets and the runtime bundle were
reused unchanged. **v1.13** remains the latest released/hardware-confirmed
package (Round 7 is the 1.14 test package below).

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
- **26.1/26.2 audit (Round 6 decision: not supported yet)**: `26.1`/`26.2`
  require the LWJGL `3.4.1` **GLFW** stack, including mandatory GLFW 3.4.1
  IME/preedit ABI and `GLFWVulkan` wrappers that were not implemented in 1.13;
  this was not a cheap remap and was deferred to staged future work. `26.1`
  also carries FFM/unsafe compatibility risk on the Orbis OpenJDK runtime.
  They were **Not supported yet** in 1.13. (Round 7 below implements the
  guarded 3.4.1 shim/native set and makes `26.1`/`26.2` Experimental pending
  PS4 hardware confirmation.) `26.3` snapshots that add
  `lwjgl-tinyfd`/`lwjgl-spng` modules were flagged as native-set gaps (no
  staged modules for them); do not treat all modern snapshots as ready or as
  confirmed — they classify as Experimental (modern SDL family) and may not
  work until those modules are staged. `26.4.1`/`26.3` stay the confirmed
  modern SDL3 set.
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
  `simulationDistance:5`, `maxFps:60`, fast clouds/filtering, plan-aware graphics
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

### Round 7 (1.14 test package on `round7`, pending PS4 hardware confirmation)

Round 7 is the **1.14 test package** on branch `round7` (not merged, pushed,
tagged or released; pending PS4 hardware confirmation). It adds **Experimental**
support for `26.1` (GLFW 3.4.1 + OpenGL) and `26.2` (GLFW 3.4.1 + GLFWVulkan)
using a new 3.4.1 native set, while keeping `MC_CONFIRMED_VERSIONS` unchanged
and existing confirmed assets/behavior untouched. Stage A and Stage B are
separate commits so either can be dropped.

- **Stage A (`1536c4a`) — GLFW 3.4.1 shim ABI + 26.1 native set**:
  `native/src/glfw_shim.c` gains an opt-in `TESSEL_GLFW_341` guard (implies
  `TESSEL_GLFW_EXTENDED`; `libglfw322.so`/`libglfw340.so` builds unchanged).
  It reports version 3.4.1 and adds the seven mandatory LWJGL 3.4.1
  IME/preedit symbols (`glfwSetPreeditCallback`, `glfwSetIMEStatusCallback`,
  `glfwSetPreeditCandidateCallback`, `glfwGetPreeditCursorRectangle`,
  `glfwSetPreeditCursorRectangle`, `glfwResetPreeditText`,
  `glfwGetPreeditCandidate`), `GLFW_IME = 0x33007`,
  `GLFW_MANAGE_PREEDIT_CANDIDATE = 0x50004`, per-window `GLFW_IME` state and
  preedit rectangle storage. `src/mc_version.{h,cpp}` adds
  `MC_NATIVE_GLFW_341` (`glfw-3.4.1` / `GLFW 3.4.1` /
  `/data/tessel/natives-lwjgl/3.4.1`) and classifies exact LWJGL `3.4.1` +
  `lwjgl-glfw` without `lwjgl-vulkan` as 26.1 (26.2 stayed unsupported in this
  commit). `src/natives_sync.{h,cpp}` adds the optional `GLFW_341_FILES` set
  (probes `liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so`;
  maps `libglfw341.so`, existing `liblwjgl_tinyfd33.so`, `libfreetype.so`,
  `libGL.so.1`, `libopenal.so`, `libjnidispatch.so`) and raises the fixed
  per-set working-array capacity to 16. `mc_options_apply_perf` gains an
  optional `version_id` argument and selects OpenGL for 26.1.
- **Stage B (`dfe088e`) — GLFWVulkan wrappers + 26.2 gating**:
  `native/src/glfw_shim.c` implements the six LWJGL `GLFWVulkan` entry points
  behind `TESSEL_GLFW_341` (`glfwVulkanSupported`,
  `glfwGetRequiredInstanceExtensions`, `glfwGetInstanceProcAddress`,
  `glfwGetPhysicalDevicePresentationSupport`, `glfwCreateWindowSurface`,
  `glfwInitVulkanLoader`) using the existing SDL3 Vulkan bridge over the
  already-loaded `libvulkan.so.1` / RADV Orbis and
  `VK_KHR_surface`+`VK_EXT_headless_surface` WSI; the confirmed 26.4.1 Vulkan
  path is untouched. `src/mc_version.cpp` accepts the 26.2 family (by version
  JSON `id`) with `lwjgl-vulkan` on the same `MC_NATIVE_GLFW_341` plan, and
  classifies `26.3-snapshot-1`..3 on the same 3.4.1 GLFWVulkan set and continues
  to refuse unidentified Vulkan metadata.
  Manifest estimates map 26.2 release/patch/snapshots/pre-releases to
  `glfw-3.4.1`. `src/natives_sync.cpp` maps the existing confirmed
  `libvulkan.so.1`, `liblwjgl_vma.so`, `libshaderc.so` and
  `libspirv-cross.so` into the 3.4.1 set (shared/non-probe; no VMA rebuild —
  the existing 3.4.3/VMA 3.4.0 PRX is ABI-compatible with 26.2's VMA usage).
  `mc_options_apply_perf` selects Vulkan for 26.2 and OpenGL for 26.1.
- **26.2 Vulkan launch argument (`fff0bd5`)**: 26.2's
  `OptionsForceDefaultGraphicsApiFix` resets `preferredGraphicsBackend` to
  `"default"` when `options.txt` lacks a `version` line (a fresh launcher-made
  file has none), and its safe-startup fallback can downgrade after unclean
  exits; `PreferredGraphicsApi.DEFAULT` tries OpenGL first. `mc_launch_spec`
  now adds `--graphicsBackend vulkan` for 26.2-family IDs (Main's existing
  override argument; 26.1/confirmed versions unchanged), with host-test
  coverage. First test showed OpenGL in F3; this forces Vulkan.
- **Java 25 compatibility (`bb53a19`)**: `src/mc_launch.cpp` now passes
  `--sun-misc-unsafe-memory-access=allow` (present in Mojang 26.1/26.2 JVM
  args; Orbis OpenJDK 25.0.4 has FFM and `sun.misc.Unsafe`; warning-only on
  JDK 25) and `src/profile_jvm.h` reserves the prefix. The missing
  `logging.client.argument` (`-Dlog4j.configurationFile`) parity is
  non-blocking because Mojang's logging jar embeds a default config; left alone.
- **New native PRXs (staged flat, existing assets untouched)**:
  `assets/liblwjgl341.so` (`327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26`),
  `assets/liblwjgl_opengl341.so` (`5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e`),
  `assets/liblwjgl_stb341.so` (`a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa`)
  built from official LWJGL tag 3.4.1 (`.work/lwjgl341/build.sh`,
  `BUILD_NOTES.md`), `assets/libglfw341.so`
  (`1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd`) built
  from `glfw_shim.c` with `-DTESSEL_GLFW_341`, and
  `assets/libopenal341.so`
  (`da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`) built
  from `openal_fake.c` for the 3.4.1 ALC/AL capability surface (mapped only to
  the 3.4.1 set; shared `libopenal.so` untouched). `Makefile` `NATIVE_NAMES`
  adds the five assets; all existing `assets/` PRXs remain byte-identical.
- **OpenAL 3.4.1 capability entry points (`966b096` + `79ff5d2`)**: the first
  PS4 26.1 test reached `SoundEngine` then crashed with a null pointer in
  `SOFTSystemEvents.alcEventIsSupportedSOFT` because LWJGL 3.4.1 expects ALC
  event/reopen functions and several optional AL extension symbols not in the
  older `openal_fake.c`; the follow-up test still crashed because LWJGL only
  fills those extension pointers when `ALC_SOFT_system_events` is advertised.
  `native/src/openal_fake.c` adds `alcEventIsSupportedSOFT` (returns
  `ALC_EVENT_NOT_SUPPORTED_SOFT` so Minecraft uses polling),
  `alcEventControlSOFT`, `alcEventCallbackSOFT`, `alcReopenDeviceSOFT` and the
  missing optional AL stubs, advertises `ALC_SOFT_system_events` alongside
  `ALC_SOFT_HRTF`, and has host-test coverage. It is staged as a new
  `assets/libopenal341.so` (`da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`)
  mapped only into the 3.4.1 set as `libopenal.so`; the existing shared
  `assets/libopenal.so` and all confirmed sets remain unchanged.
- **Tests/version**: `tests/native_glfw341_test.py` checks the guarded
  ABI/GLFWVulkan source wiring; `tests/mc_version_test.cpp`,
  `tests/version_sweep_test.cpp`, `tests/natives_sync_test.cpp`,
  `tests/mc_launch_test.cpp`, `tests/whats_new_test.cpp` and
  `tests/version_check_test.py` are extended. Version bumped to **1.14** across
  Makefile/fallbacks/test expectation/docs and What's new notes updated. PS4
  package rebuilt/uploaded at same version 1.14 (49 files); hardware
  confirmation is pending. Recommended checks: 26.1 OpenGL + menu IME, 26.2
  Vulkan backend/logs/no duplicate RADV arena, refusal boundaries
  (unknown), confirmed-version regressions and exact
  native-directory sync after install.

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
  menu text-field IME trigger) are covered by `make test` and `make check-version`,
  hardware-confirmed on PS4 and released as **v1.13** (SHA-256
  `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`).
- Round-7 changes above (Experimental GLFW 3.4.1 / 26.1 OpenGL + 26.2
  GLFWVulkan support, new 3.4.1 native set/PRXs, Java 25 Unsafe flag) are
  covered by `make test` and `make check-version` in the **1.14** test package
  on `round7` and are **pending PS4 hardware confirmation** (not released).
  `26.1`/`26.2` are Experimental, not Confirmed; existing confirmed PRXs are
  unchanged.
- Minecraft Java has no native gamepad input API. The SDL shim reads the PS4 pad
  and translates it to SDL mouse/keyboard events; the controls are controller-like
  but are not exposed to Minecraft as a native gamepad.
- If relaunch is rejected, Tessel falls back to clean `"exit"` and finally
  `_exit(0)` rather than idling indefinitely.
- Online Play requires a Mojang-approved Entra client ID (see sign-in setup below).
- Supported versions (matching `src/mc_version.cpp`):
  - **Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** 26.4.1, 26.3, 1.16.5, 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11, 24w03a, 1.20.5, 1.18.2, 1.19.4, 1.14 Pre-Release 3, 1.14.3-pre1, 26.1-snapshot-7
  - **Confirmed family mappings:** 26.4.1/26.3 (modern LWJGL 3.4.x with `lwjgl-sdl`,
    `/data/tessel/natives/`), 1.16.5/1.18.2 (legacy exact LWJGL 3.2.2 at
    `/data/tessel/natives-lwjgl/3.2.2/`), and the GLFW-based **1.13.2**
    (LWJGL `3.1.6` → `/data/tessel/natives-lwjgl/3.1.6/`), **1.14.2**
    (LWJGL `3.2.1` → `/data/tessel/natives-lwjgl/3.2.1/`), **1.20.1**
    (LWJGL `3.3.1` → `/data/tessel/natives-lwjgl/3.3.1/`), **1.20.4**
    (LWJGL `3.3.2` → `/data/tessel/natives-lwjgl/3.3.2/`) and **1.21.11**
    (LWJGL `3.3.3` → `/data/tessel/natives-lwjgl/3.3.3/`) families. The
    confirmed GLFW families use OpenGL (`preferredGraphicsBackend:"opengl"`).
    Only the fifteen IDs on the authoritative list show **Confirmed**.
  - **Experimental (mapped but not hardware-confirmed):** other IDs that map to
    a supported native family (for example 1.13/1.13.1, 1.14 Pre-Release
    families, 1.14.4/1.15–1.18.2 legacy 3.2.2, 1.19–1.20.2, 1.20.5–1.21.11,
    and matching snapshots such as `24w14potato`, `25w*` except `25w43a`,
    `26.3-snapshot-4+`). In the 1.14 test package, **`26.1`** (OpenGL) and
    **`26.2`** (Vulkan) plus `26.1-snapshot-8+`/`26w14a` and matching 26.2
    snapshots/pre-releases also map to the experimental GLFW 3.4.1 set
    (`/data/tessel/natives-lwjgl/3.4.1/`) and remain Experimental pending PS4
    confirmation. Experimental versions show **Experimental**, launch with an
    `Experimental: Minecraft <id> is not hardware-confirmed on PS4.` warning
    when their native set is present, and are not claimed as confirmed.
    Caveat: `26.3` snapshots requiring the unstaged `lwjgl-tinyfd`/`lwjgl-spng`
    modules are known native-set gaps — treat them as experimental/unsupported
    and do not rely on them without staged modules.
  - **Not supported yet:** LWJGL 2 clients (1.12.2 and earlier, including
    alpha/beta/early legacy metadata), old LWJGL 3.1.2 snapshots, the LWJGL
    `3.3.6` outlier (`25w43a`), and other unknown/ambiguous families;
    `26.3-snapshot-1`..`3` are Experimental on the GLFW 3.4.1 set. The launcher shows
    `Minecraft <version> is not supported yet (...)` and does not launch,
    install `client.jar`, open a crash report or count a play.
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

## Architecture & source map

### Launcher and Java/runtime glue (`src/`)

- `src/main.cpp` — launcher main loop, input, Play (online/offline), async job polling,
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
  library selection), JVM/game args (including the checked-version opt-in to
  omit `--offlineDeveloperMode` for Online skins), plan-aware PS4 performance
  `options.txt` profile (fast clouds/filtering; Vulkan for modern/legacy,
  OpenGL for GLFW)
- `src/online_skins.{cpp,h}` — background unauthenticated Mojang Services
  reachability probe for the per-profile Online skins setting (checked
  versions only; exact probe URLs; 5 s timeouts; AsyncJob/cancel/stop;
  host-testable)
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
  backup encode/decode (including profile colors as `profile.color=` and
  Online skins as `profile.online_skins=`), atomic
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
- `src/controls.cpp`, `src/controls.h` — persisted controller mapping settings and per-profile Menus/In-game button remapping tables, defaults, protected actions, conflict rules and sanitization (`/data/tessel/controls.cfg`)
- `java/java/net/MulticastSocket.java` — OpenJDK-derived GPLv2+CE `java.base` patch source (modified from OpenJDK 25 `java.net.MulticastSocket`, compiled to `jdkpatch/base/java/net/MulticastSocket.class`) resolving a concrete IPv4 multicast interface for Orbis LAN discovery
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
  `update_checker_test.cpp`, `online_skins_test.cpp`, `world_level_test.cpp`, `worlds_test.cpp`,
  `world_manager_test.cpp`, `fs_util_test.cpp`, `native_diag_test.cpp`,
  `loading_screen_test.cpp`, `relaunch_test.cpp`, `text_render_utf8_test.cpp`,
  `runtime_bundle_tool_test.py`, `multicast_patch_test.py`,
  `round22_controls_lan_source_test.py`, `exit_hook_class_test.py`,
  `native_ime_trigger_test.py`, `musl_libc_abi.py`,
  `round21_online_skins_source_test.py`, `version_check_test.py`, plus
  `openal_fake.c` with `OPENAL_HOST_TEST`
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
