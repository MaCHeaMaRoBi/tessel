# tessel handoff

Native PS4 (Orbis) launcher and runtime stack for Minecraft: Java Edition
(26.4.1), PS4 Slim FW 9.00, GoldHEN 2.4b18.14. Own C/C++/C shim code only; no
unlicensed code/binaries, no DRM or ownership bypasses, no kernel work; game
files only from Mojang official servers.

Project name is **Tessel** (`TESSEL`, `TESS00001`,
`IV0000-TESS00001_00-TESSEL0000000000`, data root `/data/tessel`,
`tessel_vk_cursor_state`), GPL-3.0-only. Public repository:
`https://github.com/MaCHeaMaRoBi/tessel`; the old `ps4mc` repo remains private
as remote `legacy`. See [`README.md`](README.md) for the user/build flow,
[`native/README.md`](native/README.md) for the native stack,
[`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) for detailed engineering notes and
source map, and [`docs/history/`](docs/history/README.md) for the round-by-round
diaries and historical release notes.

## Current state

`main` holds the latest release **v1.29** (hardware-tested on PS4: the exact
v1.29 package was confirmed working by the user; current launcher/package version is **1.29**). Round 22 is released from
`native-controller` (merged into `main`/tag `v1.29`, branch deleted):
per-profile Experimental **Native controller (mods)** for exact `1.21.11` only
(Legacy4J on Fabric, off by default; writes `TESSEL_NATIVE_PAD` fresh per
launch; Legacy4J fullscreen flag fix in `libglfw340.so`, `saveCache=false`
before every launch, read-only complete-world warning); per-profile
**controller button remapping** under Settings -> Controls (separate
Menus/In-game profiles, protected essentials, conflict warnings, Reset,
defaults unchanged); LAN discovery fix via an OpenJDK-derived GPLv2+CE
`java.base` `java.net.MulticastSocket` patch in rebuilt
`assets/jre-runtime.bundle`; fresh unique offline profile identity
(`Player_<random>` + v4 UUID, existing profiles/UUIDs/worlds preserved);
Online skins row warning for offline LAN guests; handled FreeBSD narrator
startup error ignored by crash detection (issue #25); pre-rasterized
anti-aliased Lucide icons, smooth controller-button rings, anti-aliased
circles/pills/rounded panels and background arcs, and a crisp re-rendered
header. `libSDL3.so` rebuilt for controller support/remapping
(`3b63e538...`); `libglfw340.so` unchanged since the fullscreen fix
(`7e12dca4...`); runtime bundle `63f05b90...` (292 entries). PS4 confirmed the
exact release package works.
`make test` and `make check-version` pass. The v1.29 release package was built
serially and uploaded to `/data/pkg/` with matching readback, SHA-256
`33eb27d245d8906e14d7c603397fb00669e25acc933500611a1a4b5619777c60`
(exact release copy `.work/release-v1.29/IV0000-TESS00001_00-TESSEL0000000000.pkg`,
test copy `.work/v1.29_test_package.pkg`, readback
`.work/v1.29_test_readback.pkg`; previous pre-arc-AA build `37fcd4f0...`
`.work/v1.29_test_package_before_arc_aa.pkg`, previous pre-issue-25 build
`835c4d00...` `.work/v1.29_test_package_before_issue25.pkg`, pre-hint build
`1d43f1ed...` `.work/v1.29_test_package_before_online_skins_lan_hint.pkg`,
pre-license-fix build `.work/v1.29_test_package_before_license_fix.pkg`,
pre-remap/LAN build `.work/v1.29_test_package_before_remap_lan.pkg`,
pre-shapes build `.work/v1.29_test_package_before_shapes_aa.pkg`, pre-icon
build `.work/v1.29_test_package_before_icons.pkg`, complete-world-warning
build `.work/v1.29_test_package_warning.pkg`, save-cache
`.work/v1.29_test_package_savecache.pkg`, fullscreen-fix
`.work/v1.29_test_package_fullscreenfix.pkg`, pre-windowfix
`.work/v1.29_test_package_first.pkg`). Attached to GitHub release `v1.29`.
Previous release **v1.28** (Round 21 on `main`/tag `v1.28`,
`online-skins` merged and deleted; launcher-only, no native PRX changes; SHA-256
`1a43eb7ae6eb85d11f77a149ef64103b68eea7786a7c07b1d3053bf0fd1c0406`; exact copy
preserved at `.work/release-v1.28/IV0000-TESS00001_00-TESSEL0000000000.pkg`
and `.work/v1.28_test_package.pkg`, readback `.work/v1.28_test_readback.pkg`,
uploaded to `/data/pkg/` with matching readback and attached to GitHub release
`v1.28`). 1.28 adds the per-profile **Online skins (needs internet)** setting
for offline play on **1.21.11** and **26.4.1** (off by default; needs
internet), stops the crash page opening after a normal exit, and improves
Modrinth dependency conflict handling.
Previous release **v1.27** (Round 20 on `main`/tag `v1.27`, `preflight-errors`
merged and deleted; launcher-only, no native PRX changes; SHA-256
`237f6dadafde251104db20552697770f355de39ea14ab49101d6cee40c6ab2a0`; exact copy
preserved at `.work/release-v1.27/IV0000-TESS00001_00-TESSEL0000000000.pkg` and
`.work/v1.27_test_package.pkg`, readback `.work/v1.27_test_readback.pkg`,
uploaded to `/data/pkg/` with matching readback and attached to GitHub release
`v1.27`) adds guided handling for user-fixable pre-launch errors: missing
saved account offers Play offline, offline-profile errors open Accounts,
invalid profiles open Profiles, incomplete Fabric opens Settings → Install
Fabric, and incomplete game/native files show repair guidance; these no longer
open crash reports or write launch-failure markers, and old preflight failure
markers are ignored on startup.
Previous release **v1.26** (Round 19 on `main`/tag `v1.26`, `perf-profiling`
merged and deleted; launcher-only, no native PRX changes; SHA-256
`6ea6a064c36b2338450eb8e9469ea4a4718ccb6cc63a01132a1b40934224a451`; exact copy
preserved at `.work/release-v1.26/IV0000-TESS00001_00-TESSEL0000000000.pkg`
and `.work/v1.26_release_package.pkg`, attached to GitHub release `v1.26`; not
uploaded to `/data/pkg/` because the console was offline during final release).
Round 19 adds 384 MB reserved code cache, 2× Tier 4 JIT thresholds, fast
graphics defaults (Clouds Fast / Biome Blend 0 / Anisotropic 2x), native-sync
fingerprint/size fast path, permission-migration stamp fix, and host/PS4
profiling tools. Hardware-tested scope for the 1.26 functional changes:
Fabric 26.4.1 with the Low profile preset (render 4 / simulation 3) and
1024 MB profile RAM — 60 FPS, p98 56 / p99.5 51, no heap full GCs after the
early code-cache pass, and launcher init→loop ~93 ms on the second launch
(first launch after update does a one-time stamp/verification refresh). If
something breaks, use **v1.24**. Previous release **v1.25** (Round 18 untested
GitHub release on `main`/tag `v1.25`, branch `round18` merged and deleted;
Lucide v1.97.0 icon refresh across launcher menus/lists; launcher-only, no
native PRX changes; SHA-256
`7a26c49d46a75461845bd835261e86ded4eda0afbcd3c4d5c41e3e69a1207921`;
exact copy `.work/release-v1.25/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to GitHub release `v1.25`, not uploaded to `/data/pkg/` and not tested
on a PS4). Previous tested release **v1.24** (Round 17; `round17`
fast-forward merged into `main`, tagged `v1.24`, released and deleted; SHA-256
`e49b5ddb4f84394d1295ec4a68cfba03608eafd1deb5db43557dced4229066aa`;
uploaded to `/data/pkg/` with matching FTP readback; exact tested copy
preserved at `.work/release-v1.24/IV0000-TESS00001_00-TESSEL0000000000.pkg` /
`.work/v1.24_test_package.pkg` and attached to the GitHub release). A fresh
rebuild extracted contents identical across all 51 extracted files and
`pkg_listentries` entries (plus `param.sfo`/`icon0.png`) and differs only in
outer PKG metadata hash.
Earlier releases **v1.23** (`v1.23` tag; SHA-256
`c5a18618ab961d41eee9252cb79e092ddfe840e3242ca785af41e780d56d83b1`;
`.work/release-v1.23/IV0000-TESS00001_00-TESSEL0000000000.pkg`), **v1.22**
(`v1.22` tag; SHA-256
`179f08bedcee24d03f918115b9ebcec44edbc2ca15409ca17584ac6f9d46e9cf`;
`.work/release-v1.22/IV0000-TESS00001_00-TESSEL0000000000.pkg`), **v1.21**
(`v1.21` tag; SHA-256
`4c109e321fd46d2a71a1dbb5bf4daa6d9213d225ba03f8ebf6abb3fed20c1a54`;
`.work/release-v1.21/IV0000-TESS00001_00-TESSEL0000000000.pkg`) and **v1.20**
(`v1.20` tag; SHA-256
`2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd`;
`.work/v1.20_test_shaders_more.pkg`) are also available for rollback.
Round 12 adds: an Accounts screen notice that Microsoft sign-in is currently
unavailable (sign-in code kept); Play uses offline when no account is saved; opt-in
Diagnostic logging of the JVM processor count and GC/JIT thread counts
(`Runtime.availableProcessors`, OS bean, `ParallelGCThreads`, `ConcGCThreads`,
`CICompilerCount`, `ActiveProcessorCount`; F3 `CPU: 1x` was traced to cosmetic
OSHI reporting while the Orbis JVM already sees 6 CPUs, so no
`-XX:ActiveProcessorCount` launch flag or per-profile CPU setting was added);
and optional USB keyboard/mouse input via public `libSceKeyboard`/
`libSceMouse` sysmodules (`Settings -> Controls -> Mouse and keyboard`, default
Off; `Mouse sensitivity` Low/Normal/High). USB input is merged per source with
the pad, direct typing works with a connected USB keyboard while Touchpad
still opens the default PS4 IME, unplugging releases held inputs, and the
Off/no-device path leaves pad/IME/cursor behavior unchanged. The software
cursor now scales with the scan-out height (`height / 1080`) so 720p renders
the same on-screen cursor size as 1080p (both Mesa `wsi_orbis` and the GL
fallback). The launcher header and loading-screen wordmark use the brand kit
two-tone split (`tes` Mist `#F2FFF6`, `sel` Lime `#C6FF3D`). Launcher menus
remain pad-driven (no mouse pointer in the Scene2D launcher). Round 12 rebuilt
`libSDL3.so`, `libvulkan.so.1` and
`libglfw322.so`/`libglfw340.so`/`libglfw341.so` (hashes in the PRX table/round
note); all other PRXs, `tessel-lwjgl2-compat.jar`, `assets/jre-runtime.bundle`
and `MC_CONFIRMED_VERSIONS` (29 IDs) are unchanged.

Round 13 (`shaders-more`) adds: 15 more exact pinned Fabric API + Sodium + Iris
one-tap installs (`1.16.5`, `1.18.2`, `1.19.4`, `1.20.5`, `1.20.6`, `1.21`-
`1.21.4`, `1.21.6`-`1.21.10`, plus `26.4.1`; 22 pins total) with strict
SHA-512/SHA-1/size verification and the unchanged loud unknown-environment
rejection; all newly supported shader versions are **Experimental**, never
Confirmed (`1.21.5` stays refused because Sodium only has beta builds; `26.2`,
`26.3` and other `26.4.x` stay Vulkan-only); an opt-in per-profile **Graphics
backend** row shown only for `26.4.1` (`Vulkan` default unchanged; `OpenGL
(Experimental)` adds `--graphicsBackend opengl` and writes
`preferredGraphicsBackend:"opengl"` on the existing Modern SDL set; the Sodium
+ Iris confirm page explicitly switches a `26.4.1` profile to OpenGL on
confirmation; settings backup preserves `profile.graphics`, and default configs
omit `graphics=`); and an explicit Sodium + Iris confirmation offer for
profiles below 1024 MB (`Raise RAM to 1024 MB + install` / `Install without
changing RAM` / `Cancel`) that changes RAM only on the confirmed action, saves
atomically, and respects the 512-1536 MB cap (1024 MB remains the audited
shader minimum; 1280+ keeps the OOM warning). Also fixes a false crash page
after a clean 1.20.1 shader exit when Iris's Open Shader Pack Folder action
logs a handled `Couldn't open url ... xdg-open` error on Orbis (user-confirmed
1.20.1 shaders work; no new Confirmed version), and fixes a 26.4.1 OpenGL
startup SIGSEGV in `spvc_context_create_compiler` by relinking
`libspirv-cross.so` with `orbis_tls.c` + `patch_tls_relocs.py` (the old asset
used musl's `fs:0`/DTV TLS path; crasher `hs_err_123.log` showed SPIRV-Cross
native stack, `sdl.log`/`mesa.log` showed EGL/zink up first). Only
`libspirv-cross.so` changed natively in Round 13; the default `26.4.1` Vulkan
launch, controls, IME, paths and confirmed behavior are unchanged. `make
test`/`make check-version` pass. User-reported PS4 results: 26.4.1 OpenGL with
shaders works, 1.20.1 shaders work, and USB keyboard works on 26.1 only.
**USB input status:** USB keyboard was tested on Minecraft 26.1 only; the USB
mouse has never been tested; USB input was not tested on other versions, and
USB input is not marked hardware-confirmed.
**Shader test status:** shader rendering was hardware-tested on 26.1, 1.20.1,
1.21.1 and 26.4.1 (OpenGL opt-in); all other shader versions remain
Experimental and untested. This is docs-only shader status:
`MC_CONFIRMED_VERSIONS` is unchanged (29 IDs) and newly supported shader
versions stay Experimental.
Known unfixed 26.4.1 OpenGL limitation: switching BSL profiles in-game (for
example HIGH to MINIMUM) can exhaust Mesa/driver memory and crash in
`nir_variable_clone`; the selected profile is saved before the crash. Restart
and load the world directly, choose the profile before loading a world, or use
720p/a lighter pack (see Shaders troubleshooting).
Released package SHA-256 `2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd`
(uploaded to `/data/pkg/` with matching FTP readback; copies
`.work/v1.20_test_shaders_more.pkg`/`.work/v1.20_test_shaders_more_readback.pkg`;
exact tested copy attached to the GitHub release).
**v1.19** is the previous released/hardware-confirmed package; **v1.18**
remains available for rollback (`24d01b2d...`; `.work/v1.18_release_new.pkg`);
**v1.17** remains available for rollback (`be1c6385...`;
`.work/v1.17_release_new.pkg`). The theme palette lives in the single theme
file `src/tessel_theme.h`, sampled from `assets/icon0.png` and the Tessel brand
kit.

**Round 14 (v1.21, released and PS4-tested):**
`round14` from local `main` (includes L2 Shift commit `6735462`), fast-forward
merged into `main`, tagged `v1.21`, released and deleted. User tested package
`4c109e32...` on PS4: it passed and 26.3 works.
Launcher-side support and robustness: L2 Shift quick-move docs/What's New;
options patch success/failure logging with launch-screen notice and hardened
failure handling; advanced override visibility (key names only), Settings
confirm action renaming `runtime_env.cfg` to `.disabled`, crash report/bug URL
key names; Vulkan out-of-memory crash hint plus OpenGL-fallback crash hint;
26.3 Modern SDL family launches with `--graphicsBackend vulkan` to avoid the
post-crash/options reset to OpenGL (26.2 behavior; 26.4.1 default Vulkan and
opt-in OpenGL unchanged); Resolution row hidden for LWJGL 2 and pre-1.6;
issue templates and `CONTRIBUTING.md`. No native PRX changed in Round 14. Menu/inventory Shift quick-move moved from D-pad Left to **L2**;
D-pad Left moves the cursor left again, and gameplay sneak remains on Circle
(D-pad Left is unbound in gameplay). `native/src/sdl3_shim.c` and
`tests/native_ime_trigger_test.py` updated; staged `assets/libSDL3.so` rebuilt
with `.work/link_sdl.sh`, SHA-256
`f58898f2c0a5728bfe6c4fd06687f35915aefff2dce845133d5dec9419369b8d` (previous
released v1.20 asset `2ca9e845...` saved at `.work/libSDL3_v1.20_release.so`).
`make test` and `make check-version` pass; a fresh rebuild's extracted contents
matched the tested `/data/pkg/` package exactly (outer hash differs only in PKG
container metadata). Released package SHA-256
`4c109e321fd46d2a71a1dbb5bf4daa6d9213d225ba03f8ebf6abb3fed20c1a54`;
uploaded to `/data/pkg/` with matching FTP readback; exact tested copy
`.work/release-v1.21/IV0000-TESS00001_00-TESSEL0000000000.pkg` attached to the
GitHub release `v1.21`; copies `.work/v1.21_test_package.pkg` and
`.work/v1.21_test_readback.pkg`.
Extracted diff vs v1.20 differs only in `eboot.bin`, `assets/libSDL3.so` (L2
commit `2ca9e845...` -> `f58898f2...`), `THIRD_PARTY_NOTICES.md`, and
`param.sfo` version fields (`APP_VER`/`VERSION=1.21`, `ATTRIBUTE=2`, plus the
generated `PUBTOOLINFO c_date` rollover); all other 51 extracted files and
`icon0.png` are identical.

**Round 22 (v1.29, released and PS4-tested):**
branch `native-controller` from `main`, merged into `main`, tagged `v1.29`,
released and deleted. Adds the per-profile Experimental **Native controller (mods)**
setting for exact `1.21.11` only (Legacy4J on Fabric, off by default, profile
page warns a controller mod is required; Touchpad still opens the PS4 IME;
`TESSEL_NATIVE_PAD=0/1` also written fresh to `launch_env.cfg` every launch,
stale file removed on failure, so it never carries over). `assets/libSDL3.so` was rebuilt for Native controller and again for button
remapping, `assets/libglfw340.so` was rebuilt for Native controller/fullscreen
and is unchanged since, and `assets/jre-runtime.bundle` was rebuilt for the
LAN patch. Old -> new SHA-256: `libSDL3.so`
`8c0e51b3e914785c93a69fcee2b60b96a71e2e07269ed6d0b5d8d8977fd013f1` ->
`178ac288f35ae69b738669525f1d58d7521a519a1492476f4227f26a42bbad5f` ->
`3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899`;
`libglfw340.so`
`088e6306eac88b68ddf6cd5a77d7be02f119f24a3140578c0f295dc4741d9e6f` ->
`234a48c4202dd6f6ea86baddfa68b5b0c81dc1073c5e310af15309d1fec0eeee`
(native controller joystick/gamepad 0; backed up in
`.work/native_controller_old/`) ->
`2a3027afab8050e3d70a84d307c505367bb025d1eb79b51cdd2f67cd56bdf40c`
(Legacy4J fullscreen fix, Native-controller-gated; previous asset in
`.work/native_controller_windowfix_old/`) -> final
`7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f`
(separate `TESSEL_LEGACY4J_FULLSCREEN` flag whenever Legacy4J is installed;
previous asset in `.work/legacy4j_fullscreen_old/`).
`assets/jre-runtime.bundle`: old
`eeac80d5f32886b2cd9beb852e5724e0aac908d7ea7f9f2c057f91f64dda1e71` -> new
`63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`
(292 entries; adds `jdkpatch/base/java/net/MulticastSocket.class`,
`fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`,
source `java/java/net/MulticastSocket.java`, SHA-256
`b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`).
- **Controller button remapping (1.29):** **Settings → Controls → Button remapping** opens per-profile **Menus** and **In-game** remapping pages (switch with the first row). Defaults are unchanged and old `controls.cfg` files load them; explicit overrides persist as `menu_*`/`game_*` keys in `/data/tessel/controls.cfg` and `controls.bind.*` in settings backup. Protected essentials (`Click`, `Back`, `Keyboard`, `Right click`; `Pause`, `Attack`, `Use`) cannot share buttons and stay reachable; non-protected duplicates warn and resolve first listed wins; invalid/hand-edited protected conflicts are sanitized on load; **Reset to default** restores both profiles. `native/src/sdl3_shim.c` mirrors the same tables and uses `g_pad_mode_reset` on relative-mouse transitions to seed trackers for the new profile after releasing keys/buttons, while IME resets/releases all pad edges. Native controller raw mode returns before remap; launcher pad navigation is unchanged. Tests: `tests/controls_test.cpp`, `tests/settings_backup_test.cpp`, `tests/round22_controls_lan_source_test.py`. The final remap `libSDL3.so` rebuild is `3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899` (previous `178ac288...`); `libglfw340.so` remains `7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f`.
- **LAN discovery and offline identity (1.29):** `java/java/net/MulticastSocket.java` (modified from OpenJDK 25 `java.net.MulticastSocket`; OpenJDK GPLv2+CE with Classpath Exception, SHA-256 `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`) compiles to `jdkpatch/base/java/net/MulticastSocket.class` (SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`) and resolves a concrete IPv4 multicast interface before delegating join/leave, avoiding Orbis `ENOPROTOOPT` in `sun.nio.ch.Net.getInterface4`/`IP_MULTICAST_IF` during LAN discovery. It rides the existing `--patch-module=java.base=/data/tessel/jdkpatch/base` flag: no new launch flag, no `preferIPv4Stack`, and no account/session/signature patches or mods added. `runtime_sync.cpp`/`tools/make_runtime_bundle.py` mark the class critical; `assets/jre-runtime.bundle` rebuilt to `63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf` (292 entries; previously `eeac80d5...`). `src/auth.cpp` mints a unique `Player_<random>` name and RFC 4122 v4 UUID only when `default_offline.json` is absent; existing profiles, stored UUIDs and worlds are never rewritten, rename keeps the stored UUID, and writes fsync before atomic rename. **Known limitation (STOP):** online-mode servers still reject offline identities; no account/session/signature checks were patched and no mods were added. Tests: `tests/multicast_patch_test.py`, `tests/offline_profile_test.cpp`, `tests/runtime_sync_test.cpp`, `tests/runtime_bundle_tool_test.py`, `tests/round22_controls_lan_source_test.py`.
- **Online skins + LAN join diagnosis (launcher, 1.29):** the PC error `Failed to log in: Invalid session (try restarting your game and the launcher)` is emitted by the PC **client** when the PC uses an offline/Prism offline account and joins the PS4 through **Add Server**/a saved direct-IP entry. Vanilla only tolerates that failed client session check for a **LAN-discovered** world entry (`ClientHandshakePacketListenerImpl` logs `Authentication failed` and continues when `ServerData.isLan()`; direct entries disconnect). The PS4 host's Online skins setting only toggles `--offlineDeveloperMode` to load Services public keys for skins; vanilla session/account checks are unchanged in both states (host logs from the successful run show the normal client-offline-account warning followed by singleplayer fallback). No session/online-mode/signature patch or mod was added. The profile detail page now warns when the Online skins row is selected: offline LAN guests must use the LAN world entry, and direct joins need a signed-in PC account; troubleshooting/features/README/development docs updated; `tests/round21_online_skins_source_test.py` covers the warning/docs and existing `tests/mc_launch_test.cpp` still verifies launch args (Online skins only omits `--offlineDeveloperMode` on checked versions; Off/default unchanged).
- **Anti-aliased background arcs (launcher, 1.29):** `draw_arc` now samples each pixel column at 4 subpixel x positions and computes vertical coverage with `sqrt` + `draw_alpha_mask()` for smooth band/rim edges, while fully covered interior rows still use fast opaque `rect()` fills. The old integer `isqrt_i` span path is removed; colors, geometry, layout and launch behavior are unchanged. `tests/ui_aa_shapes_test.py` covers the AA arc path; preview comparisons in `.work/home_compare_half.png` / `.work/home_compare_crop.png`.
- **Crash report cleanup — issue #25 (launcher, 1.29):** Minecraft's handled startup error block `[Render thread/ERROR]: Error while loading the narrator` followed by `com.mojang.text2speech.Narrator$InitializeException` (for example `Unsupported platform FreeBSD` on Orbis/PS4) is now skipped when extracting `latest.log` and when checking crash evidence (`mark_narrator_init_blocks` in `src/crash_report.cpp`). It no longer opens a false crash page after a non-clean exit and no longer appears as the crash summary, while real exception blocks before/after it are still detected and shown. Covered by exact issue #25 fixture plus real-crash-after-narrator cases in `tests/crash_report_test.cpp`; no launch/auth/account checks changed.
- **PS4 + second-device test checklist for 1.29 (exact package confirmed working on PS4; individual feature checks as noted):** verify button remapping on normal pad path in Menus and In-game separately (protected actions stay reachable, protected conflicts blocked, non-protected duplicate warning shows first-listed-wins, Reset restores defaults, old controls.cfg/defaults unchanged, settings backup roundtrip, transitions/IME do not stick or re-fire held buttons, launcher navigation and Native controller raw mode unchanged); verify LAN discovery between PS4 and a second Minecraft device in both directions with no new launch flags (offline PC guest should join from the discovered LAN entry with Online skins On and Off; Add Server/direct IP needs a signed-in PC account); verify a fresh offline profile gets a unique `Player_<random>` + UUID while an existing profile/UUID and worlds are preserved and Rename keeps the UUID; verify an offline-mode/LAN server works while an online-mode server still rejects the offline identity (STOP) — do not claim hardware success until the user confirms on PS4.
- **Legacy4J save-cache fix (launcher, 1.29):** `src/legacy4j_compat.{h,cpp}`
  runs in `prepare_launch()` before every launch (online and offline) and, when
  a Legacy4J `.jar` is installed in `<gameDir>/mods`, forces only
  `"saveCache": false` in `config/legacy/client_options.json`. Existing
  settings are preserved; if the file is missing on first launch it creates
  `config/legacy/client_options.json` with `{"saveCache": false}` (dir 0777,
  file 0666, atomic write). It never touches `saves/` or `current-world/`.
  This avoids Legacy4J's `LegacySaveCache` `FileUtils.copyDirectory`, whose
  timestamp update fails on Orbis because libc `utimensat`/`futimesat` are
  `ENOSYS` stubs (`IOException: Cannot set the file time.`). Verified in
  Legacy4J 1.21.11-1.9.1 bytecode: `LegacySaveCache.getLevelStorageSource()`
  returns normal `saves/` when `saveCache=false`; `CreationList` creates and
  imports via it; `SaveRenderableList`/`LoadSaveScreen` skip the current-world
  copy; `ClientMinecraftServerMixin` `saveLevel()` runs only when
  `isCurrentWorldSource()` is true, so saves go straight to `saves/`.
  Host test `tests/legacy4j_compat_test.cpp` and source test
  `tests/legacy4j_savecache_source_test.py` added. Console recovery completed
  before this fix without deleting anything: partial `saves/New World (1)`
  moved to `<gameDir>/legacy4j_world_recovery_backup/New World (1)-partial-saves/`;
  complete `current-world/New World (1)` moved to `saves/New World (1)`
  (verified 35 files including `level.dat`). Only the partial
  `current-world/New World` remains in `current-world/`, untouched. The
  Home/Play screen also scans the active profile's `current-world/` read-only
  and warns with the complete world's name and full path when a direct real
  folder contains a regular `level.dat` (never moves/deletes anything).
- **Legacy4J fullscreen fix cause:** Legacy4J's `OptionsMixin` sets vanilla
`overrideWidth=720` / `overrideHeight=408` when unset (`options.txt`), and
Minecraft fullscreen passes those to `glfwCreateWindow(..., monitor, ...)`.
Real GLFW ignores the requested size for a monitor/fullscreen window and uses
the monitor video mode, but our shim forwarded 720x408 to SDL/GLFW while EGL
scan-out stayed 1920x1080, so Minecraft drew a 720x408 framebuffer in the
bottom-left. Profile Resolution and `libSDL3.so` were correct. The launcher now
writes a separate `TESSEL_LEGACY4J_FULLSCREEN=1|0` flag fresh into
`launch_env.cfg` on every launch, set from `legacy4j_installed(game_dir)` and
independent of the Native controller setting/version; profiles without
Legacy4J get `0` and keep the old path. `libglfw340.so` reads that flag in
`legacy4j_fullscreen_fix_enabled()`; when set, `glfwCreateWindow` and
`glfwSetWindowMonitor` apply the monitor video mode
(`tessel_fullscreen_window_size`) and resize the SDL window. `make test`
and `make check-version` pass; package built serially with `make` and uploaded
to `/data/pkg/` with matching readback, SHA-256
`33eb27d245d8906e14d7c603397fb00669e25acc933500611a1a4b5619777c60`
(`.work/release-v1.29/IV0000-TESS00001_00-TESSEL0000000000.pkg` /
`.work/v1.29_test_package.pkg` / `.work/v1.29_test_readback.pkg`; previous
pre-arc-AA package `.work/v1.29_test_package_before_arc_aa.pkg`, pre-issue-25 package `.work/v1.29_test_package_before_issue25.pkg`, pre-hint package
`.work/v1.29_test_package_before_online_skins_lan_hint.pkg`, pre-license-fix package `.work/v1.29_test_package_before_license_fix.pkg`, pre-remap/LAN package `.work/v1.29_test_package_before_remap_lan.pkg`, pre-shapes package `.work/v1.29_test_package_before_shapes_aa.pkg`, pre-icon package `.work/v1.29_test_package_before_icons.pkg`, warning package
`.work/v1.29_test_package_warning.pkg`, save-cache package
`.work/v1.29_test_package_savecache.pkg`, fullscreen-fix package
`.work/v1.29_test_package_fullscreenfix.pkg`, pre-windowfix package
`.work/v1.29_test_package_first.pkg`).
- **Sharp anti-aliased icons and rings (launcher, 1.29):**
  `tools/gen_lucide_icons.py` rasterizes each pinned Lucide SVG at exact
  launcher sizes (28 px all icons, 26 px `log-in`, 48 px `user-round`) with
  even pixel stroke widths (2 px at 26/28, 4 px at 48) into alpha masks in
  `src/lucide_icons.h`; `draw_lucide_icon()` does exact-size lookup with no
  runtime scaling. `tessel_draw_alpha_mask()` (and host
  `Scene2D::DrawAlphaMask()`) alpha-blends masks exactly like text.
  Controller rings use the shared analytic `stroke_circle()` preserving
  their existing radii, thickness and design; profile Native controller
  warning is shown only when `item == 16` is selected. Tests:
  `tests/ui_icons_aa_test.py`, updated `tests/round18_icons_test.py`.
- **Smooth circles/pills/rounded shapes and crisp header (launcher, 1.29):**
  `fill_circle()`/`stroke_circle()` now use analytic `circle_coverage()`
  alpha masks for all profile/status/footer dots, avatars and controller
  rings. `round_rect()`, `round_rect_vgrad()`, `stroke_round_rect()` and
  `panel()` use SDF `round_rect_coverage()` corner/row masks instead of
  integer stair-step `corner_inset()`, smoothing every pill, badge,
  progress bar, rounded panel, outline and gradient while keeping colors,
  sizes and layout. The header wordmark/subtitle smudge was repeated
  per-frame alpha blending over a static backdrop never reset behind the
  left header (fake-bold-like coverage accumulation, not scaling/bold);
  `draw_dynamic()` now repaints that header backdrop slice each frame and
  `repaint_panel_corners()` resets the top-level header pill/right shell/
  footer corner squares, so repeated frames are byte-identical (host 1 vs
  12 dynamic frames) and the two-tone Mist/Lime wordmark stays unchanged.
  Tests: `tests/ui_aa_shapes_test.py`, updated `tests/ui_icons_aa_test.py`.
  No native PRX change from this launcher work.
The exact v1.29 release package was confirmed working on PS4. This build
changes launcher `eboot.bin` only (pre-rasterized Lucide alpha masks,
alpha-mask blending, AA circles/pills/rounded panels, anti-aliased background
arcs, header backdrop/corner resets, Native controller warning gating) for the
1.29 release; no native PRX/staged asset changed from
the previous build. The previous build rebuilt
only `libglfw340.so` (fullscreen fix enabled by separate
`TESSEL_LEGACY4J_FULLSCREEN` flag whenever Legacy4J is installed, independent
of Native controller; profiles without Legacy4J keep the old path) and
launcher `eboot.bin`; no other PRX/staged asset changed.

**Round 21 (v1.28, released and PS4-tested):**
`online-skins` from `main`, fast-forward merged into `main`, tagged `v1.28`,
published as a GitHub release (latest) and branch deleted. User tested the
exact v1.28 package on PS4: it works. Launcher-only (no native PRX changes;
staged assets unchanged from v1.24–v1.27). Adds the per-profile **Online skins
(needs internet)** setting for offline play on 1.21.11 and 26.4.1 (off by
default, needs internet), prevents a crash page after a normal exit, and
improves Modrinth dependency conflict handling (identical files, compatible
existing dependency versions, confirmation before replacing Tessel-installed
files, user-added files refused by name). `make test` and `make check-version`
pass. Released package SHA-256
`1a43eb7ae6eb85d11f77a149ef64103b68eea7786a7c07b1d3053bf0fd1c0406`; uploaded to
`/data/pkg/` with matching FTP readback; exact copy
`.work/release-v1.28/IV0000-TESS00001_00-TESSEL0000000000.pkg` /
`.work/v1.28_test_package.pkg` attached to the GitHub release `v1.28`; fresh
rebuild extracted contents matched the tested package (outer PKG metadata
hash differs).

**Round 20 (v1.27, released and PS4-tested):**
`preflight-errors` from `main`, merged into `main`, tagged `v1.27`, published as
a GitHub release (latest) and branch deleted. User tested the exact v1.27
package on PS4: it works. Tested scope: fresh no-saved-account/offline-profile
preflight flow and normal launcher/startup behavior; individual preflight
error branches (saved-account failure prompt, offline-profile failure, invalid
profile, Fabric/install errors) were host-tested only. Launcher-only (no
native PRX changes; staged assets unchanged from v1.24/v1.25/v1.26): guided
pre-launch errors instead of crash reports; preflight failures no longer open
the crash page or write launch-failure markers; old preflight markers ignored
on startup. `make test` and `make check-version` pass. Released package
SHA-256 `237f6dadafde251104db20552697770f355de39ea14ab49101d6cee40c6ab2a0`; uploaded to `/data/pkg/` with matching FTP readback; exact
tested copy `.work/release-v1.27/IV0000-TESS00001_00-TESSEL0000000000.pkg` /
`.work/v1.27_test_package.pkg` attached to the GitHub release `v1.27`; fresh
rebuild extracted contents matched the tested package.

**Round 19 (v1.26, released and PS4-tested via test builds):**
`perf-profiling` from `main`, merged into `main`, tagged `v1.26`, published as
a GitHub release (latest) and branch deleted. User tested the changes on PS4
with Fabric 26.4.1 (Low preset, 1024 MB RAM): smoother 60 FPS (p98 56 /
p99.5 51, no heap full GCs after the early code-cache pass) and launcher
init→loop dropped from ~5.1 s to ~93 ms after the one-time stamp refresh
(first launch after update 480 ms, second 93 ms). Launcher-only (no native PRX
changes; staged assets unchanged from v1.24/v1.25): 384 MB reserved code
cache, 2× Tier 4 JIT thresholds, fast graphics defaults (Clouds Fast, Biome
Blend 0, Anisotropic 2x), native-sync fingerprint+size fast path with direct
byte-compare verification fallback, permission-migration compliant/non-owned
file handling, startup timeline marks and profiling docs/tools. `make test` and
`make check-version` pass. Built release package SHA-256
`6ea6a064c36b2338450eb8e9469ea4a4718ccb6cc63a01132a1b40934224a451`; attached to GitHub release `v1.26`; exact copy
`.work/release-v1.26/IV0000-TESS00001_00-TESSEL0000000000.pkg` and
`.work/v1.26_release_package.pkg`. Fresh rebuild extracted contents matched
the release package. Previous tested release remains **v1.24**; **v1.25** was
not tested on a PS4.

**Round 18 (v1.25 untested release):**
`round18` from `main`, fast-forward merged into `main`, tagged `v1.25`,
published as a GitHub release (latest) and branch deleted. **Not yet tested on
a PS4**; not uploaded to `/data/pkg/`. Launcher-only (no native PRX changes;
staged assets unchanged from v1.24). Home and all other menu/list icons use
Lucide v1.97.0 geometry converted into `src/lucide_icons.h` with no runtime
library; navigation, controls and controller glyphs are unchanged. Pinned SVGs
and license notice live in `third_party/lucide/` and
`THIRD_PARTY_NOTICES.md`. README screenshots were regenerated. `make test` and
`make check-version` pass. Built release package SHA-256
`7a26c49d46a75461845bd835261e86ded4eda0afbcd3c4d5c41e3e69a1207921`; attached to GitHub release `v1.25`; exact copy
`.work/release-v1.25/IV0000-TESS00001_00-TESSEL0000000000.pkg` and
`.work/v1.25_test_package.pkg`. Fresh rebuild extracted contents identical to
the release package (outer PKG hash differs only from PKG container
metadata). The previous tested release is **v1.24**.

**Round 17 (v1.24, released and PS4-tested):**
`round17` from `main`, fast-forward merged into `main`, tagged `v1.24`,
released and deleted. User tested package `e49b5ddb...` on PS4: it passed.
Launcher-only (no native PRX changes; staged assets unchanged from v1.23).
Home has a single **Play** button (one fewer row; navigation/clamping updated):
a saved Microsoft account starts online, otherwise Play starts offline with
the local profile, and a small line under Play shows **Online as <name>** or
**Offline as <name>**. If sign-in or token refresh fails, the launcher shows a
confirmation page titled **Couldn't sign in. Play offline?** with **Play
offline** / **Cancel** without switching silently; auth, ownership and launch
logic are unchanged and saved accounts are not deleted. Per-profile Performance
presets Low / Balanced (default, renderDistance 6 + simulationDistance 5,
exactly the existing patch) / Far (renderDistance 10 + simulationDistance 8;
UI warns it can crash, especially on Vulkan versions) / Keep my own (leaves the
game's distance settings alone, including `viewDistance` for pre-1.6). Invalid
saved values fall back to Balanced and old version option keys keep working.

USB import was dropped from Round 17 because the PS4 app sandbox hides `/mnt`
and `/mnt/usb0..7` (the app sandbox has no `mnt` entry and app processes get
`ENOENT` for USB mounts); no safe launcher-only access path exists, and no
`sceUsbStorage` mapping, sandbox escape or jailbreak call was added. Its code,
menu row, tests, docs and What's New line were removed.

`make test` and `make check-version` pass (including `play_mode_test` for the
Home Play decision/confirmation contract). Released package SHA-256
`e49b5ddb4f84394d1295ec4a68cfba03608eafd1deb5db43557dced4229066aa`;
uploaded to `/data/pkg/` with matching FTP readback; exact tested copy
`.work/release-v1.24/IV0000-TESS00001_00-TESSEL0000000000.pkg` attached to the
GitHub release `v1.24`; copies `.work/v1.24_test_package.pkg` and
`.work/v1.24_test_readback.pkg`. Fresh rebuild extracted contents identical to
the tested package (51 extracted files plus `param.sfo`/`icon0.png`; outer PKG
hash differs only from container metadata).

**Round 16 (v1.23, released and PS4-tested):**
`round16` from `main`, fast-forward merged into `main`, tagged `v1.23`,
released and deleted. User tested package `c5a18618...` on PS4: it passed.
`native/src/sdl3_shim.c`: D-pad Left sends a
middle click (pick block) during in-world gameplay only; menus keep D-pad Left
cursor movement and L2 (hold) Shift quick-move. Menu open/close releases the
pad middle click without leaving it stuck, and a middle button held on a USB
mouse stays held across transitions. Only `libSDL3.so` was rebuilt natively
(staged `assets/libSDL3.so`); launcher controls docs, Controls page, What's New
and tests updated. Launcher-only follow-ups: profile page shows "More memory can
cause crashes on PS4. 768 or 1024 MB works best." when memory is above 1024 MB
(without changing settings); screenshot viewer decode results use a dedicated
worker buffer and request tokens so leaving/switching screenshots or profiles
while loading discards stale results safely (with test). No other native PRX
changed; controls, paths, launch arguments, `ATTRIBUTE=2` and confirmed
versions are unchanged. `make test` and
`make check-version` pass. Rebuilt staged `assets/libSDL3.so` SHA-256
`8c0e51b3e914785c93a69fcee2b60b96a71e2e07269ed6d0b5d8d8977fd013f1` (previous v1.22 asset saved at
`.work/libSDL3_v1.22_release.so`). Released package SHA-256
`c5a18618ab961d41eee9252cb79e092ddfe840e3242ca785af41e780d56d83b1`;
uploaded to `/data/pkg/` with matching FTP readback; exact tested copy
`.work/release-v1.23/IV0000-TESS00001_00-TESSEL0000000000.pkg` attached to the
GitHub release `v1.23`; copies `.work/v1.23_test_package.pkg` and
`.work/v1.23_test_readback.pkg`. Fresh rebuild extracted contents identical
(51 files plus `param.sfo`/`icon0.png`; outer PKG hash differs only in
metadata). The release also includes the shorter README, rendered screenshots,
plain-language FAQ and detailed guides under `docs/`.

**Round 15 (v1.22, released and PS4-tested):**
`round15` from `main`, fast-forward merged into `main`, tagged `v1.22`,
released and deleted. User tested package `179f08be...` on PS4: it passed.
Launcher-only data-safety fixes: world delete
commits with one rename and ignores cancel afterwards; restore swap recovery and
startup cleanup of hidden world staging folders;
Modrinth/Fabric/Fabric API cancel removes partial/staged files and installs
nothing, with final install steps non-cancelable and hidden in the UI; cancelled
sign-in/refresh never saves `account.json` and saves are atomic with the cancel
gate; saved-account refresh runs on startup with a valid generation. No native
PRX changed; controls, paths, launch arguments, `ATTRIBUTE=2` and confirmed
versions are unchanged. `make test` and `make check-version` pass. Released package SHA-256 `179f08bedcee24d03f918115b9ebcec44edbc2ca15409ca17584ac6f9d46e9cf`;
uploaded to `/data/pkg/` with matching FTP readback; exact tested copy
`.work/release-v1.22/IV0000-TESS00001_00-TESSEL0000000000.pkg` attached to the
GitHub release `v1.22`; copies `.work/v1.22_test_package.pkg` and
`.work/v1.22_test_readback.pkg`.

| Package | Round | SHA-256 | Preserved copy / notes |
| --- | --- | --- | --- |
| **v1.29** | 22 | `33eb27d245d8906e14d7c603397fb00669e25acc933500611a1a4b5619777c60` | `.work/release-v1.29/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.29_test_package.pkg` / `.work/v1.29_test_readback.pkg` (previous pre-arc-AA `37fcd4f0...` `.work/v1.29_test_package_before_arc_aa.pkg`, pre-issue-25 `835c4d00...` `.work/v1.29_test_package_before_issue25.pkg`, pre-hint `1d43f1ed...` `.work/v1.29_test_package_before_online_skins_lan_hint.pkg`, pre-license-fix `dc10800c...` `.work/v1.29_test_package_before_license_fix.pkg`, pre-remap/LAN `1e0cf5ae...` `.work/v1.29_test_package_before_remap_lan.pkg`, pre-shapes `c6b1e8e2...` `.work/v1.29_test_package_before_shapes_aa.pkg`, pre-icon `.work/v1.29_test_package_before_icons.pkg`, warning `.work/v1.29_test_package_warning.pkg`, save-cache `.work/v1.29_test_package_savecache.pkg`, fullscreen-fix `.work/v1.29_test_package_fullscreenfix.pkg`, pre-windowfix `.work/v1.29_test_package_first.pkg`); released from `main` (Round 22 per-profile controller button remapping under Settings > Controls with separate Menus/In-game profiles, protected essentials, conflict warnings and Reset; per-profile Experimental Native controller (mods) for exact 1.21.11, Legacy4J on Fabric, off by default; LAN discovery fix via OpenJDK-derived GPLv2+CE `java.net.MulticastSocket` java.base patch and rebuilt `assets/jre-runtime.bundle` `63f05b90...`; fresh unique `Player_<random>` + v4 UUID offline identity while existing profiles/UUIDs/worlds are preserved; `libSDL3.so` rebuilt for Native controller and again for remapping `8c0e51b3...` -> `178ac288...` -> `3b63e538...`; `libglfw340.so` `088e6306...` -> `234a48c4...` -> `2a3027af...` -> `7e12dca4...` unchanged since Legacy4J fullscreen fix; launcher writes `TESSEL_LEGACY4J_FULLSCREEN=1|0` fresh per launch, disables Legacy4J `saveCache` on every launch and Home warns read-only about complete worlds left in `current-world/`; also pre-rasterized anti-aliased Lucide icons, smooth controller-button rings, selected-row Native controller warning, anti-aliased circles/pills/rounded panels, anti-aliased background arcs and a crisp re-rendered two-tone header; online-mode servers still reject offline identities and no account/session/signature checks were patched), built serially and uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.29`; user-confirmed package passed on PS4. |
| **v1.28** | 21 | `1a43eb7ae6eb85d11f77a149ef64103b68eea7786a7c07b1d3053bf0fd1c0406` | `.work/release-v1.28/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.28_test_package.pkg` / `.work/v1.28_test_readback.pkg`; released from `main` (Round 21 Online skins for offline 1.21.11/26.4.1, no crash page after normal exit, Modrinth dependency conflict handling; launcher-only, no native PRX changes), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.28`; user-confirmed package passed on PS4. Fresh rebuild extracted contents identical (outer PKG metadata hash differs). |
| **v1.27** | 20 | `237f6dadafde251104db20552697770f355de39ea14ab49101d6cee40c6ab2a0` | `.work/release-v1.27/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.27_test_package.pkg` / `.work/v1.27_test_readback.pkg`; released from `main` (Round 20 guided pre-launch error handling; launcher-only, no native PRX changes), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.27`; user-confirmed package passed on PS4 (fresh no-account/offline-profile preflight flow tested; individual preflight branches host-tested only). Fresh rebuild extracted contents identical. |
| **v1.26** | 19 | `6ea6a064c36b2338450eb8e9469ea4a4718ccb6cc63a01132a1b40934224a451` | `.work/release-v1.26/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.26_release_package.pkg`; released from `main` and hardware-tested on PS4 (Fabric 26.4.1 Low preset with 1024 MB RAM; 60 FPS, p98 56 / p99.5 51, launcher init→loop ~93 ms on relaunch), attached to GitHub release `v1.26`; not uploaded to `/data/pkg/` (console offline). Launcher-only, no native PRX changes; fresh rebuild extracted contents matched. |
| **v1.25** | 18 | `7a26c49d46a75461845bd835261e86ded4eda0afbcd3c4d5c41e3e69a1207921` | `.work/release-v1.25/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.25_test_package.pkg`; untested GitHub release from `round18` (Lucide icon refresh; launcher-only, no native PRX changes), attached to release `v1.25`; not uploaded to `/data/pkg/` and not yet tested on a PS4. Fresh rebuild extracted contents identical. Previous tested release remains v1.24. |
| **v1.24** | 17 | `e49b5ddb4f84394d1295ec4a68cfba03608eafd1deb5db43557dced4229066aa` | `.work/release-v1.24/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.24_test_package.pkg` / `.work/v1.24_test_readback.pkg`; released from `main` (Round 17 single Play button + performance presets; USB import dropped because the app sandbox hides `/mnt`; launcher-only, no native PRX changes), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.24`; user-confirmed package passed on PS4. Fresh rebuild extracted contents identical. |
| **v1.23** | 16 | `c5a18618ab961d41eee9252cb79e092ddfe840e3242ca785af41e780d56d83b1` | `.work/release-v1.23/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.23_test_package.pkg` / `.work/v1.23_test_readback.pkg`; released from `main` (Round 16: D-pad Left in-game pick block, high-memory warning, screenshot viewer race fix, shorter README/docs), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.23`; user-confirmed package passed on PS4. Fresh rebuild extracted contents identical. Only `assets/libSDL3.so` rebuilt natively (`8c0e51b3e914785c93a69fcee2b60b96a71e2e07269ed6d0b5d8d8977fd013f1`). |
| **v1.22** | 15 | `179f08bedcee24d03f918115b9ebcec44edbc2ca15409ca17584ac6f9d46e9cf` | `.work/release-v1.22/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.22_test_package.pkg` / `.work/v1.22_test_readback.pkg`; released from `main` (Round 15 data-safety fixes), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.22`; user-confirmed package passed on PS4. Fresh rebuild extracted contents identical. Launcher-only, no native PRX changed. |
| **v1.21** | 14 | `4c109e321fd46d2a71a1dbb5bf4daa6d9213d225ba03f8ebf6abb3fed20c1a54` | `.work/release-v1.21/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.21_test_package.pkg` / `.work/v1.21_test_readback.pkg`; released from `main` (Round 14: launcher support/robustness, 26.3 forced-Vulkan crash-loop fix, OpenGL-fallback crash hint, L2 Shift `libSDL3.so`), uploaded to `/data/pkg/` with matching readback; exact tested package attached to GitHub release `v1.21`; user-confirmed package passed and 26.3 works on PS4. Fresh rebuild extracted contents identical. Diff vs v1.20: `eboot.bin`, `assets/libSDL3.so`, `THIRD_PARTY_NOTICES.md`, `param.sfo` version fields/`PUBTOOLINFO c_date`. |
| **v1.20** | 13 | `2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd` | `.work/v1.20_test_shaders_more.pkg` (exact tested copy, attached to GitHub release); released from `main` (Round 12 features + expanded Sodium + Iris pins, 26.4.1 opt-in Experimental OpenGL backend, explicit 1024 MB RAM-raise offer, clean 1.20.1 shader-exit false crash-page fix, relinked `libspirv-cross.so` with Orbis TLS for 26.4.1 OpenGL; six PRXs changed since v1.19: Round 12 five + Round 13 `libspirv-cross.so`), uploaded to `/data/pkg/` with matching readback `.work/v1.20_test_shaders_more_readback.pkg`. Tested scope: shaders on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in); USB keyboard on 26.1 only; USB mouse and USB on other versions untested. Diff vs earlier `38e71c09...` extracted build: `eboot.bin`, `assets/libSDL3.so`, `assets/libvulkan.so.1`, `assets/libspirv-cross.so` (the middle two carry Round 12's already-staged 720p cursor-scale rebuilds; `libspirv-cross.so` is new). Prior Round 13 builds `6e1d74ce...` preserved at `.work/v1.20_test_shaders_more_6e1d74ce.pkg` and `3d6b7a96...` at `.work/v1.20_test_shaders_more_3d6b7a96.pkg`; prior Round 12 build `5a0cbc7b...` preserved at `.work/v1.20_test.pkg`. |
| **v1.19** | 11 | `918b4b09fbdc42f84d2e54f5bbeecf4ec12c1d19233f6d5a5da947d48c6844f1` | `.work/v1.19_release_new.pkg`; uploaded to `/data/pkg/` with matching FTP readback; exact tested console package attached to GitHub release; hardware-confirmed on PS4 (resolution changer 720p, `26.3-snapshot-1..3`, pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7`, `1.5.2`; shaders on 26.1 only) |
| **v1.18** | issue #5 | `24d01b2d73d623c41740e1b46263740aaa4709eb4112e318c419814caef9b2c4` | `.work/v1.18_release_new.pkg`; uploaded to `/data/pkg/` with matching FTP readback; hardware-confirmed on PS4 (issue #5 Sodium + Iris + existing Fabric API verified) |
| **v1.17** | 10 | `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543` | `.work/v1.17_release_new.pkg`; FTP readback matched; clean release contents identical to console-tested package (51 extracted files plus `PARAM_SFO`/`ICON0_PNG`); outer hash differs only from PKG metadata |
| **v1.16** | 9 | `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce` | `.work/v1.16_release_new.pkg`; hardware-confirmed on PS4 with BSL/ComplementaryReimagined shader rendering on Minecraft **26.1 only** |
| **v1.15** | 8 | `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11` | `.work/v1.15_release_new.pkg`; readback at `.work/v1.15_release_readback.pkg` |
| **v1.14** | 7 | `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347` | `.work/v1.14_release_new.pkg` |
| **v1.13** | 6 | `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1` | exact tested package `.work/round6_1.13_uploaded.pkg` |
| **v1.12** | 5 | `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f` | rollback available |
| **v1.11** | 4 | `906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26` | rollback available; no native PRX changes |
| **v1.10** | 3 | `1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` | `round3` merged/deleted; rollback available |
| **v1.09** | 2 | `abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba` | rollback available; bundles rebuilt/restaged native PRXs, runtime and 1.16.5 shutdown-hook relaunch |

- **v1.18** is the previous released/hardware-confirmed package (issue #5);
  **v1.17** is the previous released/hardware-confirmed package (Round 10);
  **v1.16** is the previous released/hardware-confirmed package (Round 9);
  **v1.15** is the previous released/hardware-confirmed package (Round 8);
  **v1.14** is the previous released/hardware-confirmed package (Round 7);
  **v1.13** is the previous released/hardware-confirmed package (Round 6);
  **v1.12** is the previous released/hardware-confirmed package (Round 5).
- **v1.11** (Round 4), **v1.10** (`round3` merged/deleted) and **v1.09** remain
  available for rollback. `round6`, `round7`, `round8`, `round9`, `round10`,
  `round11`, `round12`, `shaders-more` and `fix-issue-5` were merged into
  `main`, released and deleted; `fabric-support` was left untouched. Tags
  `v1.00`–`v1.20` exist in the repository; early release notes are in
  [Round 1 history](docs/history/round-1.md).
- **Confirmed versions:** `MC_CONFIRMED_VERSIONS` has **29 IDs** (`26.4.1`,
  `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`, `1.21.11`,
  `24w03a`, `1.20.5`, `1.18.2`, `1.19.4`, `1.14 Pre-Release 3`,
  `1.14.3-pre1`, `26.1-snapshot-7`, `26.1`, `26.2`, `1.12.2`, `1.7.10`,
  `1.6.4`, `1.5.2`, `1.4.7`, `1.3.2`, `1.2.5`, `1.1`, `1.0`,
  `26.3-snapshot-1`, `26.3-snapshot-2`, `26.3-snapshot-3`). The 1.19 round
  added the 9 PS4-confirmed IDs; other pre-1.6 releases remain Experimental.
  Shader rendering was hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1
  (OpenGL opt-in); all other shader versions remain Experimental and untested
  (docs-only shader status; `MC_CONFIRMED_VERSIONS` unchanged).
- **Next steps:** Remaining test gaps after the v1.26 release: USB mouse
  look/buttons/wheel and sensitivity, pad+USB together, hotplug without stuck
  inputs, Escape pause, direct typing and Touchpad IME fallback, USB input on
  versions other than 26.1, and cursor-scale checks on remaining families.
  Remaining Experimental shader versions (for example `1.16.5`, `1.18.2`,
  `1.19.4`, `1.20.5`, `1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.10` and
  `26.4.1` profile-switch behavior) still need testing with light packs.
  Optional follow-up: investigate the 26.4.1 OpenGL BSL profile-switch OOM
  (`nir_variable_clone`, see Shaders troubleshooting); the 26.4.1 default
  Vulkan launch remains unchanged. Launcher menus remain pad-only (mouse
  pointer/hit-testing in Scene2D is a separate change). Other known items:
  optionally fold `--patch-module=jdk.net=/data/tessel/jdkpatch` into
  `mc_launch.cpp`/package while clearing remote `jvm_extra.txt` to avoid
  duplicate options (keep the `--patch-module=java.base=/data/tessel/jdkpatch/base`
  and `jdk.net` patches); Microsoft sign-in doesn't work at the moment, so Play
  Offline is the way to play; higher resolutions use more GPU memory and may
  crash the Vulkan versions (see issues #3 and #6) - keep 1920x1080 as the
  default; launcher layout/readability can still be refined in future
  releases; controller mapping can be tuned only if requested.

**Critical invariants (do not regress):**

- **Never claim hardware success until the user confirms it on the PS4.** The
  current hardware target is PS4 Slim FW 9.00, GoldHEN 2.4b18.14; assume GoldHEN
  and do not do kernel/exploit work. Ask before anything that could brick the
  console or lose user data. `kernel.bin` is user-supplied and never analyzed or
  patched.
- **PS4 `stat()` ABI rule:** never read `st_size` (the OpenOrbis layout reads
  `st_blocks`); measure regular files with seek/tell (`tessel_file_size`); mask
  `st_mode` to its low 16 bits (`tessel_stat_mode_bits`/`tessel_stat_mode`);
  never call OpenOrbis `lstat()` (its stub `fstatat()` returns `ENOSYS`) — use
  `tessel_lstat_mode()` in `src/fs_util.h`; never rely on `st_mtime`.
- **IME rule:** keep the default PS4 system IME dialog, never a custom-drawn
  keyboard unless the user explicitly asks. Package `param.sfo` must keep
  **`ATTRIBUTE = 2`** (`enter_button_cross`): **Package `param.sfo ATTRIBUTE=2`
  is required for Cross=Enter in the common dialog**; with `0` the common dialog
  can fall back to console-region defaults and reverse Cross/Circle on text
  entry.
- **PKG hash note:** package hashes can differ between rebuilds of the same
  source because of PKG container metadata. The released file is the
  hardware-tested build; an identical extracted-content check is what proves a
  rebuild matches (outer hash differs only from PKG metadata).
- **Theme rule:** `src/tessel_theme.h` is the **single theme palette file** for
  launcher colours.
- **Native/IME rebuild rule:** rebuild/relink `libSDL3.so` whenever
  `native/src/sdl3_shim.c`, `sdl_stubs.c`, `libSceImeDialog`/IME glue or related
  shim code changes; a stale object caused a stuck-at-center cursor before.
- **Legal/account rules:** legitimate Microsoft account owning Minecraft: Java
  Edition for online Play; download game files only from Mojang official
  servers; never bundle game files; no DRM/ownership-check bypasses or
  unlicensed code/binaries; keep tokens/client secrets out of logs and source
  (`client_id` lives on the console in `/data/tessel/settings.cfg`, never in
  the repo); do not change host network configuration (`nmcli` etc.).

## Build and deploy

### Build and host checks

```sh
export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain
make               # builds eboot.bin + IV0000-TESS00001_00-TESSEL0000000000.pkg
make test          # host-side launcher/helper self-checks (includes check-version/CI)
make check-version # VERSION consistency across Makefile/docs/tests
```

- Do **not** use `make -j` for the PS4 package build; host tests are fine
  serially.
- `tools/check_version.py` checks the Makefile `VERSION` against the
  `src/mc_launch.cpp`/`src/launcher_ui.h` fallbacks, the
  `tests/mc_launch_test.cpp` expectation and the explicit current-version
  markers in `README.md`, `docs/RELEASES.md`, `HANDOFF.md` and
  `native/README.md`, and checks that the `docs/VERSIONS.md` hardware-confirmed
  list matches `MC_CONFIRMED_VERSIONS`. Historical
  release notes must stay in non-matching form (for example
  `**1.08 release:**` or `**1.10 release (historical):**`).
- `.github/workflows/host-tests.yml` runs on push, pull request and manual
  dispatch (Ubuntu, read-only `contents` permission, concurrency cancel,
  15-minute timeout, installs clang if missing) and runs `make test` and
  `python3 tools/check_version.py`.
- Launcher build:
  `OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain make`.
- Verified commands:
  - Host tests: `make test` (green on `main` for the current release and
    covered by `tests/version_check_test.py`/`tools/check_version.py`).
  - Version check: `python3 tools/check_version.py` or `make check-version`.
  - Console FTP: `curl --ftp-create-dirs -T file ftp://<PS4_IP>:2121/data/.../`.
  - Rebuild `libSDL3`: compile `native/src/sdl3_shim.c` with the documented
    clang flags to `~/ps4/build-tessel/sdl/sdl3_shim.o.new`, run
    `bash .work/link_sdl.sh` (or the equivalent objects/archives/Sce libs in
    `native/README.md`), then upload the patched PRX to
    `/data/tessel/natives/libSDL3.so`.
  - Rebuild `libvulkan`: `ninja -C ~/ps4/src/mesa-ps4/build-orbis
    src/amd/vulkan/libvulkan_radeon.a`, compile `vulkan_shim.c` to
    `.work/opencode/vkbuild/vulkan_shim.o`, run `bash .work/opencode/vkbuild/link_vulkan.sh`,
    upload `libvulkan.prx` to `/data/tessel/natives/libvulkan.so.1`.
- Host test coverage (`make test`) includes: auth codec/refresh; HTTP policy
  incl. Fabric allowlist and dedicated GitHub update allowlist; async jobs;
  relaunch; install marker/fsync/negative cache/background SHA-1
  verify/cancel/epoch/legacy migration/download retry; `fs_util` stat/temp;
  runtime/natives sync incl. GLFW sets/readiness and 3.3.2 freetype;
  diagnostics/native parser parity; OpenAL host 3D/API self-check; loading
  screen; text UTF-8; Fabric codec; Fabric API metadata/version/URL checks;
  profiles/RAM/JVM/rename/delete/play stats/tombstones/profile colors; What's
  new notes/state/decision table; background GitHub update checker
  parsing/allowlist/settings/worker states; confirmed-version
  list/status labels/experimental warnings; settings backup
  allowlist/roundtrip/rollback incl. `profile.color`; screenshots list/fit;
  resource packs list/options toggle/backup; crash report redaction/load/marker
  plus bounded prefilled GitHub issue URL/title/body encoding/path-email-IP
  scrubbing; world level parser; worlds listing/v2 hash
  manifest/sidecar/verify/safety backups/legacy warning/free-space parser;
  background world manager stages/progress/cancel/stop; real-metadata version
  compatibility sweep (57 entries/23 JSONs) and GLFW classification/directories;
  plan-aware options backend; controls/launch; version +
  README-confirmed-list consistency + CI workflow; musl `__libc`/`__lock` ABI
  (skips without toolchain); runtime bundle tool; embedded exit-hook class;
  `tests/native_ime_trigger_test.py` menu click/Touchpad IME trigger;
  `tests/native_glfw341_test.py` GLFW 3.4.1 IME/preedit/GLFWVulkan wiring;
  Round 8/9/10 additions (LWJGL2 compat checks, profile permissions, Modrinth
  codec/manifest/source, SHA-512, Sodium + Iris policy/source, QR privacy,
  crash issue redaction and theme contrast).

### Environment paths

- Repo: `~/Desktop/ps4mc2`.
- Host native build directory: `~/ps4/build-tessel` (objects/ELFs/PRXs;
  `sdl/`, `core/`, `sdl/inc/` host SDL3 headers; host OpenAL/FreeType/shaderc/
  spirv-cross/JNA artifacts).
- Toolchain: `~/ps4/OpenOrbis/PS4Toolchain` (OpenOrbis v0.5.4).
- orbis-compat: `~/ps4/src/orbis-compat` (prebuilt `build/`).
- Mesa PS4: `~/ps4/src/mesa-ps4` with `build-orbis/`.
- LWJGL 3.4.3 source: `~/ps4/src/lwjgl3`; LWJGL 2.9.3 source (external, for
  the 2.9.x bridge build): `~/ps4/src/lwjgl2`; 3.4.1 build work dir:
  `.work/lwjgl341/` (`build.sh`, `BUILD_NOTES.md`).
- OpenOrbis kit TLS link script: `~/ps4/src/opk/cmake/orbis-tls.ld`.
- Local analysis extracts are in `.local/opencode` (gitignored); scratch work is
  in `.work` (gitignored; use this instead of `/tmp`).
- PS4 FTP: `<PS4_IP>:2121`, anonymous. Root is `/`; package dir
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg`; runtime data
  `/data/tessel/`. Use `curl --ftp-create-dirs -T file ftp://...`. Do not
  change host network settings (`nmcli`) for this.
- Console install: **Debug Settings → Game → Package Installer → Package Source
  `hdd:/data/pkg/`**, select the package and install, then launch `TESSEL` from
  the home screen. Verify user-facing native uploads via FTP readback/SHA-256.

### Packaging and caching

- `create-gp4` packs the package from `assets/`; staged PRXs stay **flat** in
  `assets/` (the OpenOrbis `create-gp4` CLI does not auto-create new
  subdirectories). No PRX binaries/assets are tracked in git; deployed PRXs are
  staged locally under `assets/` before `make`.
- From 1.05 onward the package bundles the owned native PRX shims and the
  launcher copies/updates them into `/data/tessel/natives*` on first launch or
  package-version change (`src/natives_sync.cpp`, stamp
  `.tessel_natives_version`). Package 1.06+ also bundles the Orbis OpenJDK 25
  runtime + jdkpatch as `assets/jre-runtime.bundle` (generated with
  `tools/make_runtime_bundle.py`), extracted by `src/runtime_sync.cpp` to
  `/data/tessel/jre/25` and `/data/tessel/jdkpatch` (stamp
  `.tessel_runtime_version`), creating `/data/tessel/jvm_extra.txt` if missing.
  `runtime_sync_bundle()` treats the four JDK patch classes (three project-owned and the OpenJDK-derived `MulticastSocket`)
  (`jdkpatch/jdk/net/BsdSocketOptions.class`,
  `jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class`,
  `jdkpatch/base/java/net/MulticastSocket.class`, and
  `jdkpatch/desktop/sun/font/PlatformFontInfo.class`) as critical, so an older
  extracted tree re-extracts the updated bundle even at the same package
  version. The current bundle is `63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`
  (292 entries; adds `jdkpatch/base/java/net/MulticastSocket.class`, SHA-256
  `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`, source
  `java/java/net/MulticastSocket.java` (OpenJDK-derived GPLv2+CE), SHA-256
  `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`).
- `natives_sync_bundle()` treats the GLFW sets and LWJGL 2.9.x set as additive
  optional sets: each is copied only when all unique probe assets are present
  in `/app0/assets/`; an absent optional set is skipped cleanly and a partially
  staged set fails loudly. Modern SDL3 and legacy 3.2.2 remain required.
  `natives_set_ready()` verifies every destination file for the selected plan;
  the launcher refuses to launch/download `client.jar` if the set is incomplete.
  Same-version sync content-verifies all mapped files by size + direct byte
  compare in `natives_sync.cpp` (required modern/legacy, optional GLFW/LWJGL2
  sets, and small shared PRXs), so a same-version rebuilt PRX hotfix replaces a
  stale installed copy; large modern/legacy PRXs were historically
  stamp-skipped. The production launcher passes a build-time fingerprint of
  all bundled native assets (`build/native_manifest.h`) plus records each
  destination file size in `.tessel_natives_version`: a matching stamp makes
  steady-state startup skip re-reading the ~150 MiB staged PRX set, while a
  rebuilt package (new fingerprint) or missing/size-changed destination still
  triggers full content verification. The first launch after upgrading from an
  old version-only stamp runs the one-time content check and writes the new
  stamp. Profile-permission migration skips already-compliant files and
  tolerates non-owned FTP-uploaded 0777 files so its one-time stamp is actually
  written instead of rescanning every launch.
- **PKG hash note:** package hashes can differ between rebuilds of the same
  source because of PKG container metadata; the released file is the
  hardware-tested build. For recent releases a fresh build was extracted and
  verified byte-identical to the released package across all extracted files;
  the outer PST/package hash differs only from PKG metadata. Keep exact
  released copies under `.work/v1.1x_release_new.pkg` and match FTP readback
  SHA-256 when uploading.
- Release package filenames are always
  `IV0000-TESS00001_00-TESSEL0000000000.pkg`; check `param.sfo`
  `APP_VER`/`VERSION` and `ATTRIBUTE = 2` (see IME rule above).
- Console native PRXs live in `/data/tessel/natives/` and can be updated via
  FTP without reinstalling the package, but note that same-version content
  verification may re-replace stale copies on next launch; reinstall the
  package when a packaged asset changes.

### Native PRX build recipes

All PRX links use the Orbis TLS linker script and relocation patch:

```sh
export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain
TC=$OO_PS4_TOOLCHAIN
# link with: --target=x86_64-pc-freebsd12-elf --sysroot=$TC -nostdlib
#   -fuse-ld=lld -shared -Wl,-m,elf_x86_64
#   -Wl,--script=$HOME/ps4/src/opk/cmake/orbis-tls.ld
#   -Wl,-Bsymbolic -Wl,--eh-frame-hdr -Wl,--no-rosegment -Wl,--allow-multiple-definition
python3 native/patch_tls_relocs.py <out.elf>
"$TC/bin/linux/create-fself" -in=<out.elf> -out=<out.oelf> --lib=<out.prx>
```

- Remove stale `.elf/.oelf/.prx` before `create-fself`.
  `native/patch_tls_relocs.py` patches `R_X86_64_DTPMOD64` relocations to
  `NONE`, rejects unsupported TLS relocations and rewrites atomically.
- `native/src/orbis_tls.c` gives each thread a 16 KiB zeroed block for PRX TLS,
  128 recyclable slots keyed by Orbis thread id with an Orbis pthread key
  destructor + generation token (late destructors cannot free reused slots;
  fallback block if key setup fails or all slots busy); offsets >=
  `TLS_BLOCK_SIZE` (16 KiB) clamp to 0. Increase `TLS_BLOCK_SIZE` if Mesa
  `PT_TLS` exceeds it.
- Orbis PRX link recipe: link with `--script orbis-tls.ld`, `-Bsymbolic`,
  `--eh-frame-hdr`, `--no-rosegment`, `--allow-multiple-definition`; patch
  `R_X86_64_DTPMOD64` to `NONE` with `native/patch_tls_relocs.py` and run
  `create-fself -in=x.elf -out=x.oelf --lib=x.prx` (remove stale outputs first;
  export `OO_PS4_TOOLCHAIN`).
- `native/src/orbis_contract.c` enables musl locking from an init-array
  constructor by writing `__libc + 0x0c` (`threads_minus_1`, named constant
  `TESSEL_MUSL_LIBC_THREADS_MINUS_1_OFFSET = 0x0c`); `tests/musl_libc_abi.py`
  checks OpenOrbis `libc.a` `__libc` size `0x70` and `__lock`'s PC32 relocation
  target `0x0c` (skips cleanly when toolchain/binutils unavailable). Exports
  the Orbis JDK child-PRX contract: `orbis_set_debug_log`,
  `orbis_configure_runtime_v2`, `orbis_run_initializers`, plus `JNI_OnLoad`
  where applicable.
- `libSDL3.so`: compile `native/src/sdl3_shim.c` with
  `clang --target=x86_64-pc-freebsd12-elf --sysroot=$TC -fPIC -funwind-tables -O2`
  and include dirs `~/ps4/build-tessel/sdl/inc` (host SDL3 3.4.22 headers),
  `~/ps4/src/mesa-ps4/include` (EGL headers), repo `orbis-compat/include`,
  `-isystem $TC/include`. Compile `native/src/sdl_stubs.c` with the same flags
  at `-O0` matching its original object. Compile `native/src/realloc_safe.c`
  with the same target flags and link with `-Wl,--wrap=realloc`; it routes
  chunks at/above 192 KiB through `malloc` + bounded `min(old,new)` copy +
  `free` (avoiding the OpenOrbis musl mmap-shrink overflow), while smaller heap
  chunks use musl's normal in-place `realloc`.
- `libSDL3.so` link (`native/README.md` and host `.work/link_sdl.sh`; recreate
  if missing) combines `sdl3_shim.o.new`, `sdl_stubs.o`, `realloc_safe.o`,
  `orbis_tls.o.new`, `orbis_contract.o`, orbis-compat `crtlib.o`,
  `-Wl,--wrap=realloc`, Mesa static archives (`libaddrlib.a`, `libamd_common.a`,
  `libEGL.a`, `libzink.a`, `libdri.a`, `libgallium-26.3.0-devel.a`, `libswdri.a`,
  `libzinkwinsys.a`, `libGLESv1_CM.a`, `libGLESv2.a`, `libglapi.a`,
  `libmesa_sse41.a`, `libz.a`, `liborbis-compat.a`), `--whole-archive
  libvulkan_radeon.a --no-whole-archive`, and Sce libs `-L$TC/lib -lc -lc++
  -lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut -lScePad
  -lSceUserService -lSceImeDialog -lSceIme -lSceCommonDialog -lSceSysmodule
  -lSceSystemService`.
- `libSDL3` reuses the already-loaded `libvulkan.so.1` module (found via
  `sceKernelGetModuleList`), resolves `vkGetInstanceProcAddr` and
  `tessel_vk_cursor_state`, and creates a headless surface via
  `vkCreateHeadlessSurfaceEXT`. LWJGL loads `libSDL3.so` etc. from
  `-Dorg.lwjgl.librarypath=/data/tessel/natives`. SDL3 ABI matches host SDL3
  3.4.22 headers; `sdl_stubs.c` covers the full LWJGL SDL symbol set.
- `libvulkan.so.1`: link `vulkan_shim.o`, `orbis_tls.o.new`,
  `orbis_contract.o`, compat `crtlib.o`, Mesa
  `libaddrlib.a`/`libamd_common.a`/`libz.a`/`liborbis-compat.a`,
  `--whole-archive libvulkan_radeon.a --no-whole-archive` and Sce libs (`-lc
  -lc++ -lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut -lScePad
  -lSceUserService`), patch TLS relocs, `create-fself`; see host
  `.work/opencode/vkbuild/link_vulkan.sh`. `vulkan_shim.c` provides loader-style
  `vkEnumerateInstanceLayerProperties` (0 layers, `VK_SUCCESS`), enables Mesa
  logs, and wraps present/submit diagnostics. LWJGL's
  `VK.getInstanceProcAddr` and SDL's Vulkan bridge share the already-loaded
  module.
- Other modern PRXs (`liblwjgl.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`,
  `liblwjgl_vma.so`, `libopenal.so`, `libfreetype.so`, `libshaderc.so`,
  `libspirv-cross.so`, `libjnidispatch.so`, `libGL.so.1`) are built in
  `~/ps4/build-tessel` from repo-local `native/src` sources and host external
  libraries (LWJGL source, FreeType, Shaderc, SPIRV-Cross, etc.), then uploaded
  to `/data/tessel/natives/` with `.so`/`.so.1` names. See the source map in
  `native/README.md` and the PRX table below.
- Legacy LWJGL 3.2.2 set (`natives-lwjgl/3.2.2/`): built from a `lwjgl3` 3.2.2
  source checkout plus dyncall 1.x with the same clang flags; `lwjgl_glue.o`
  is linked into `liblwjgl322.so`; `native/src/glfw_shim.c` is built as
  `libglfw322.so` (resolves SDL3 symbols at runtime from
  `/data/tessel/natives/libSDL3.so`).
- GLFW sets: `libglfw340.so` is built from `native/src/glfw_shim.c` with
  `-DTESSEL_GLFW_EXTENDED`; `libglfw341.so` with `-DTESSEL_GLFW_341` (implies
  extended; reports 3.4.1; mandatory LWJGL 3.4.1 IME/preedit ABI + real
  GLFWVulkan wrappers). `liblwjgl_tinyfd33.so` is built from
  `native/src/tinyfd_shim.c` with `-DTESSEL_TINYFD_33` and is compatible with
  3.4.1. Do not rebuild legacy `libglfw322.so`/`liblwjgl_tinyfd322.so` with
  those macros when preserving the 1.10/1.11 legacy ABI.
- LWJGL cores/opengl/stb for 3.1.6/3.2.1/3.3.1/3.3.2/3.3.3/3.4.1 are built
  externally from the corresponding LWJGL source tags with the project's
  `lwjgl_glue.c`/dyncall or libffi setup (see `THIRD_PARTY_NOTICES.md`).
  3.1.6 compiles `native/src/lwjgl316_threadlocal.c` in place of the stock
  JVMTI-dependent `ThreadLocalUtil` source; 3.4.1 uses libffi 3.5.2 built
  against 3.4.1 bundled headers (no dyncall). Reproducible 3.4.1 scripts live
  in `.work/lwjgl341/build.sh`/`BUILD_NOTES.md`; `libglfw341.so` recipe in
  Round 7 history / `native/README.md` uses the Orbis clang flags plus
  `-D__PS4__ -DPS4 -D__ORBIS__ -D_BSD_SOURCE=1 -D_FILE_OFFSET_BITS=64
  -I.work/glfwbuild/include -isystem ~/ps4/build-tessel/sdl/inc` and
  `-DTESSEL_GLFW_341`, links `orbis_tls.o`/`orbis_contract.o`, orbis-compat
  `build/crt/crtlib.o`, `-L$TC/lib -lc -lkernel`, patches TLS relocs and runs
  `create-fself`.
- LWJGL 2.9.x set: external LWJGL `lwjgl2.9.3` source at `~/ps4/src/lwjgl2`
  (not vendored) emits the GL/AL JNI wrappers (BSD-3 attribution in
  `THIRD_PARTY_NOTICES.md`), linked with `native/src/lwjgl2_shim.c`,
  `native/src/lwjgl2_al.c`, current `orbis_contract.c`/`orbis_tls.c`, compat
  `crtlib.o`, TLS reloc patch and `create-fself` into `assets/liblwjgl2.so`;
  `assets/tessel-lwjgl2-compat.jar` is the owned Java platform layer.
- `native/src/lwjgl_glue.c` overrides
  `SharedLibraryUtil.getLibraryPath` with a handle/path registry and
  refcounted `dlopen`/`dlclose`, avoiding Orbis libc
  `dl_iterate_phdr(NULL auxv)` crashes.
- JNA: `jnidispatch.c` returns JNA version `"7.0.4"`; `sizeof` table pointer 8,
  long 8, wchar 4, size_t 8, bool 1, long double 16; `getLastError` etc.
- **External Mesa tree:** `~/ps4/src/mesa-ps4` has local orbis/WSI patches
  separate from this repo (including `src/vulkan/wsi/wsi_orbis.c` at
  `~/ps4/src/mesa-ps4/src/vulkan/wsi/`, `src/amd/common/ac_orbis_drm.c`,
  `src/util/xmlconfig.c`, and Round 9 Mesa NIR fixes/serializer
  repair/GFX6/7 SMEM clamp; patches saved under `.work/opencode/`). Keep them in
  sync when relinking `libvulkan`/`libSDL3`. `wsi_orbis.c` scan-out path: `tessel_vk_cursor_state(x,y,visible)` exported
  from `libvulkan`; software cursor rasterised into the linear scan-out image;
  CPU-drawn overlays must `clflush`/`sfence` touched cache lines before flip
  (scan-out memory is cached ONION memory; otherwise stale rows/stripes).
  `ac_orbis_drm.c` splits flattened DCB streams at packet boundaries into
  multiple 256-byte-aligned entries under Sony's `0x3ffffc` byte limit (4 ×
  32 MiB staging slots, 128 MiB private slice); preserves the VRAM/visible +
  GTT pool split and `ORBIS_MEM_CENSUS=1` logging.
- WSI calls `sceGnmSubmitDone()` once per present by default (after GPU-idle
  wait) because the PS4 driver expects it from a GPU-using app; without it
  closing from the PS button could end in `CE-34878-0`. `ORBIS_SUBMIT_DONE=0`
  is a debug-only opt-out.

### Legal/source constraints

Own code only. Do not copy or rely on unlicensed code/binaries (CyreneLauncher,
mesa-orbis, lwjgl-orbis, openal-soft-orbis, sdl-orbis, orbis-runtime-support).
Verified external licenses: OpenOrbis toolchain `LICENSE`/README are GPL-3.0
(accompanying LLVM binaries Apache-2.0); orbis-compat MIT except
`include/sys/ioccom.h` (BSD-3-Clause); orbis-porting-kit MIT except
`cmake/orbis-tls.ld` (GPL-3.0-only per its LICENSE); Mesa mostly MIT with
per-file SPDX and varied `licenses/`; LWJGL BSD-3-Clause; SDL3 zlib; libffi
MIT-style; shaderc/SPIRV-Cross Apache-2.0; FreeType FTL/GPLv2+; Orbis OpenJDK
GPLv2+CE. Keep licenses/attribution in sync with `LEGAL.md` and
`THIRD_PARTY_NOTICES.md`. Makefile builds graphics from `$(COMMONDIR)` and the
broken `third_party/graphics.{cpp,h}` symlinks were removed; removed tracked
build log and dead/unbuilt legacy files; fresh offline profile identity is
unique `Player_<random>` + RFC 4122 v4 UUID (existing profiles/UUIDs/worlds
preserved; rename keeps the UUID; `OfflinePlayer` remains only the offline
rename fallback/display fallback, not a shared saved identity).
`THIRD_PARTY_NOTICES.md`/`LEGAL.md` also cover Modrinth, Sodium, Iris and
OptiFine names/services. Published local source patches (`BsdSocketOptions.java`,
OpenJDK-derived `java/java/net/MulticastSocket.java` (GPLv2+CE) SHA-256
`b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`, local
Mesa Orbis patch diff, `orbis-tls.ld` and its license), exact upstream
OpenJDK/OpenOrbis source locations, and the written offer for external source
trees live in `docs/source-offer/` and `LEGAL.md`. Online-mode servers still
reject offline identities; no account/session/signature checks are patched and
no mods are added.

## Runtime data paths

All console runtime paths are under **`/data/tessel/`** (the old `/data/ps4mc`
path no longer exists; the 1.06 transition details are in
[Round 1 history](docs/history/round-1.md)). Key paths:

| Path | Purpose |
| --- | --- |
| `/data/tessel/natives/` | Modern native PRXs (`libSDL3.so`, `libvulkan.so.1`, `liblwjgl*.so`, `libopenal.so`, `libGL.so.1`, `libjnidispatch.so`, `libfreetype.so`, `libshaderc.so`, `libspirv-cross.so`) |
| `/data/tessel/natives-lwjgl/3.2.2/` | Legacy exact LWJGL 3.2.2 set (1.16.5/1.18.2 plus other 3.2.2 clients) |
| `/data/tessel/natives-lwjgl/{3.1.6,3.2.1,3.3.1,3.3.2,3.3.3,3.4.1}/` | Optional GLFW native sets (confirmed/Experimental families) |
| `/data/tessel/natives-lwjgl/2.9.x/` | Optional LWJGL 2.9.x set (`liblwjgl64.so`, `liblwjgl.so`, `tessel-lwjgl2-compat.jar`, shared `libopenal.so`/`libjnidispatch.so`); reuses `/data/tessel/natives/libSDL3.so` |
| `/data/tessel/jre/25/` | Orbis OpenJDK 25 runtime (`lib/server/libjvm.prx`) |
| `/data/tessel/jdkpatch/` | `jdk.net.BsdSocketOptions` patch class (`jdk/net/BsdSocketOptions.class`, SHA-256 `583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`); `jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class` for SRV DNS; `jdkpatch/base/java/net/MulticastSocket.class` (SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`; source `java/java/net/MulticastSocket.java` (OpenJDK-derived GPLv2+CE), SHA-256 `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`) for LAN multicast discovery; `jdkpatch/desktop/sun/font/PlatformFontInfo.class` (SHA-256 `adce0386a87f6a96108bac9bc50a068abc5c04419a46c6a45ab5e402c1c4a261`) loaded only by pre-1.6 launches via `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop` for AWT font rendering |
| `/data/tessel/dns.conf` | Primary/secondary DNS servers written from `sceNetCtlGetInfo` for the JDK DNS patch |
| `/data/tessel/jvm_extra.txt` | Extra JVM options, currently carrying `--patch-module=jdk.net=/data/tessel/jdkpatch` (and ensured patch-module lines by `runtime_sync_bundle()`) |
| `/data/tessel/versions/<id>/` | Verified Minecraft files and `.tessel-installed` marker (marker written only after full SHA-1/size verification; includes fsync) |
| `/data/tessel/assets/` and `/data/tessel/assets/virtual/legacy/<key>` | Verified game assets; 1.6.4 `legacy` virtual index materialized tree |
| `/data/tessel/fabric/<mc>/<loader>/` | Fabric profile metadata/libraries installed from official Fabric/Mojang hosts |
| `/data/tessel/game/` | Default 26.4.1 profile game folder |
| `/data/tessel/games/<profile>/` | Other profile game folders (`saves/`, `screenshots/`, `mods/`, `resourcepacks/`, `shaderpacks/`, `config/`, `logs/`, `options.txt`, `options.txt.bak`, `.tessel-modrinth.json`) |
| `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/` | World backups `{world,manifest.txt,files.sha1}` (v2 hashed manifests and automatic safety backups; legacy v1 listable/restorable with warning) |
| `/data/tessel/tmp/`, `tmp/jna`, `tmp/lwjgl`, `tmp/netty`, `tmp/lwjgl2-unsealed/` | Runtime temp dirs tightened to mode `0700`; unsealed derived LWJGL2 classpath copies under `tmp/lwjgl2-unsealed/`; downloads use `.part` resume files |
| `/data/tessel/launch_profiles.cfg` | Profiles, active profile, per-profile RAM/resolution/JVM args/play stats/colors/Fabric fields, `noauto=` tombstones |
| `/data/tessel/controls.cfg` | Controller/input settings (incl. `ime_chat_confirm=0` default off, `mouse_keyboard=0` default off, `mouse_sensitivity=normal`) plus explicit-only per-profile remap overrides `menu_*`/`game_*` (omitted for defaults) |
| `/data/tessel/profiles/default_offline.json` | Local offline profile identity; fresh files get unique `Player_<random>` + v4 UUID, existing files/UUIDs/worlds are never rewritten by upgrades |
| `/data/tessel/diagnostics.cfg` | Diagnostic logging toggle (`verbose_logs=0/1`) |
| `/data/tessel/update_check.cfg` | Quiet startup update-check setting (`quiet_check=0/1`) |
| `/data/tessel/whats_new.cfg` | Seen release-notes version (`last_seen_version=<version>`) |
| `/data/tessel/settings_backup.cfg` | Exported launcher settings (controls/diagnostics/profiles only; no account/tokens/client_id/worlds/screenshots) |
| `/data/tessel/account.json` | Saved account and refresh token (mode `0600`, never logged; atomic unique temp + `fchmod` + `fsync` + rename + parent-dir fsync) |
| `/data/tessel/settings.cfg` | Microsoft Entra public client ID (console-only, never in repo) |
| `/data/tessel/last_launch.cfg` | Atomic 0644 launch-outcome marker for crash detection (no secrets) |
| `/data/tessel/launch_env.cfg` | Per-launch native shim settings written by the launcher (`TESSEL_DEFAULT_RESOLUTION`, `ORBIS_EGL_MODE`, `TESSEL_SDL_WINDOW_SIZE`, Modern-SDL `TESSEL_SDL_RESOLUTION_MODES`); each PRX applies it to its own static-musl `environ` because launcher `setenv()` is not shared across images |
| `/data/tessel/.tessel_profile_perms_version` | One-time profile-permission migration stamp (Round 9) |
| `/data/tessel/.tessel_runtime_version` / `.tessel_natives_version` | Runtime/native sync stamps |
| `/data/tessel/runtime_env.cfg` | Optional debug override (for example `ORBIS_ARENA_MIB=1536`, `ORBIS_MEM_CENSUS=1`, `ORBIS_DUMP_SHADERS=1`, `mesa_glthread=false`, `GALLIUM_THREAD=0`, `ZINK_DEBUG=nobgc,noopt`, `MESA_SHADER_CACHE_DISABLE=true`); remove/rename before normal launch if debugging shaders |
| `/data/tessel/jvm_native_debug` | Opt-in JVM native trace (`jvm-native.log`); `native/src/orbis_crashlog.c` is unbuilt legacy source, so `crashlog_enable`/`crash.log` are inactive |
| `/data/tessel/launcher.log`, `sdl.log`, `mesa.log`, `java.log`, `jvm_stderr.log`, `vk_shim.log`, `gl.log`, `gc.log`, `glfw.log`, `dlopen.log`, `openal.log`, `jit.log`, `jvm-native.log` | Logs; `launcher.log`, `java.log` and `jvm_stderr.log` append, verbose native logs are off by default via `diagnostics.cfg`; log files mode `0644` |
| `/data/tessel_new_backup/` | Historical transition backup (no longer active; details in Round 1 history) |
| `/data/pkg/` | Package upload/install source directory (`hdd:/data/pkg/`) |

**PS4 file/stat ABI rule (hard-won):**

- **Never use `st_size`** — the OpenOrbis `struct stat` layout is ABI-unsafe and
  reads `st_blocks`; measure regular files via seek/tell with
  `tessel_file_size()` in `src/fs_util.h`.
- **Mask `st_mode` with the low 16 bits** (`tessel_stat_mode_bits()` /
  `tessel_stat_mode()`) before `S_ISREG`/permission checks — the PS4 kernel mode
  word can carry `st_nlink` in the high bits.
- **Do not call OpenOrbis `lstat()`** — it forwards to a stub `fstatat()`
  returning `ENOSYS`; use `tessel_lstat_mode()` (`open(O_NOFOLLOW|O_NONBLOCK)`
  for symlink detection plus `stat()`). Never use `st_mtime`.
- Atomic config/marker/stamp writes use `tessel_open_atomic_temp()`: unique
  `<final>.tmp.<pid>.<seq>` names, `O_CREAT|O_EXCL|O_NOFOLLOW`, pre-write
  `fchmod`, then caller `fsync`/`rename`/cleanup; never reuse a fixed `.tmp`.
  `mc_install` marker writes fsync temp then best-effort parent-dir fsync.
  Failed legacy migration checks are cached per session by root+version
  (cleared on marker write/remove).
- Download partials use `.part` files with validated `Content-Range` resume
  (206 range/total/length, append resume, restart on 416); incomplete resumable
  `.part` files are retained. Orphaned legacy `.tmp` and unique
  `.tmp.<pid>.<seq>` files are swept from versions/assets/libraries on
  download/install start; `.part` files are kept and the sweep never reads PS4
  `st_mtime`.
- Runtime temp dirs `tmp`, `tmp/jna`, `tmp/lwjgl`, `tmp/netty` are created/
  tightened to `0700`.
- Profile game folders/subfolders enforce `0777` and launcher-created files
  `0666` with lexical containment, component-wise `tessel_lstat_mode()` checks,
  `O_NOFOLLOW` fds/`fchmod` and no raw `stat`/`st_size`/`lstat()`
  (`src/profile_perms.{cpp,h}`; one-time migration stamp; Minecraft
  `Main.main` runs under scoped `umask(0)`). Account/settings/config/tmp/
  natives/libraries/versions are untouched by that policy.
- Logs use mode `0644`; `account.json` `0600`; `settings_backup.cfg` 0644
  atomic, 64 KiB text / 512-byte line caps; crash/latest-log inputs bounded
  (256 KiB latest-log tail, 512 KiB crash report, 240 lines at 200 chars) and
  never read `account.json`, `settings.cfg`, `launcher.log` or `java.log`.
- Free-space probing on PS4 uses raw syscall instructions in
  `src/disk_space.{cpp,h}` (`fstatfs` 397, `getfsstat` 395, `statfs` 396
  fallbacks; parses the documented 472-byte FreeBSD-9 statfs layout: `f_bsize`
  @16, `f_blocks` @32, `f_bavail` @48, all 64-bit little-endian) because
  OpenOrbis libc statvfs/statfs wrappers and `syscall()` are unusable; host
  builds use POSIX `statvfs`, unknown space warns but uses an ENOSPC-safe
  staged copy with 64 MiB reserve.
- `mc_install`/markers: `.tessel-installed` is written only after all required
  files verify (libraries/assets/client/index/log config forced through SHA-1 +
  exact size); background re-verification runs on a worker while idle; tamper
  removes marker unless superseded; legacy layouts verified/marked on pass;
  corrupt markers reported, never trusted or auto-repaired. UI fast path trusts
  only a valid marker. Download retries once on SHA-1 mismatch.
- **IME / launch path rule:** `-Dos.name=FreeBSD` must stay (LWJGL `Platform`
  only recognizes standard OS names); `--patch-module=jdk.net=/data/tessel/jdkpatch`
  + `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` must stay for
  `sun.nio.ch.Net`/multicast/multiplayer; the
  `--patch-module=java.base=/data/tessel/jdkpatch/base` patch covers both the
  SRV DNS resolver (`ResolverConfigurationImpl.class` + `/data/tessel/dns.conf`)
  and LAN multicast discovery (`java/net/MulticastSocket.class`, avoids Orbis
  `ENOPROTOOPT`) and must stay; no new launch flag or `preferIPv4Stack`
  property is added. The pre-1.6-only
  `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop`
  (`sun/font/PlatformFontInfo.class`) must stay for legacy AWT font drawing
  (`LegacyLaunch` keeps the pre-1.6 path isolated from confirmed launches).
  Do not patch account, session or signature checks or add mods for them;
  online-mode servers still reject offline identities.

## Hardware-confirmed behavior

- **Current hardware target:** PS4 Slim FW 9.00, GoldHEN 2.4b18.14. Hardware
  success is only claimed after user confirmation on PS4. Historical details of
  all confirmed runs and package hashes are in
  [`docs/history/`](docs/history/README.md).
- **v1.20 release:** Accounts sign-in-unavailable notice; Diagnostic logging
  of JVM processor/GC/JIT thread counts (F3 CPU 1x is cosmetic OSHI reporting;
  JVM sees 6 CPUs); optional default-off USB keyboard/mouse via public
  `libSceKeyboard`/`libSceMouse` sysmodules with per-source pad merge, direct
  typing, sensitivity setting and hotplug cleanup; software cursor scales with
  resolution (720p same on-screen size as 1080p). Round 12 rebuilt
  `libSDL3.so`, `libvulkan.so.1` and
  `libglfw322.so`/`libglfw340.so`/`libglfw341.so`; Round 13 relinked only
  `libspirv-cross.so` and adds expanded pinned Sodium + Iris versions, the
  opt-in 26.4.1 Experimental OpenGL backend, the explicit 1024 MB Shader RAM
  offer, and the clean shader-exit crash-report fix. **USB input status:** USB
  keyboard was tested on 26.1 only; the USB mouse has never been tested; USB
  input was not tested on other versions and is not marked hardware-confirmed.
  **Shader test status:** shader rendering was hardware-tested on 26.1, 1.20.1,
  1.21.1 and 26.4.1 (OpenGL opt-in); all other shader versions remain
  Experimental and untested. USB mouse, other version families, hotplug, the
  updated 720p cursor scale and remaining shader test versions still need PS4
  testing. Launcher menus stay pad-driven.
- **Current released feature set (v1.19):** 26.3 snapshots 1-3 and pre-1.6
  1.0-1.5.2, resolution changer, Scene2D text fix, and all prior rounds;
  previous v1.18 summary: issue #5 Sodium + Iris fixes
  (Modrinth environment parsing, detailed pin/hash errors, keeping an existing
  Fabric API jar), `THIRD_PARTY_NOTICES.md` update, 1.18 What's New, required
  `TESSEL_VERSION` at build time and complete Diagnostic logging file list;
  plus all v1.17 features (dark-green theme in `src/tessel_theme.h`, app-icon
  brand mark, crash/settings QR overlays, Microsoft device-code sign-in QR) and
  v1.16 features (profile folder permissions, Modrinth browser, optional
  Sodium + Iris, opt-in IME chat confirm mode, D-pad Left = Shift, shader
  stability) and prior rounds. See [Issue #5 / 1.18](docs/history/issue-5-1.18.md),
  [Round 10](docs/history/round-10.md), [Round 9](docs/history/round-9.md) and
  older history links below.
- **Confirmed Minecraft versions and native families** (matches
  `MC_CONFIRMED_VERSIONS` in `src/mc_version.cpp`):

| Family | Confirmed Minecraft versions | Native directory / behavior |
| --- | --- | --- |
| Modern SDL3 (LWJGL 3.4.x + `lwjgl-sdl`) | 26.4.1, 26.3 | `/data/tessel/natives/`; RenderPearl Vulkan / RADV path; `preferredGraphicsBackend:"vulkan"` default; 26.4.1 also supports opt-in Experimental `--graphicsBackend opengl` on the same set (EGL/zink via existing SDL3 GL shim) |
| Legacy LWJGL 3.2.2 (exact) | 1.16.5, 1.18.2 | `/data/tessel/natives-lwjgl/3.2.2/`; hardware-confirmed with `glXGetProcAddress` aliases and `libSDL3` |
| LWJGL 3.1.6 (GLFW) | 1.13.2, 1.14 Pre-Release 3 | `/data/tessel/natives-lwjgl/3.1.6/`; OpenGL backend; owned `lwjgl316_threadlocal.c` |
| LWJGL 3.2.1 (GLFW) | 1.14.2, 1.14.3-pre1 | `/data/tessel/natives-lwjgl/3.2.1/`; OpenGL backend |
| LWJGL 3.3.1 (GLFW) | 1.20.1, 1.19.4 | `/data/tessel/natives-lwjgl/3.3.1/`; OpenGL backend |
| LWJGL 3.3.2 (GLFW) | 1.20.4, 24w03a | `/data/tessel/natives-lwjgl/3.3.2/`; OpenGL backend; freetype mapped Round 6 |
| LWJGL 3.3.3 (GLFW) | 1.21.11, 1.20.5, 26.1-snapshot-7 | `/data/tessel/natives-lwjgl/3.3.3/`; OpenGL backend |
| LWJGL 3.4.1 (GLFW/GLFWVulkan) | 26.1, 26.2, 26.3-snapshot-1, 26.3-snapshot-2, 26.3-snapshot-3 | `/data/tessel/natives-lwjgl/3.4.1/`; 26.1 OpenGL, 26.2 and 26.3 snapshots Vulkan with `--graphicsBackend vulkan`; 26.3 snapshots confirmed in 1.19 |
| LWJGL 2.9.x (Experimental family, selected versions confirmed) | 1.0, 1.1, 1.2.5, 1.3.2, 1.4.7, 1.5.2, 1.6.4, 1.7.10, 1.12.2 | `/data/tessel/natives-lwjgl/2.9.x/`; legacy OpenGL over SDL3/zink fixed-function stack; pre-1.6 confirmed in 1.19 |

- **Experimental / Not supported:** Other numeric `1.6.4`–`1.12.2` releases and
  untested pre-1.6 releases `1.2.1`–`1.2.4`, `1.3.1`, `1.4.2`, `1.4.4`–`1.4.6`
  and `1.5.1` (owned `LegacyLaunch` applet launcher, offline singleplayer;
  legacy online auth/skins unsupported) map to `2.9.x` as **Experimental**
  until individually tested. **Not supported yet:** `1.6.1`/`1.6.2`,
  alpha/beta/weekly snapshots and pre-releases (including `1.5` snapshot), old
  LWJGL 3.1.2 snapshots, the LWJGL `3.3.6` outlier (`25w43a`), and unknown or
  ambiguous families.
  The launcher shows
  `Minecraft <version> is not supported yet (<reason>)` or
  `Minecraft <version> native files are missing - reinstall package`, refuses
  before downloading `client.jar`/without launching, and does not write a launch
  marker, open a crash report, or increment `play_count`. `26.3` snapshots that
  add unstaged `lwjgl-tinyfd`/`lwjgl-spng` modules remain a known native-set
  caveat (classify Experimental, not confirmed).
- **Version labels/warnings:** Versions page labels entries `Confirmed`,
  `Experimental` or `Not supported yet`; `Experimental: Minecraft <id> is not
  hardware-confirmed on PS4.` is shown in profile detail, Play panel, loading
  screen and launch logs/status for mapped-but-unconfirmed versions. Manifest
  metadata without cached version JSON uses a conservative estimate; cached
  version JSON classification is authoritative on launch/install.
- **Graphics / performance:** Native RenderPearl Vulkan via Mesa RADV/Orbis
  (`libvulkan.so.1`), VMA PRX and Mesa `wsi_orbis` zero-copy scan-out. In-world
  runs at the 60 FPS cap with fast clouds/filtering defaults; CPU load roughly
  1–1.5 cores in world vs 4–5 on the old GL/zink path. `options.txt` perf
  profile keeps `renderDistance:6`, `simulationDistance:5`, `maxFps:60`,
  Vsync, AO/clouds/leaves/fog/shadows/mipmaps; selects
  `preferredGraphicsBackend:"vulkan"` for modern SDL/legacy 3.2.2 and 26.2,
  `"opengl"` for GLFW plans and 26.1 (`version_id` chooses backend for the
  shared `MC_NATIVE_GLFW_341` plan). Missing `options.txt` is now created
  atomically by the launcher (fixes slow first launches); 26.2 launches also
  pass `--graphicsBackend vulkan`. `--width 1920 --height 1080` is appended
  when absent. Version-aware classpath construction omits LWJGL per-platform
  `*-natives-*.jar` entries so LWJGL 3.3+ loads the PS4 PRX from
  `org.lwjgl.librarypath` instead of extracting a Linux ELF into
  `/data/tessel/tmp/lwjgl`. Game args include offline/full profile fields,
  `--offlineDeveloperMode` in offline mode, and `--width 1920 --height 1080`.
- **Software cursor:** visible in menus/world via `tessel_vk_cursor_state`
  exported from `libvulkan`'s WSI; `orbis_draw_software_cursor` rasterises a
  smooth signed-distance arrow (white fill, dark outline, soft drop shadow)
  into CPU-mapped linear scan-out/swapchain image during present, and flushes
  the cursor bounding box with `clflush`/`sfence`; GL fallback in
  `sdl3_shim.c` draws the same vector shape as precomputed 1px spans.
- **IME / keyboard:** default PS4 system IME dialog (`sceImeDialogInit`,
  `ORBIS_TYPE_BASIC_LATIN`, `ORBIS_BUTTON_LABEL_DEFAULT`, UTF-16 (`uint16_t`
  buffer cast to `wchar_t*`), centered `(960,540)` with `ORBIS_H_CENTER`/`ORBIS_V_CENTER`,
  `sceCommonDialogInitialize`, sysmodules `ORBIS_SYSMODULE_LIBIME`/
  `IME_DIALOG`). `SDL_StartTextInput` waits for controller neutral, releases
  game input, hides the cursor and opens the dialog; `SDL_PollEvent`/
  `SDL_PumpEvents` poll `sceImeDialogGetStatus`; `ORBIS_DIALOG_OK` converts
  UTF-16 → UTF-8 and pushes `SDL_EVENT_TEXT_INPUT`; cancel/timeout/
  `SDL_StopTextInput` use `ForceClose`/`Term`. While the dialog is up the
  system intercepts pad input (`OrbisPadData.buttons` exposes `0x80000000`
  Intercepted and masks buttons); shim suppresses game input until neutral.
  `SDL_StartTextInput`/`StopTextInput`/`TextInputActive`/`ScreenKeyboardShown`/
  `StartTextInputWithProperties` are implemented in `sdl3_shim.c` (removed
  from `sdl_stubs.c`). **Package `param.sfo` must keep `ATTRIBUTE = 2`**
  (`enter_button_cross`): with `0` the common dialog fell back to
  Circle=Enter on this console even though `ENTER_BUTTON_ASSIGN=1`; with `2`,
  Cross enters/selects, Circle backs/cancels, R2 confirms. Editing existing
  fields opens prefilled via synthetic Ctrl+A/C copy into the shim clipboard;
  confirm replaces the old selection. Menu text-field click trigger (Round 6):
  modern GLFW clients use shape-aware standard cursor tokens and open IME on
  Cross click over an I-beam EditBox; older GLFW clients use the 30 ms
  Ctrl+A/C click probe in `sdl3_shim.c`; Touchpad in menu/cursor mode is manual
  fallback (`[sdl] menu touchpad -> StartTextInput`); in-world Touchpad stays
  `Tab`. Legacy chat/command `T`//`/` trigger opens IME. Opt-in
  `ime_chat_confirm=1` (Round 9) keeps chat open for suggestions with R3=Tab,
  D-pad Up/Down=arrows, R2=Enter; default off path unchanged.
- **JDK / JVM launch rules:** Orbis OpenJDK 25 at `/data/tessel/jre/25/`;
  `src/jvm_runner.cpp` loads `lib/server/libjvm.prx` and invokes
  `net.minecraft.client.main.Main`. JVM options include `-Dos.name=FreeBSD`,
  default `-Xmx768M` (hardware-validated; fresh-install 1024M OOM'd in 1.14 and
  was reverted; `PROFILE_RAM_DEFAULT` is 768), per-profile `ram_mb` (512–1536,
  presets 512/768/1024/1280/1536) and validated `jvm_args` (<=8 tokens, <=63
  chars, reserved heap/classpath/library/OS/module flags rejected; inserted
  before required options; Fabric appends profile mainClass/JVM args afterward),
  `CompressedClassSpaceSize=64m`, `ReservedCodeCacheSize=384m`,
  `MetaspaceSize=192m`, `-Dmax.bg.threads=3`, classpath (non-native jars +
  `client.jar`), native/tmp paths, `StackShadowPages=32`,
  `--sun-misc-unsafe-memory-access=allow` (Round 7/Java 25; prefix reserved),
  `--enable-native-access=ALL-UNNAMED`,
  `--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED`, GC log,
  brand/version (`-Dminecraft.launcher.version`; `-Dminecraft.launcher.version=1.14`
  in the 1.14 release, now from `TESSEL_VERSION`), and extra options from
  `/data/tessel/jvm_extra.txt` (currently `--patch-module`). DNS/SRV patch and
  `jdk.net` patch lines must stay (see Runtime data paths). JNA returns version
  `7.0.4`; JNA 4.4 expects `5.1.0` but Minecraft 1.12.2 catches the `Native`
  init error (OSHI CPU logging only), a known logged warning. Legacy 1.16.5
  calls `System.exit(0)`; shutdown hook `tessel.ExitHook` (embedded class bytes
  in `src/tessel_exit_hook_class.h`, `java/tessel/ExitHook.java`, checked by
  `tests/exit_hook_class_test.py`) and `ClientShutdownWatchdog` `System.exit(-8)`
  after ~15 s both request relaunch (`sceSystemServiceLoadExec("/app0/eboot.bin",
  NULL)`, 3 attempts, hook waits 200 ms), then clean `"exit"` (5 attempts) and
  `_exit(0)`.
- **Network/HTTP/auth rules:** strict HTTPS allowlists, TLS verification stays
  on system default, no automatic redirects, port 443 only, no userinfo/IP
  literals/trailing-dot lookalikes, header validation, libSceHttp timeouts
  (resolve 5 s, connect 10 s, send 15 s, receive 30 s; typed libSceHttp calls
  because OpenOrbis headers declare recv/redirect as void stubs), 256 MiB
  download / 4 MiB JSON caps, requests serialized by a recursive mutex. Mojang
  hosts:
  `piston-meta.mojang.com`, `piston-data.mojang.com`, `launchermeta.mojang.com`,
  `launcher.mojang.com`, `libraries.minecraft.net`,
  `resources.download.minecraft.net`; official Fabric hosts:
  `meta.fabricmc.net`, `maven.fabricmc.net` (strict Fabric/Mojang allowlist via
  `http_url_fabric_allowed`/`http_url_download_allowed`, no
  redirects/ports/userinfo); Modrinth: `api.modrinth.com`, `cdn.modrinth.com`
  (descriptive User-Agent `MaCHeaMaRoBi/tessel/<version> (Tessel PS4 launcher)`,
  rate-limit/Retry-After handling); update checker dedicated allowlist for
  `https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest` (64 KiB
  cap, validates release page URL `https://github.com/<owner>/<repo>/releases/tag/<tag>`,
  numeric `major.minor[.patch]` compare, never downloads/installs, sends no
  tokens/account data, silent offline); Settings → Report a bug opens GitHub
  new-issue page / QR. Auth device-code → Xbox Live/XSTS → Minecraft; refresh
  uses monotonic deadlines, exponential backoff 1–60 s max 5 attempts,
  `slow_down` +5 s, preserves account on transient failure, wipes
  `account.json` on `invalid_grant`; `account.json` 0600 atomic. Microsoft
  sign-in doesn't work at the moment; Play uses a saved account online if present,
  otherwise starts offline with the local profile; the sign-in setup remains
  documented for when it works again.
- **Launcher UI/text:** OpenOrbis Scene2D + FreeType, controller navigation,
  logging, network test, version list, verified downloads/install; alpha-blended
  `src/text_render.cpp` (`tessel_draw_text_blended`) reads the active
  `0x80000000|RGB` Scene2D frame buffer and blends unsigned glyph coverage over
  the existing pixel; `src/launcher_ui.h` calls it for `text()`/`text_tracked()`.
  Do not use stock `Scene2D::DrawText`, which overwrites pixels with
  `fg * coverage` and uses a signed `char` for 8-bit coverage, breaking
  antialiased edges on coloured panels. `loading_screen.{cpp,h}` shows the
  Tessel loading screen during JVM/Minecraft startup and releases its 8 MiB
  GARLIC scan-out buffer after `libSDL3.so` appears. Redesigned launcher UI and
  loading screen are hardware-confirmed in 1.09.
- **Profile / world / Modrinth / settings behavior:** per-profile game folders,
  safe rename/move/delete (refuse merge into existing folder; keeps worlds/
  saves/mods/screenshots; cannot delete last profile; writes `noauto=`
  tombstone), 8 accent colors, play stats, per-profile resolution (1080p/720p
  stored as `resolution=<profile>|<name>`; LWJGL 3 launches get matching
  `--width`/`--height`, `ORBIS_EGL_MODE`, and SDL window sizing via
  `/data/tessel/launch_env.cfg` (PRXs have separate static-musl environments);
  26.4.1 Modern SDL also exposes 720p/1080p modes in the Video menu; LWJGL
  2/pre-1.6 stay 1080p; higher resolutions use more GPU memory and may crash
  the Vulkan versions - see issues #3 and #6), settings backup
  (`/data/tessel/settings_backup.cfg`, allowlisted controls/diagnostics/profiles
  only, atomic with rollback), resource packs toggle `options.txt` with
  `options.txt.bak`, world v2 hash manifests + automatic safety backups before
  restore/delete and legacy v1 warning, crash report redaction + bounded
  prefilled issue URL, What's new once per upgrade (`whats_new.cfg`),
  background update checker, Modrinth browser with manifest-owned removal
  (`.tessel-modrinth.json`; SHA-512 + SHA-1/size verification; requires Mods/
  Shader/Resource pack filters; dependencies only; rate-limit handling), optional
  pinned Sodium + Iris for Fabric on OpenGL `1.16.5`, `1.18.2`, `1.19.4`,
  `1.20.1`, `1.20.4`, `1.20.5`, `1.20.6`, `1.21`-`1.21.4`, `1.21.6`-`1.21.11`,
  `26.1`-`26.1.2` and `26.4.1` (26.4.1 requires the opt-in Experimental OpenGL
  profile backend; all new versions Experimental), explicit confirmation offer
  to raise profile RAM below 1024 MB to 1024 MB (never silent; 512/768 MB too
  low, 1280+ MB OOM risk; 1.21.5 refused for beta-only Sodium; Vulkan-only
  26.2/26.3/other 26.4.x not supported for shaders; versions without official
  Sodium/Iris builds refused), per-profile `graphics=<profile>|opengl` storage
  and `profile.graphics` backup allowlist, Opt-in Fabric API
  installer (`maven.fabricmc.net` metadata/jar/.sha1, exact `+<mc>` suffix,
  independent of Fabric Loader install), L2 = Shift quick-move in menus/inventory
  and Circle = sneak in gameplay (D-pad Left moves the cursor left again; source
  assertions in `tests/native_ime_trigger_test.py`), LWJGL 2
  launch handling (metadata `mainClass`/`minecraftArguments` expansion;
  `${auth_session}` online `token:<accessToken>:<uuid>` / offline `"0"`,
  `${user_properties}` `"{}"`, `${user_type}` `legacy`, `${version_type}`
  offline/release, unknown placeholders rejected; sealed official LWJGL2 jars
  derived into `/data/tessel/tmp/lwjgl2-unsealed/` while official jars stay
  byte-identical/SHA-1 verified; 1.6.4 virtual asset tree; `extal_UnloadLibrary`
  leaves OpenAL PRX resident). Full details and attributions: see round history
  files and `docs/DEVELOPMENT.md`.
- **Shader rendering scope:** Shader rendering has been hardware-tested on
  `26.1` (Fabric 26.1 + Sodium 0.8.7 + Iris 1.10.9; BSL/
  ComplementaryReimagined), `1.20.1`, `1.21.1` and `26.4.1` (OpenGL opt-in).
  All other shader versions remain Experimental and untested. This is a
  docs-only test status; `MC_CONFIRMED_VERSIONS` (29 IDs) and version labels
  are unchanged and newly supported shader versions stay Experimental.
  `1.21.5` has no pinned Sodium release; Vulkan-only `26.2`/`26.3`/other
  `26.4.x` do not support shaders; OptiFine is not implemented.

## Native PRX table

Current staged assets (`assets/`, gitignored; flat names; deployed to
`/data/tessel/natives*` by `natives_sync_bundle`). SHA-256 values are the
current released asset hashes; superseded hashes are preserved in the round
history files.

| File | Source | SHA-256 | Purpose |
| --- | --- | --- | --- |
| `assets/libSDL3.so` | `native/src/sdl3_shim.c`, `sdl_stubs.c`, `realloc_safe.c`, `orbis_tls.c`, `orbis_contract.c`, `pad_state.h` + patched Mesa (`~/ps4/src/mesa-ps4`) archives | `3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899` | SDL3 core/window/EGL GL/event/pad→mouse-keyboard/IME/Vulkan loader bridge/software cursor (resolution-scaled); optional USB keyboard/mouse via public sysmodules; exports `tessel_sdl_pad_state()` and suppresses synthetic pad mouse/keyboard when `TESSEL_NATIVE_PAD=1`; per-profile Menus/In-game controller button remapping with protected defaults, first-listed-wins duplicates and transition/IME release safety (Round 22); wraps large `realloc`; links Mesa NIR/WSI fixes |
| `assets/libvulkan.so.1` | `native/src/vulkan_shim.c`, `orbis_tls.c`, `orbis_contract.c` + Mesa RADV (`libvulkan_radeon.a`, `ac_orbis_drm.c`, `wsi_orbis.c`) | `8c82201059b9a978e78f52b5ba2eda852579eb7d1e9665609a8b745c2ded3168` | Vulkan loader/ICD bridge over RADV Orbis; exports `tessel_vk_cursor_state`; resolution-scaled software cursor; diagnostics gating |
| `assets/liblwjgl.so` | LWJGL 3.4.3 source + `native/src/lwjgl_glue.c`, libffi setup | `ebbf8e247b71ed0d7dbcd9bcc54d776c2fd3549ad682ff0593b5e5cebc7f1900` | Modern LWJGL core (26.4.1/26.3) with Orbis dlopen/path registry |
| `assets/liblwjgl_opengl.so` | LWJGL 3.4.3 native sources | `81c08dcfa2ae668a76ef8a1f8a5b569597c4e98be0067582c84c607640025f13` | Modern LWJGL OpenGL support |
| `assets/liblwjgl_stb.so` | LWJGL 3.4.3 native sources | `318a9103221b065acdc4c175fbf109033da57c1c9739aecef37b00db056e1428` | Modern LWJGL STB image support |
| `assets/liblwjgl_vma.so` | LWJGL VMA 3.4.0 (confirmed 3.4.3/VMA pair; unchanged) | `acf76acf8305db40f5f2ad049ef15c030f800189211692d6a8af011a4cb19998` | Vulkan Memory Allocator for LWJGL |
| `assets/libopenal.so` | `native/src/openal_fake.c` | `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877` | OpenAL 1.1 software mixer over `sceAudioOut` (3D panning/cone/distance/HRTF; high-priority mixer thread); shared by confirmed sets |
| `assets/libGL.so.1` | `native/src/gl_shim.c` | `d5f4e59dc37f35ebd395a4842d6d87abbbf2f403cd899c5ddff471b69e53a00b` | Minimal GL proc-address shim over SDL3 EGL/GL; `glXGetProcAddress(ARB)` aliases for LWJGL 3.2.x |
| `assets/libjnidispatch.so` | `native/src/jnidispatch.c` | `27fd67ebdf31a3592d92736d30974578adc0e1bd79b78d40181994b97e65ce14` | Minimal JNA `jnidispatch` JNI entry points (JNA 7.0.4 ABI) |
| `assets/libfreetype.so` | external FreeType build (host `~/ps4/build-tessel`; not rebuilt since 1.12) | `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061` | FreeType text rendering for GLFW/LWJGL sets; mapped into 3.3.2 and 3.3.3/3.4.1 sets |
| `assets/libshaderc.so` | external Shaderc build (host) | `1a3c40584e0c2012ade989d5ade85145574aeea36a854bdc05ab6d63d9ec3b9e` | Shaderc shader compiler library for Vulkan/LWJGL |
| `assets/libspirv-cross.so` | external SPIRV-Cross vulkan-sdk-1.4.370.0 build relinked with clean `spirv_cross_c.cpp` + `native/src/orbis_tls.c`, `orbis_contract.c`, orbis-compat `crtlib.o`/`orbis_cxa_guard.o`/`orbis_mmap.o`/`orbis_log.o` and `native/patch_tls_relocs.py` | `db49242f8736af1f4860a6c5c2b172b7bf3b051dfdaa2d0b562bdba3150541a6` | SPIRV-Cross shader translation library; Orbis TLS (`scePthreadGetthreadid`) replaces the broken musl `fs:0`/DTV path that crashed 26.4.1 OpenGL in `spvc_context_create_compiler` |
| `assets/liblwjgl322.so` | external LWJGL 3.2.2 source + `native/src/lwjgl_glue.c` + dyncall 1.x | `925bba84b2f43a8c54bcf60b38000293705f2907448e244289e680681425fe1f` | Legacy exact LWJGL 3.2.2 core (1.16.5/1.18.2) |
| `assets/liblwjgl_opengl322.so` | external LWJGL 3.2.2 native sources | `aaab2a1f725df16ae83cf8e5af09062cf234bcc370ed5e57020841e44052eda3` | Legacy LWJGL 3.2.2 OpenGL support |
| `assets/liblwjgl_stb322.so` | external LWJGL 3.2.2 native sources | `826173606092e1260b1365f91b5d53a33000694432f4727a00b5544530043bb1` | Legacy LWJGL 3.2.2 STB support |
| `assets/liblwjgl_tinyfd322.so` | `native/src/tinyfd_shim.c` (legacy build, no `TESSEL_TINYFD_33`) | `47c9a9a0a5ef0a4cd6d35c90828db9987ba57f0b039ec96fa6fde44c3a9fb1bb` | TinyFileDialogs JNI stub for legacy 3.2.2 |
| `assets/libglfw322.so` | `native/src/glfw_shim.c` (Round 12 USB-key source tag) | `041a385843fb630b1f4117f9474cc8497cd45057a76c4f67a63c7770e826ef1c` | GLFW C ABI shim over `libSDL3`; legacy 3.2.2 and 3.1.6/3.2.1 sets; shape-aware I-beam IME trigger; skips duplicate char synthesis for USB keys |
| `assets/liblwjgl316.so` | external LWJGL 3.1.6 source + `native/src/lwjgl_glue.c`, `native/src/lwjgl316_threadlocal.c` | `a251dba53283121232386d6cfd465d4b7e9f96d6fb8c3ac43bbf03fb4149efed` | LWJGL 3.1.6 core with owned JVMTI-free `ThreadLocalUtil` replacement |
| `assets/liblwjgl_opengl316.so` | external LWJGL 3.1.6 native sources | `73eb3f7e53842875c00bf687c19d64a09ca085bf926d64386873a160efc4f7b8` | LWJGL 3.1.6 OpenGL support |
| `assets/liblwjgl_stb316.so` | external LWJGL 3.1.6 native sources | `817db9a6316a8a3c30c6e142dbea30766e756c497de39bd63168b558b38ce002` | LWJGL 3.1.6 STB support |
| `assets/liblwjgl321.so` | external LWJGL 3.2.1 source + glue/TLS/contract | `830e90b489695fcdc5dc34c153859dcbc0a20dc00a429a70aa0c4c172e65824f` | LWJGL 3.2.1 core |
| `assets/liblwjgl_opengl321.so` | external LWJGL 3.2.1 native sources | `d565d6e8c8e6d21aa626d35e1eb487dd7e4861e4f6c91f86ebe69c243775ca45` | LWJGL 3.2.1 OpenGL support |
| `assets/liblwjgl_stb321.so` | external LWJGL 3.2.1 native sources | `255f79a2406770dfdce78a134291a0d0f2380b65a7d20113e3992c8f5f154474` | LWJGL 3.2.1 STB support |
| `assets/liblwjgl331.so` | external LWJGL 3.3.1 source + glue/TLS/contract | `702509d23060a891c20bab2cdde85641f5b31a5b4b3e3dbaf280b2ca86b1f98d` | LWJGL 3.3.1 core |
| `assets/liblwjgl_opengl331.so` | external LWJGL 3.3.1 native sources | `aa53efe3c8594047a33348aaaa90264d542296a610de6439943e4ee751574978` | LWJGL 3.3.1 OpenGL support |
| `assets/liblwjgl_stb331.so` | external LWJGL 3.3.1 native sources | `40a4dacdbc8236987fdda7495eba3f1a35ee083796cb22dea678575f4ae6d227` | LWJGL 3.3.1 STB support |
| `assets/liblwjgl332.so` | external LWJGL 3.3.2 source + glue/TLS/contract | `135142d7e7fcabfa8edc2778fb7c6afb167b3f99c7efc7bb3656529992d1ed53` | LWJGL 3.3.2 core |
| `assets/liblwjgl_opengl332.so` | external LWJGL 3.3.2 native sources | `4029ffccbdd6b51635e96d12d864a6a9413ecc9c99ed200d1ac9f0477beac2d4` | LWJGL 3.3.2 OpenGL support |
| `assets/liblwjgl_stb332.so` | external LWJGL 3.3.2 native sources | `438d69de78b02a63b62d8201cdcd81d159024465354396df112f9fc75225b314` | LWJGL 3.3.2 STB support |
| `assets/liblwjgl333.so` | external LWJGL 3.3.3 source + glue/TLS/contract | `6d4bbe74f2810fc16b723c6e064b22b160240875e993d463ecbdb0062d9f55ea` | LWJGL 3.3.3 core |
| `assets/liblwjgl_opengl333.so` | external LWJGL 3.3.3 native sources | `85484fb07f6b87ba424d4ffe91b42e10929d7fb1d5df690cca836d6a23ae58f2` | LWJGL 3.3.3 OpenGL support |
| `assets/liblwjgl_stb333.so` | external LWJGL 3.3.3 native sources | `d5423fcfb86d4bb25dbb05f3fab7ddcb209fef8da49df123e45b32f2cd860fb1` | LWJGL 3.3.3 STB support |
| `assets/libglfw340.so` | `native/src/glfw_shim.c` with `-DTESSEL_GLFW_EXTENDED`, `pad_state.h` and `display_modes.h` (Round 22 native controller + Legacy4J fullscreen flag) | `7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f` | GLFW 3.3+/3.4 ABI shim (reports 3.4.0) for 3.3.1/3.3.2/3.3.3 sets; skips duplicate char synthesis for USB keys; when `TESSEL_NATIVE_PAD=1` exposes raw PS4 pad as standard gamepad/joystick 0 (no joystick when off); when `TESSEL_LEGACY4J_FULLSCREEN=1` uses the monitor video mode for fullscreen/`glfwSetWindowMonitor` (fixes Legacy4J 720x408 bottom-left regardless of Native controller) |
| `assets/liblwjgl_tinyfd33.so` | `native/src/tinyfd_shim.c` with `-DTESSEL_TINYFD_33` | `00e53a5fc99c93f260d13c1cdb65342eed0a9ac8c9d5a94c4580ce7fc2d716e2` | LWJGL 3.3+ TinyFileDialogs JNI surface for 3.3.1–3.3.3 and 3.4.1 |
| `assets/liblwjgl341.so` | external LWJGL tag 3.4.1 (`b800ccffab14396fc529ddb6c931b7c5c5226763`) + current glue/TLS/contract/libffi 3.5.2 | `327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26` | LWJGL 3.4.1 core (26.1/26.2) |
| `assets/liblwjgl_opengl341.so` | external LWJGL 3.4.1 native sources | `5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e` | LWJGL 3.4.1 OpenGL support |
| `assets/liblwjgl_stb341.so` | external LWJGL 3.4.1 native sources | `a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa` | LWJGL 3.4.1 STB support |
| `assets/libglfw341.so` | `native/src/glfw_shim.c` with `-DTESSEL_GLFW_341` (Round 12 USB-key source tag) | `3b2a310d317379973364de52e2e9567f8a4c610a5335244a9d7fa8ffdcb1ab9f` | GLFW 3.4.1 shim: mandatory IME/preedit ABI + real GLFWVulkan wrappers over SDL3 Vulkan/headless-WSI bridge; skips duplicate char synthesis for USB keys |
| `assets/libopenal341.so` | `native/src/openal_fake.c` (LWJGL 3.4.1 capability additions) | `da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425` | 3.4.1-only `libopenal.so`: `alcEventIsSupportedSOFT` (returns unsupported → polling), event/reopen entries, optional AL stubs, advertises `ALC_SOFT_system_events` + `ALC_SOFT_HRTF` |
| `assets/liblwjgl2.so` | `native/src/lwjgl2_shim.c`, `lwjgl2_al.c`, `orbis_contract.c`, `orbis_tls.c` + external LWJGL `lwjgl2.9.3` generated GL/AL JNI wrappers (BSD-3) | `0f40a33e202eceaba2f638b5f96c91e8e7819bea2446270a4929fa11bc0bf20d` | Owned LWJGL 2 platform bridge for 1.6.4–1.12.2 (EGL/Mesa zink fixed-function GL, input/IME/clipboard, OpenAL via shared `libopenal.so`); mapped as `liblwjgl64.so`/`liblwjgl.so` |
| `assets/tessel-lwjgl2-compat.jar` | owned `java/org/lwjgl/...` and `java/org/tessel/compat/...` platform/AWT providers plus `LegacyLaunch` | `b7689893f98da1e5d4bed36cd70efb7ffd7bd26eab68741e67da6f864c0a1466` | Not a PRX: owned LWJGL 2 compat/AWT/clipboard/Toolkit/pre-1.6 LegacyLaunch layer (prepended to LWJGL2 classpath; mapped as `tessel-lwjgl2-compat.jar`) |

Round 12/13 (1.20, released) changed six PRXs since v1.19. Round 12 rebuilt
five PRXs for optional USB keyboard/mouse input (default Off) and
resolution-scaled 720p cursor (initial 1.20 test build had `libSDL3.so`
`dafe679b...` before cursor scaling):
- `libSDL3.so`: old (v1.19) `d91d54b480ead5b42ccc5695861e269c97259845ffbbe172ed3a5414165dcd5e`
  -> new `2ca9e8457f098da3f1b0e5794385f4fb501f53fda6e7c9079e8f086bf4860be8`
  (`-lSceMouse -lSceKeyboard` added; GL fallback cursor scaling).
- `libvulkan.so.1`: old `3400c9445d874dcf4102c9e55b23c8fb5d9f98e8fa10d9e6819b78f977626682`
  -> new `8c82201059b9a978e78f52b5ba2eda852579eb7d1e9665609a8b745c2ded3168`
  (relinked from current patched Mesa with `wsi_orbis.c` cursor `height/1080`
  scaling; previous cursor was fixed 1080p pixels).
- `libglfw322.so`: old `961fd71228a746287768029e7af0a2ed37cfc575bb0d223f938f266deaee7bd7`
  -> new `041a385843fb630b1f4117f9474cc8497cd45057a76c4f67a63c7770e826ef1c`.
- `libglfw340.so`: old `3be9f29ae26793fec91c08dc8e4ad63ef775257adbb31bef6d2887248ce3019a`
  -> new `088e6306eac88b68ddf6cd5a77d7be02f119f24a3140578c0f295dc4741d9e6f`.
- `libglfw341.so`: old `442b8d5240971c5805310bcb1a08a26c807b9c21f0fabee9574c61c3174c1368`
  -> new `3b2a310d317379973364de52e2e9567f8a4c610a5335244a9d7fa8ffdcb1ab9f`.
- `libspirv-cross.so` (Round 13 only native PRX changed): old
  `390d2321ca5eceeb28a0bf96fa7920c0fd7f70deb544656b33bb3bc2b73c3329`
  -> new `db49242f8736af1f4860a6c5c2b172b7bf3b051dfdaa2d0b562bdba3150541a6`
  (unmodified SPIRV-Cross relinked with Orbis TLS, `orbis_contract.c`,
  orbis-compat objects and `native/patch_tls_relocs.py`; fixes the 26.4.1
  OpenGL startup SIGSEGV in `spvc_context_create_compiler`).
No other PRX changed. The native round note is in
[`native/README.md`](native/README.md).

Other staged assets include `assets/jre-runtime.bundle` (Orbis OpenJDK 25 +
jdkpatch, SHA-256 `63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`,
292 entries; previous `eeac80d5...`; adds
`jdkpatch/base/java/net/MulticastSocket.class` SHA-256
`fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`
to the bundle, OpenJDK-derived GPLv2+CE source
`java/java/net/MulticastSocket.java` (modified from OpenJDK 25
`java.net.MulticastSocket`), SHA-256
`b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`),
`assets/font.ttf` (Gontserrat Regular, SIL OFL), `assets/icon0.png`
and `assets/branding/`; `jdkpatch/jdk/net/BsdSocketOptions.class` hash is
`583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`.
`libfreetype.so` and `libshaderc.so` are external host builds (not rebuilt in
recent rounds); `libspirv-cross.so` is external SPIRV-Cross relinked in Round 13
with Orbis TLS as listed above; `liblwjgl_vma.so` is the existing
3.4.3/VMA 3.4.0 PRX (ABI-compatible with 26.2's VMA usage). Historical/superseded
hashes (1.10/1.11 set, Round 5 `libopenal.so`, Round 6 `libSDL3.so`/`libglfw*`,
Round 7 3.4.1 PRXs, and the entire Round 9 `libSDL3.so` progression) are
preserved in [Round 3](docs/history/round-3.md),
[Round 5](docs/history/round-5.md), [Round 6](docs/history/round-6.md),
[Round 7](docs/history/round-7.md) and [Round 9](docs/history/round-9.md).

## Known limits

- **Never claim hardware success until the user confirms it on PS4;** the
  exact released **v1.29** package was PS4-confirmed by the user (it works).
  The exact released **v1.28** package was also PS4-confirmed by the user.
  The exact released **v1.27** package was also PS4-confirmed (fresh
  no-saved-account/offline-profile preflight flow and normal launcher/startup;
  individual preflight error branches were host-tested only). Earlier release
  **v1.26** functional changes were hardware-tested via test builds (Fabric
  26.4.1 Low preset, 1024 MB RAM; 60 FPS, p98/p99.5, launcher startup, fast
  graphics defaults); the exact v1.26 release asset was not uploaded/tested.
  Earlier hardware-tested scope:
  shaders on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in); USB keyboard on
  26.1 only. USB input is not marked hardware-confirmed: USB mouse has never
  been tested and USB input was not tested on other versions. All other shader
  versions and newly supported Experimental versions remain unconfirmed.
  Explicit limits are below.
- **Online Play:** Microsoft sign-in doesn't work at the moment; Play starts
  online only with a saved account, otherwise offline with the local profile and
  asks before using offline after a sign-in/refresh failure. The sign-in setup remains documented for when it works
  again; when online Play is available it requires a legitimate Microsoft
  account owning Minecraft: Java Edition. `client_id` must stay in
  `/data/tessel/settings.cfg` on console, never in the repo; keep tokens/client
  secrets out of logs and source. Automatic token refresh is hardware-confirmed
  in 1.09. If relaunch is rejected, Tessel falls back to clean `"exit"` and
  finally `_exit(0)` rather than idling indefinitely.
- **Controller:** Java Minecraft has no native gamepad API. The SDL shim reads
  the PS4 pad and translates it to SDL mouse/keyboard events; controls are
  controller-like but not exposed to Minecraft as a native gamepad. Per-profile
  button remapping (Menus and In-game separately) is available under
  Settings -> Controls; defaults are unchanged, Native controller raw mode and
  launcher pad navigation ignore remaps, protected essential actions cannot
  share buttons, and duplicate non-essential buttons resolve first listed wins.
  **LAN discovery and offline identity (1.29):** the OpenJDK-derived GPLv2+CE
  `java.net.MulticastSocket` java.base patch fixes Orbis multicast interface
  discovery without new launch flags, and fresh offline profiles get a unique
  `Player_<random>` + v4 UUID while existing profiles/UUIDs/worlds are kept and
  Rename preserves the UUID. **STOP/known limitation:** online-mode servers
  still reject offline identities; no account, session or signature checks were
  patched and no mods were added. The exact v1.29 package is PS4-confirmed. User expressed unhappiness with controls; further mapping
  tuning only if requested. **USB mouse/keyboard
  (v1.20):** optional and default Off (Settings → Controls); uses public PS4
  `libSceKeyboard`/`libSceMouse` sysmodules (not internal keyboard), merges
  with pad per source, releases held USB inputs on IME/quit/hotplug, and skips
  GLFW synthetic chars for USB keys so text arrives once via
  `SDL_EVENT_TEXT_INPUT`. Touchpad still opens the system IME as the manual
  fallback; launcher menus remain pad-only. **USB input status:** USB keyboard
  was tested on Minecraft 26.1 only; the USB mouse has never been tested; USB
  input was not tested on other versions; USB input is not marked
  hardware-confirmed. Other PS4 FW 9.00 testing is still required.
- **Version limits:** only the 29 IDs in `MC_CONFIRMED_VERSIONS` are Confirmed.
  All other versions mapping to a supported family are Experimental (warning).
  `1.6.1`/`1.6.2`, alpha/beta/weekly snapshots and pre-releases (including
  `1.5` snapshot), old LWJGL 3.1.2 snapshots, the LWJGL
  `3.3.6` outlier (`25w43a`), and unknown/ambiguous families are **Not
  supported yet**. Pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7` and `1.5.2`
  are Confirmed on the existing LWJGL 2.9.x set via `LegacyLaunch` with
  per-profile `resources/` copies from the `pre-1.6` `map_to_resources` index;
  the other pre-1.6 releases (`1.2.1`–`1.2.4`, `1.3.1`, `1.4.2`,
  `1.4.4`–`1.4.6`, `1.5.1`) remain Experimental. `26.3-snapshot-1`–`3` are
  Confirmed on the existing GLFW 3.4.1/GLFWVulkan set; `26.3-snapshot-4+` use
  Modern SDL. Round 8 Stage 2 (Java 25 launchwrapper/headless AWT/legacy auth
  for older loaders) and Stage 3 are NO-GO/deferred (pre-1.6 1.0–1.5.2 now
  has the owned LegacyLaunch path; beta/alpha remain deferred). LWJGL 2 1.6.4 virtual asset tree adds ~1120
  copies on 1.6.4 install; pre-1.6 `map_to_resources` adds 749 canonical
  copies plus per-profile `resources/` copies (~46 MiB unique); JNA 4.4 expects
  native version 5.1.0 while shared
  `libjnidispatch.so` reports 7.0.4 (Minecraft 1.12.2 catches the `Native` init
  error; logged warning). `native/src/orbis_crashlog.c` is not linked into this
  launcher/LWJGL 2 set; the shipped LWJGL 2 crash fixes are AWT
  `SunGraphics2D` construction, big-endian LWJGL 2 event encoding, held Ctrl
  for the menu IME probe, and leaving the OpenAL PRX resident until relaunch.
- **Shader limits:** Shader rendering has been hardware-tested on **26.1,
  1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in)** (including Fabric 26.1 + Sodium
  0.8.7 + Iris 1.10.9 with BSL/ComplementaryReimagined). All other shader
  versions remain Experimental and untested; this is docs-only status and
  does not change `MC_CONFIRMED_VERSIONS`. `1.21.5` is refused (Sodium
  beta-only); Vulkan-only 26.2/26.3/other 26.4.x are not supported for shaders.
  26.4.1 can opt into Experimental OpenGL on the existing Modern SDL set plus
  the relinked `libspirv-cross.so`; the default Vulkan launch is unchanged.
  26.4.1 OpenGL is slower than Vulkan and uses a lot of memory; switching BSL
  profiles in-game can exhaust Mesa/driver memory (restart or choose the
  profile before loading a world, or use 720p/a lighter pack; see Shaders
  troubleshooting). OptiFine is closed-source/not redistributable and is not
  implemented (use Sodium + Iris; official packages are not downloaded by
  Tessel except optional pinned Sodium/Iris and Fabric API via
  Modrinth/official Maven).
- **Resolution:** profile resolution defaults to 1920x1080 and can be switched
  to 1280x720; higher resolutions use more GPU memory and may crash the Vulkan
  versions (see issues #3 and #6). If a Vulkan profile crashes, set its
  Resolution back to 1920x1080 (the default).
- **Memory/heap:** default 768M is hardware-validated; the 1.14 fresh-install
  1024M default OOM'd and was reverted (`PROFILE_RAM_DEFAULT`); profile presets
  512/768/1024/1280/1536 allowed, 1280+ flagged as OOM risk for shader compile.
  `26.2` `logging.client.argument` (`-Dlog4j.configurationFile`) parity is
  missing but non-blocking because Mojang's logging jar embeds a default config.
  `--patch-module` lines are still carried via remote `jvm_extra.txt`; folding
  into `mc_launch.cpp`/package is optional cleanup (keep both patches).
- **Diagnostics:** legacy shim logs are gated off by default; parser parity
  applies within the 511-byte read window (`verbose_logs`/`enabled` aliases,
  trimmed key/value, exact case-insensitive `1/on/true/yes`, last recognized
  line wins, 255-byte `fgets` chunking). Hand-edited files beyond that window or
  with mixed aliases can differ from the launcher writer (known gap; launcher
  writes only `verbose_logs=0/1`). `jvm_native_debug` remains opt-in; `native/src/orbis_crashlog.c` is unbuilt legacy source (no active `crash.log`).
- **Misc:** launcher UI layout/readability can still be refined; `native/src/orbis_crashlog.c`
  is unbuilt legacy source (no active `crash.log`); `runtime_env.cfg` debug overrides should be removed/renamed before
  normal launches; external Mesa patch files live in `.work/opencode/` and the
  external tree is not committed (keep in sync); `fabric-support` branch left
  untouched; `kernel.bin` user-supplied; no host network config changes.

## Troubleshooting (including shader notes)

### Shaders troubleshooting

Shader packs on PS4 are heavy: test with light packs first, expect a long first
load, and use a hardware-tested version (26.1, 1.20.1, 1.21.1 or 26.4.1 with
the opt-in OpenGL backend). The audited minimum is 1024 MB profile RAM
(512/768 MB too low; 1280+ MB is flagged as OOM risk; the launcher now offers
raising below 1024 MB to 1024 MB only on explicit confirmation). Remove or
rename any old `/data/tessel/runtime_env.cfg` debug override before relaunching.
Vulkan-only versions (26.2, 26.3, other 26.4.x) do not support shaders; 26.4.1
OpenGL is Experimental and slower/more memory-heavy than Vulkan; OptiFine is
not supported.

- **Symptom: Fabric 26.1 + BSL/ComplementaryReimagined crash, CE-36329-3, or
  transparent/white rendering.** The GFX6/7 SMEM path ignored out-of-bounds
  offsets; BSL's dynamically indexed `denseFogColor[isEyeInWater - 2]` loaded
  `load_constant` at byte offset `-24`, wrapped to an unmapped address and
  faulted. Fixed in Mesa `ac_nir_lower_mem_access_bit_sizes.c` by clamping
  `nir_intrinsic_load_constant` offsets against `shader->constant_data_size`
  (added `fixup_smem_robust_oob_constant_gfx6`).
- **Symptom: shader-link crash/CE-34878-0 at profile 1536 MB with stale
  `runtime_env.cfg`, or heap/NIR corruption during `glLinkProgram`.** Upstream
  Mesa NIR memory-corruption fixes were applied (copy-prop vars, varyings,
  continue/control flow, sweep, ralloc, zink, etc.), the custom
  `nir_serialize.c` missing-phi repair was kept, and migration
  `chmod_file_nofollow` falls back to `O_WRONLY` for read-only profile files;
  profile RAM guidance was lowered to 1024 MB in the launcher.
- **Symptom: crash/OOM when opening Options → Video Settings after a shader
  compiles.** Orbis musl `realloc()` copied the old usable size on the
  mmap-backed shrink path, overflowing when Mesa trimmed its NIR blob; fixed by
  `native/src/realloc_safe.c` (`-Wl,--wrap=realloc`) routing chunks ≥192 KiB
  through bounded `malloc` + `memcpy(min(old,new))` + `free`.
- **Symptom: 26.4.1 Experimental OpenGL crashes at startup before the window
  finishes (SIGSEGV in `spvc_context_create_compiler`).** The old
  `libspirv-cross.so` used musl's `fs:0`/DTV TLS path instead of Orbis TLS
  (`hs_err_123.log` showed the SPIRV-Cross native stack; `sdl.log`/`mesa.log`
  showed EGL/zink up first). Fixed by relinking unchanged SPIRV-Cross
  `vulkan-sdk-1.4.370.0` with `native/src/orbis_tls.c`, current
  `orbis_contract.c`, orbis-compat `crtlib.o`/`orbis_cxa_guard.o`/
  `orbis_mmap.o`/`orbis_log.o` and `native/patch_tls_relocs.py` (patched 1
  DTPMOD64 relocation); `assets/libspirv-cross.so` old
  `390d2321...` -> new `db49242f...`. This was the only native PRX changed in
  Round 13 and does not touch the default 26.4.1 Vulkan launch.
- **Symptom: clean 1.20.1 shader exit opens a false crash page.** Iris's
  **Open Shader Pack Folder** action logs a handled `Couldn't open url
  'file:...'` error with a `xdg-open`/`Process creation is not supported on
  Orbis` stack; `src/crash_report.cpp` now treats `Couldn't open url '` as a
  benign block/line (commit `f182739`, covered by
  `tests/crash_report_test.cpp`). Fixed; clean exits no longer trigger the
  crash report page.
- **Known unfixed limitation: 26.4.1 OpenGL switching BSL profile in-game
  (e.g. HIGH -> MINIMUM) can freeze/crash right after Apply.** From the failed
  run (`hs_err_71.log`): Mesa/RADV/zink in `libSDL3.so` crashed in
  `nir_variable_clone` after `nir_variable_create_zeroed` returned `NULL`
  (`gc_zalloc_size` failed; SI_ADDR `0x10`); `sdl.log` showed
  `sceKernelAllocateDirectMemory(131072 KiB) failed 0x80020023` and fallback
  to flexible memory; `latest.log` showed the new pipeline compile
  (`Profile:MINIMUM`, `Creating pipeline for dimension minecraft:overworld`)
  while the old HIGH pipeline/resources were still resident. The chosen
  MINIMUM profile was saved before the crash. Workaround: relaunch and load
  the world directly in the saved profile, or choose/change the shader profile
  before loading a world (or restart after changing it), and try 720p or a
  lighter pack if memory is tight. Not fixed in 1.20.
- **Confirmed hardware scope:** Shader rendering was hardware-tested on
  Minecraft 26.1 (Fabric 26.1 + Sodium 0.8.7 + Iris 1.10.9; BSL/
  ComplementaryReimagined rendered normally and exited cleanly on the clean
  release package), 1.20.1, 1.21.1 and 26.4.1 Experimental OpenGL. Every other
  shader version (including newly enabled Round 13 pins) remains Experimental
  and untested; this is docs-only shader status and does not change
  `MC_CONFIRMED_VERSIONS`.

### Logs and diagnostics

- Verbose logs are **off by default**. Enable **Settings → Diagnostic logging**
  (`/data/tessel/diagnostics.cfg`, `verbose_logs=1`, changes apply next
  launch), reproduce, then fetch via FTP:
  `launcher.log`, `sdl.log`, `mesa.log`, `java.log`, `jvm_stderr.log`,
  `vk_shim.log`, `gl.log`, `gc.log`, `glfw.log`, `dlopen.log`, `openal.log`,
  `jit.log`, `jvm-native.log`, `game/logs/latest.log`,
  `<game_dir>/logs/latest.log`, and crash reports in
  `<game_dir>/crash-reports/*.txt`. Log files use mode `0644`; download partials
  use `.part`; runtime temp dirs under `/data/tessel/tmp*` are `0700`.
- Legacy shim logs (`glfw.log`/`dlopen.log`/`openal.log`/`jit.log`) are routed
  through `native/src/tessel_diag.h` and are off by default via
  `diagnostics.cfg`; `jvm-native.log` remains opt-in via
  `/data/tessel/jvm_native_debug`; `jvm_stderr.log` is always appended by the
  JVM runner. `native/src/orbis_crashlog.c` is unbuilt legacy source, so
  `crashlog_enable`/`crash.log` are inactive in release builds. Modern verbose
  logs are gated by the same
  cfg (Mesa uses `MESA_LOG=null`/`/dev/null` when disabled). `launcher.log`
  records actions/status (never tokens); log writer uses `O_NOFOLLOW`+`fchmod`
  0644.
- Diagnostic markers for IME: `[glfw] I-beam field click -> SDL_StartTextInput`,
  `[sdl] menu click probe -> StartTextInput`,
  `[sdl] menu touchpad -> StartTextInput`, plus `sdl.log` StartTextInput/panel/
  result/`enterAssign` lines.
- If text fields do not open the keyboard, tap **Touchpad** as a fallback on
  the focused field and reinstall the latest package so rebuilt GLFW shims
  sync.
- For Minecraft crashes use **Settings → Crash report** (redacted viewer;
  Cross/QR opens prefilled GitHub issue; never reads `account.json`,
  `settings.cfg`, `launcher.log`, `java.log`).
- Microsoft sign-in doesn't work at the moment; Play uses offline when no saved
  account is available or the user confirms offline; the sign-in setup remains
  documented for when it works again. No new
  version notice: keep Quiet startup check on or run Check for updates manually;
  Experimental warning: version not on hardware-confirmed list; `Not supported yet`:
  see version limits.
- JVM diagnostic logging (v1.20, `Diagnostic logging` on): `src/jvm_runner.cpp`
  logs three `jvm: diag ...` lines to `launcher.log` after VM creation:
  `processors runtime=<Runtime.availableProcessors> osbean=<OS bean>
  active_processor_count=<flag>`, `threads gc=<ParallelGCThreads>
  gc_concurrent=<ConcGCThreads> jit=<CICompilerCount> total=<live threads>`,
  and `gc_flags parallel=... g1=... serial=... tiered=...`. Local evidence
  shows the Orbis JVM sees 6 CPUs (GC Parallel Workers 6, CICompilerCount 3)
  while F3 `CPU: 1x` comes from OSHI sysctl/FFM failure; no launch flag was
  added. No `-Xlog:os=info` (mapping hitch) — existing `gc.log` has the same
  `CPUs: 6 total, 6 available` line.
- Startup timing baseline: launcher logs show roughly 40 s from offline Play to
  game display on PS4 Slim (down from ~50 s after disabling verbose Orbis JDK
  native tracing): JVM create/lookup to `Main` ~6.5 s, `Main` to
  `CrashReport.preload` ~9 s, Datafixer + `Bootstrap.bootStrap`/client
  bootstrap to Environment ~23 s, window + first resource reload ~4 s; remaining
  time is Java class loading/bootstrap/JIT. `orbis_set_debug_log` trace used to
  write 84k lines / 8 MiB in 18 s per launch and is now opt-in via
  `/data/tessel/jvm_native_debug`. CDS was considered and cancelled by the
  owner.
- If closing from the PS button ends in `CE-34878-0`, verify
  `sceGnmSubmitDone()` is still called once per present (default); only use
  `ORBIS_SUBMIT_DONE=0` for diagnostic debugging.
- If display shows stale rows/stripes after a CPU-written overlay, check
  `clflush`/`sfence` on touched scan-out cache lines (ONION memory is cached).
- Legacy PS4 file issues: use `src/fs_util.h` (`tessel_file_size`,
  `tessel_stat_mode`, `tessel_lstat_mode`, `tessel_open_atomic_temp`) — never
  raw `st_size`/`lstat()`/`st_mtime` or fixed temp names.

## History

Detailed round diaries and historical release notes live in
[`docs/history/`](docs/history/README.md); each file links back here:

- [Round 1 — early releases v1.00–v1.08](docs/history/round-1.md): repository
  rename/deployment, version-compat LWJGL 3.2.2, loading screen, bundled
  runtime/PRXs, 1.08 rebuilt PRXs.
- [Round 2 — v1.09](docs/history/round-2.md): relaunch, async workers, auth
  refresh, HTTP hardening, PS4 file/stat ABI, fsync/temp sweep, legacy log
  gating, 1.16.5 shutdown-hook relaunch, 26.3 OOM/VA fixes.
- [Round 3 — v1.10](docs/history/round-3.md): Fabric profiles, per-profile
  RAM/JVM/rename/delete, screenshot viewer, background SHA-1 install integrity,
  native TLS/contract/diagnostics parity, OpenAL 3D/HRTF, CI/version tooling.
- [Round 4 — v1.11](docs/history/round-4.md): redacted crash report viewer,
  background world manager/backups, resource pack manager, play stats/settings
  backup, optional Fabric API installer, version compatibility sweep (no native
  PRX changes).
- [Round 5 — v1.12](docs/history/round-5.md): GLFW native sets/version gating,
  What's new, profile colors, hash-verified world backups/safety backups,
  OpenAL high-priority mixer, crash-viewer/audio fixes.
- [Round 6 — v1.13](docs/history/round-6.md): GitHub release update checker,
  Confirmed/Experimental/Not supported labels, freetype mapping, same-version
  native verification, menu IME trigger, prefilled redacted crash issue URL,
  26.1/26.2 audit.
- [Round 7 — v1.14](docs/history/round-7.md): GLFW 3.4.1 shim/GLFWVulkan and
  3.4.1 native set, 26.1 OpenGL + 26.2 Vulkan confirmed, Java 25 Unsafe flag,
  OpenAL 3.4.1 entry points, `--graphicsBackend vulkan`.
- [Round 8 — v1.15](docs/history/round-8.md): LWJGL 2.9.x for 1.6.4–1.12.2,
  owned Java platform layer/bridge PRX and compat jar, unsealed classpath
  copy, 1.6.4 virtual assets, crash-report QR code.
- [1.14 issue fixes (`fix-issues`)](docs/history/fix-issues-1.14.md):
  multiplayer SRV DNS (`dns.conf` + jdkpatch base), restore 768M default heap.
- [Round 9 — v1.16](docs/history/round-9.md): profile folder permissions,
  Modrinth browser, optional Sodium + Iris, opt-in IME chat confirm mode, D-pad
  Left = Shift, Mesa NIR/realloc/SMEM shader fixes.
- [Round 10 — v1.17](docs/history/round-10.md): dark-green theme palette
  (`src/tessel_theme.h`), app-icon brand mark, crash/settings QR overlays,
  Microsoft sign-in QR, privacy/redaction/contrast tests.
- [Issue #5 — v1.18](docs/history/issue-5-1.18.md): Modrinth environment
  parsing fix, existing Fabric API support, notices/What's New/build/diagnostics
  updates, live pin verification.
