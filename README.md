<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/branding/tessel/png/lockup_horizontal_dark_1600x480.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/branding/tessel/png/lockup_horizontal_light_1600x480.png">
  <img alt="Tessel — console launcher and runtime" src="assets/branding/tessel/png/lockup_horizontal_dark_1600x480.png" width="680">
</picture>

# Tessel

**A native PS4 launcher and runtime for Minecraft: Java Edition.**

[![Latest release](assets/badges/latest_release-v1.23.svg)](https://github.com/MaCHeaMaRoBi/tessel/releases)
[![Previous release](assets/badges/previous_release-v1.22.svg)](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.22)
[![Platform](assets/badges/platform-PS4_Orbis.svg)](#requirements)
[![License](assets/badges/license-GPL-3.0-only.svg)](LICENSE)

[Features](#-features) · [Install](#-quick-start) · [Controls](#-controls) · [Versions](#-supported-versions) · [Sign-in](#-microsoft-sign-in-setup) · [Build](#-build-from-source) · [Help](#-troubleshooting--logs)

</div>

Tessel brings **Minecraft: Java Edition** to the PS4 without Linux, a PC, or game streaming. It pairs an owned C/C++ controller-friendly launcher with a custom PS4 native stack: Orbis OpenJDK 25, Mesa RADV Vulkan, SDL3/GLFW shims, OpenAL audio, and a verified downloader/installer.

> [!IMPORTANT]
> Tessel does not include Minecraft game files, mods, or account credentials. Microsoft sign-in doesn't work at the moment, so Play Offline is the way to play. When online Play is available it requires your own Microsoft account that owns **Minecraft: Java Edition**; game files are downloaded only from Mojang's official servers.

## ✨ Features

| Feature | What you get |
| :--- | :--- |
| 🎮 **Controller-first launcher** | Navigate the whole launcher with a DualShock 4; the default PS4 keyboard opens automatically for text fields. |
| 🖱️ **Optional USB mouse + keyboard** | Turn on **Settings → Controls → Mouse and keyboard** to play with a USB mouse and keyboard alongside the pad; Off by default. USB keyboard tested on 26.1 only; USB mouse and other versions untested. |
| ⚡ **Native Vulkan graphics** | RenderPearl through Mesa RADV/Orbis WSI at **1920×1080** and **60 FPS**, with Fancy visual settings kept. |
| 📦 **Verified installs** | SHA-1 and exact-size verification, resumable downloads, strict HTTPS allowlists and Mojang-only game files. |
| 🧩 **Profiles & Fabric** | Per-profile RAM, resolution (1080p/720p), JVM options, accent colors, play stats, optional Fabric Loader and Fabric API installation. |
| 🌍 **Worlds & screenshots** | Hash-verified world backups with automatic safety backups, plus an in-launcher PNG screenshot viewer. |
| 🛠️ **Crash reports & updates** | Redacted crash viewer with a Report a bug QR overlay for prefilled GitHub issue drafts, GitHub release update checking and a quiet startup toggle. |
| 💾 **Settings backup & resource packs** | Export/import safe launcher settings and enable/disable local resource packs without editing files by hand. |
| 🏷️ **Clear version status** | `Confirmed`, `Experimental` and `Not supported yet` labels, with a launch warning on Experimental versions. |
| 🔓 **FTP-friendly profile folders** | Profile game folders/subfolders are `0777` and launcher-created files `0666`, with a one-time migration for existing profiles. |
| 🧱 **Modrinth browser** | Browse Mods, Shaders and Resource packs from a profile, search with the PS4 keyboard, verify SHA-512/SHA-1 and remove only Tessel-installed files. |
| 🎨 **Optional Sodium + Iris** | One-tap pinned install for 22 Fabric versions from `1.16.5` to `26.4.1` (`26.4.1` uses the opt-in Experimental OpenGL backend), with an explicit 1024 MB RAM-raise offer and clear refusal on `1.21.5` and Vulkan-only targets. |

## 📸 Screenshots

| Home | Profile detail |
| :---: | :---: |
| <img src="docs/screenshots/home.png" alt="Tessel Home screen" width="440"> | <img src="docs/screenshots/profile-detail.png" alt="Tessel profile detail with high-memory warning" width="440"> |
| **Browse Modrinth** | **Controls** |
| <img src="docs/screenshots/modrinth.png" alt="Tessel Browse Modrinth screen" width="440"> | <img src="docs/screenshots/controls.png" alt="Tessel Controls screen" width="440"> |

*Rendered from the same launcher UI code used on PS4 with example data. No player names or server addresses are shown.*

## 📊 Current status

| Channel | Version | Branch | Status |
| :--- | :---: | :---: | :--- |
| ✅ Stable release | **v1.23** | `round16` | Unreleased test package awaiting PS4 confirmation; in-game D-pad Left middle click (pick block), profile RAM warning above 1024 MB, and screenshot viewer loading race fixed. Only `libSDL3.so` rebuilt natively; existing confirmed behavior unchanged; USB mouse still untested. |
| 🏷️ Previous release | **v1.22** | tag `v1.22` | Released (PS4-tested); data-safety fixes for world delete/restore, mod downloads and cancelled sign-in saving. |
| 🏷️ Older release | **v1.21** | tag `v1.21` | Released; 26.3 forced-Vulkan crash-loop fix, options patch reporting, override visibility/disable, crash hints, hidden Resolution row, L2 Shift quick-move. |
| 🏷️ Older release | **v1.20** | tag `v1.20` | Released; expanded Sodium + Iris versions, 26.4.1 opt-in OpenGL, RAM-raise offer, USB input, CPU diagnostic, Accounts notice, 720p cursor scale. |
| 🏷️ Older release | **v1.19** | tag `v1.19` | Hardware-confirmed; available for rollback |
| 🏷️ Older release | **v1.18** | tag `v1.18` | Hardware-confirmed; available for rollback |
| 🏷️ Older release | **v1.17** | tag `v1.17` | Available for rollback |
| 🏷️ Older release | **v1.16** | tag `v1.16` | Available for rollback |
| 🏷️ Older release | **v1.15** | tag `v1.15` | Available for rollback |
| 🏷️ Older release | **v1.14** | tag `v1.14` | Available for rollback |
| 🏷️ Older release | **v1.13** | tag `v1.13` | Available for rollback |
| 🏷️ Older release | **v1.12** | tag `v1.12` | Available for rollback |

**1.14 release (historical):** Round 7 added hardware-confirmed support for Minecraft `26.1` (GLFW 3.4.1 + OpenGL) and `26.2` (GLFW 3.4.1 + GLFWVulkan). The 1.14 package was `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256 `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347` (FTP readback matched; exact copy preserved in `.work/v1.14_release_new.pkg`). **v1.13** remains available for rollback (Round 6; SHA-256 `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`), and **v1.12** remains available for rollback.

**1.15 release (historical):** Round 8 adds hardware-confirmed support for Minecraft `1.6.4`, `1.7.10` and `1.12.2` using the new optional `LWJGL 2.9.x` native set (`/data/tessel/natives-lwjgl/2.9.x/`); other numeric `1.6.4`–`1.12.2` releases map to the same family as **Experimental**. Official LWJGL 2 jars still download from Mojang; a small owned compat jar and bridge PRX provide the PS4 platform layer. Because the official jars seal the `org.lwjgl` packages, the launcher derives an unsealed classpath copy under `/data/tessel/tmp/lwjgl2-unsealed/` at launch while leaving the official jars unchanged and SHA-1 verified. The crash report page now shows a QR code for the GitHub issues page. Existing Confirmed versions and native PRXs are unchanged. This release is **1.15**; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` has SHA-256 `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11` (FTP readback matched; exact copy preserved in `.work/v1.15_release_new.pkg`).

The **v1.13** release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256 `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`. Package hashes can differ between rebuilds because of PKG container metadata; the released 1.14 file is the hardware-tested build.

**1.16 release (historical):** Round 9 adds profile folder permissions, a Modrinth browser, one-tap Sodium + Iris install for supported OpenGL Fabric versions, opt-in IME chat-confirm mode, a README OptiFine FAQ, D-pad Left = Shift, and a rebuilt `libSDL3.so` with a safe large-chunk `realloc` fix, upstream Mesa NIR memory-corruption fixes, the NIR phi-serialization repair and the Mesa GFX6/7 SMEM constant-load clamp. Hardware-confirmed on PS4 for BSL/ComplementaryReimagined shader rendering on Minecraft **26.1 only** (Fabric 26.1 + Sodium 0.8.7 + Iris 1.10.9); all other shader versions remain Experimental. The 1.16 release package is this build; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256 is `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce` (FTP readback matched; exact copy preserved at `.work/v1.16_release_new.pkg`), with released `libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324`. The clean release package matched the console-tested package contents exactly (51 extracted files plus `param.sfo`/`icon0.png`); no new version IDs were added to `MC_CONFIRMED_VERSIONS`.

**1.23 test package:** Round 16 maps **D-pad Left** to a **middle click (pick block)** during in-world gameplay only; in menus D-pad Left still moves the cursor and **L2 (hold)** remains Shift quick-move. Opening or closing a menu while D-pad Left is held releases the pad middle click without leaving it stuck, and a middle button held on a USB mouse is not released. Profiles set above 1024 MB now show a short warning line: **More memory can cause crashes on PS4. 768 or 1024 MB works best.** (settings are not changed). The screenshot viewer now ignores stale image decodes when leaving or switching screenshots or profiles while an image is loading. Only `libSDL3.so` was rebuilt natively; the launcher-side controls docs, Controls page, What's New and tests are updated. The launcher/package version **1.23** is an unreleased test package on `round16`; built test package SHA-256 `c5a18618ab961d41eee9252cb79e092ddfe840e3242ca785af41e780d56d83b1` (uploaded to `/data/pkg/` with matching FTP readback; copies `.work/v1.23_test_package.pkg` / `.work/v1.23_test_readback.pkg`). No new confirmed versions and existing confirmed behavior, controls, paths and launch arguments are unchanged apart from the in-game D-pad Left pick block mapping.

**1.22 release (historical):** Round 15 is a launcher-side data-safety update. World delete now moves the world aside in one rename before removing files and ignores cancel after that commit; restore cancels cleanly before its swap, recovers the original world if interrupted mid-swap, and startup cleans hidden delete/restore/backup staging leftovers safely. Modrinth and Fabric/Fabric API downloads remove partial or staged files on cancel and install nothing; once the final verified install step starts, cancel is hidden and refused. A cancelled sign-in or token refresh never writes `/data/tessel/account.json` (the save is atomic with the cancellation check), and saved-account startup refresh now runs with a valid generation. The **1.22** package is released from `main`/tag `v1.22`; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256 is `179f08bedcee24d03f918115b9ebcec44edbc2ca15409ca17584ac6f9d46e9cf` (uploaded to `/data/pkg/` with matching FTP readback; exact tested copy attached to the GitHub release and preserved at `.work/release-v1.22/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.22_test_package.pkg`; documented in `HANDOFF.md`). The user tested this package on PS4 and confirmed it passed. No native PRX changed and existing confirmed behavior/`MC_CONFIRMED_VERSIONS` (29 IDs) are unchanged.

**1.20 release (historical):** Adds an Accounts screen notice that Microsoft sign-in is currently unavailable and Play Offline is the way to play (the sign-in code remains intact), opt-in Diagnostic logging output for the JVM processor count and GC/JIT thread counts (`Runtime.availableProcessors`, `OperatingSystemMXBean`, `ParallelGCThreads`, `ConcGCThreads`, `CICompilerCount`; F3 `CPU: 1x` was traced to cosmetic OSHI reporting while the Orbis JVM already sees 6 CPUs, so no `-XX:ActiveProcessorCount` launch flag was added), optional USB keyboard/mouse support via the public PS4 `libSceKeyboard`/`libSceMouse` sysmodules, resolution-scaled software cursor (720p cursor now matches the 1080p on-screen size), and a two-tone brand wordmark in the launcher header/loading screen (`tes` in Mist `#F2FFF6`, `sel` in Lime `#C6FF3D`, matching the brand kit). USB input is controlled by **Settings → Controls → Mouse and keyboard** (Off by default) and **Mouse sensitivity** (Low/Normal/High); pad input still works alongside it, direct typing works when a USB keyboard is connected while Touchpad still opens the default PS4 IME, unplugging releases held keys/buttons, and pad mapping/IME/cursor remain unchanged when Off. **USB input status:** USB keyboard was tested on Minecraft 26.1 only; the USB mouse has never been tested, and USB input was not tested on other versions; USB input is not marked hardware-confirmed. `libSDL3.so`, `libvulkan.so.1` and `libglfw322.so`/`libglfw340.so`/`libglfw341.so` were rebuilt in Round 12 and `libspirv-cross.so` was relinked in Round 13 (six PRXs changed since v1.19; exact new hashes and old→new values are in `HANDOFF.md`/`native/README.md`). Launcher menus remain pad-driven (no launcher mouse pointer yet). This release also includes Round 13: expanded pinned Fabric API + Sodium + Iris one-tap installs for 15 more OpenGL-family versions (`1.16.5`, `1.18.2`, `1.19.4`, `1.20.5`, `1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.10`; all newly supported shader versions stay Experimental, never Confirmed), an opt-in per-profile **Graphics backend** setting shown only for `26.4.1` (`Vulkan` default unchanged, `OpenGL (Experimental)` via `--graphicsBackend opengl` and `preferredGraphicsBackend:"opengl"` on the existing Modern SDL set; the Sodium + Iris confirm page explicitly switches a 26.4.1 profile to OpenGL), and an explicit Sodium + Iris confirmation offer to raise profile RAM below 1024 MB to 1024 MB (three choices: Raise RAM + install, Install without changing RAM, Cancel; never silent; existing 512–1536 MB cap respected). `1.21.5` stays refused (Sodium beta-only) and `26.2`/`26.3`/other `26.4.x` stay Vulkan-only and not supported for shaders. A clean 1.20.1 shader exit no longer opens a false crash page when Iris logs the handled `xdg-open` error from **Open Shader Pack Folder**. A 26.4.1 OpenGL startup SIGSEGV inside SPIRV-Cross was fixed by relinking `libspirv-cross.so` with Orbis TLS (`orbis_tls.c` + TLS relocation patch); this is the only native PRX rebuilt in Round 13. Shaders were hardware-tested on `26.1`, `1.20.1`, `1.21.1` and `26.4.1` (OpenGL opt-in); all other shader versions remain Experimental and untested, and `MC_CONFIRMED_VERSIONS` is unchanged (29 IDs). The 1.20 launcher/package version was released from `main`; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256 is `2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd` (uploaded to `/data/pkg/` with matching FTP readback; exact tested copy `.work/v1.20_test_shaders_more.pkg` attached to the GitHub release). 26.4.1 OpenGL remains Experimental, slower than Vulkan and memory-heavy; switching BSL profiles in-game can exhaust Mesa/driver memory (choose the profile before loading a world or restart, or try 720p/lighter packs).

**1.21 release (historical):** Round 14 is a launcher-side support and robustness update plus the L2 Shift `libSDL3.so` rebuild (menu/inventory Shift quick-move moved from D-pad Left to **L2**; D-pad Left moves the cursor again, and gameplay sneak remains on Circle). The per-launch options patch now logs the profile, game folder and written `renderDistance`/`simulationDistance` values on success, and keeps launching with a launch-screen notice plus a specific log reason on failure (non-regular, unreadable, read-only, oversized or temp/rename errors); the options file and game `--gameDir` use the same per-profile folder for default, named, Fabric and pre-1.6 profiles. Advanced overrides (`runtime_env.cfg`, extra `jvm_extra.txt` lines, and active profile JVM args) are reported at startup and before each launch with key names only (never values), shown as **Advanced overrides active** in Settings and on the crash page, included as key names in the redacted crash report and bug-report URL, and `runtime_env.cfg` can be reversibly renamed to `runtime_env.cfg.disabled` from Settings with confirmation; `jvm_extra.txt` is never edited. The 26.3 Modern SDL family now launches with `--graphicsBackend vulkan`, avoiding the post-crash/options reset to OpenGL that caused a 26.3 startup crash loop (26.2 already did; 26.4.1 default Vulkan and opt-in OpenGL are unchanged). The crash page adds a plain Vulkan out-of-memory hint (try 720p, render distance 6, keep memory at 768 MB) and an OpenGL-fallback hint after a crash (`resetting preferred graphics API to Default` / `SPVC_ERROR_OUT_OF_MEMORY`), the Resolution row is hidden for LWJGL 2/pre-1.6 profiles, and issue templates plus `CONTRIBUTING.md` ask for logs and never tokens or `account.json`. No native PRX changed in Round 14; the only native difference from v1.20 is the staged `libSDL3.so` L2 commit. Existing hardware-confirmed behavior and `MC_CONFIRMED_VERSIONS` (29 IDs) are unchanged; no new version IDs are marked Confirmed. The **1.21** package is released from `main`/tag `v1.21`; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256 is `4c109e321fd46d2a71a1dbb5bf4daa6d9213d225ba03f8ebf6abb3fed20c1a54` (uploaded to `/data/pkg/` with matching FTP readback; exact tested copy attached to the GitHub release and preserved at `.work/release-v1.21/IV0000-TESS00001_00-TESSEL0000000000.pkg` / `.work/v1.21_test_package.pkg`; documented in `HANDOFF.md`). The user tested this package on PS4 and confirmed it passed (26.3 works).

**1.19 release (historical):** Adds support for `26.3-snapshot-1`, `26.3-snapshot-2` and `26.3-snapshot-3` on the existing GLFW 3.4.1/GLFWVulkan native set (Vulkan backend, no new native set or spng module), and pre-1.6 releases `1.0`–`1.5.2` through an owned `LegacyLaunch` applet launcher, `pre-1.6` `map_to_resources` materialization into each profile's `resources/` folder and legacy performance options. Hardware-confirmed on PS4 in 1.19: `26.3-snapshot-1`..`3` and pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7`, `1.5.2`; the remaining pre-1.6 releases `1.2.1`, `1.2.2`, `1.2.3`, `1.2.4`, `1.3.1`, `1.4.2`, `1.4.4`, `1.4.5`, `1.4.6` and `1.5.1` remain **Experimental**. Pre-1.6 supports offline singleplayer only (legacy online auth/skins remain unsupported); `1.6.1`/`1.6.2`, alpha/beta and the `1.5` snapshot remain unsupported. This package also fixes the pre-1.6 canvas startup check (`LegacyLaunch$TesselCanvas`), adds an owned `sun.font.PlatformFontInfo` `java.desktop` patch for pre-1.6 AWT font drawing (preloading the JRE FreeType module), initializes Scene2D's frame-buffer count/index before rendering so launcher text cannot disappear from stale heap contents, updates `THIRD_PARTY_NOTICES.md`, refreshes What's New, rebuilds the owned `tessel-lwjgl2-compat.jar` with `LegacyLaunch`, and adds the 9 confirmed IDs (`MC_CONFIRMED_VERSIONS` now has 29 IDs). It also adds the per-profile **Resolution** changer (`Profiles → profile → Resolution`, 1920×1080 default or 1280×720, stored as `resolution=<profile>|<name>`; applies on the next launch for LWJGL 3 profiles; 26.4.1 also lists 720p/1080p in the Video menu; higher resolutions use more GPU memory and may crash the Vulkan versions — see issues #3 and #6), rebuilding `libSDL3.so` and `libglfw322.so`/`libglfw340.so`/`libglfw341.so` with per-PRX launch-environment propagation. This release was package version **1.19**; the released `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256 is `918b4b09fbdc42f84d2e54f5bbeecf4ec12c1d19233f6d5a5da947d48c6844f1` (FTP readback matched; exact tested copy preserved at `.work/v1.19_release_new.pkg` and attached to the GitHub release). Its extracted contents matched the console-tested `/data/pkg/` package exactly.

**1.18 release (historical):** Fixes issue #5 (Sodium + Iris pinned installs on all supported OpenGL Fabric versions) by fixing Modrinth environment parsing: the API value `client_or_server_prefers_both` (29 characters) was truncated to a 24-byte buffer and rejected, and overlong allowlisted fields now fail parsing instead of silently truncating. Unknown environment values are rejected with a clear log line naming the value, and pinned-install errors now name the failed check (environment, loader, game version or hash) instead of a generic version mismatch. All four pinned Fabric API versions and the pinned Sodium/Iris versions were re-checked against the live Modrinth API with no pin changes; SHA-512/SHA-1/size verification is unchanged. This package also updates `THIRD_PARTY_NOTICES.md`, rewrites What's New, requires `TESSEL_VERSION` at build time (no stale fallback), keeps an existing Fabric API jar installed from the profile page instead of reporting a conflict, and makes Diagnostic logging list every verbose native log file (`sdl.log`, `mesa.log`, `vk_shim.log`, `gl.log`, `glfw.log`, `dlopen.log`, `openal.log`, `jit.log`, `lwjgl2.log`). No native PRXs or staged assets changed and `MC_CONFIRMED_VERSIONS` still has the 20 confirmed IDs. The 1.18 release used `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256 `24d01b2d73d623c41740e1b46263740aaa4709eb4112e318c419814caef9b2c4` (FTP readback matched; exact copy preserved at `.work/v1.18_release_new.pkg`). The clean release package matched the console-tested package contents exactly (51 extracted files plus `param.sfo`/`icon0.png`); no new version IDs were added to `MC_CONFIRMED_VERSIONS`.

**1.17 release (historical):** Round 10 applies a dark-green launcher palette sampled from the app icon/brand kit (`src/tessel_theme.h`, the single theme file) across every launcher page, with contrast-tested text and distinct semantic states, and replaces the top-left placeholder `ps` tile with the app icon 5x5 tile mark; the crash report's Report a bug action opens a large centered QR overlay (Cross or Circle closes) encoding the prefilled GitHub issue URL with the redacted crash/log summary, Settings → Report a bug opens the same overlay with a generic bug template, and the Microsoft sign-in waiting screen shows a scannable QR code for the verification URL alongside the device code. It also fixes the report-QR close repaint artifacts and keeps the backdrop rim highlight inside its ribbon. Layout, controls, native PRXs and console paths are unchanged. The 1.17 release used `IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256 `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543` (FTP readback matched; exact copy preserved at `.work/v1.17_release_new.pkg`). The clean release package matched the console-tested package contents exactly (51 extracted files plus `param.sfo`/`icon0.png`); no new version IDs were added to `MC_CONFIRMED_VERSIONS`.

### 🆕 What's new in 1.15

- **Minecraft 1.6.4, 1.7.10 and 1.12.2 (LWJGL 2.9.x)** — newly **Confirmed** on PS4 with a new owned bridge PRX and compat jar; official `lwjgl.jar`/`lwjgl_util.jar` stay unchanged from Mojang.
- **New native set** — optional `/data/tessel/natives-lwjgl/2.9.x/` contains `liblwjgl2.so`, `tessel-lwjgl2-compat.jar`, shared `libopenal.so` and `libjnidispatch.so` mapped by `natives_sync`; confirmed PRXs are untouched.
- **Legacy launch/assets** — version JSON `mainClass`/`minecraftArguments`, custom AWT Toolkit/Clipboard providers, 1920×1080 launch size and virtual asset materialization for Minecraft 1.6.4 (`legacy` asset index).
- **Hardware-test fixes** — LWJGL 2 big-endian input events, menu IME prefill, AWT `SunGraphics2D` chat/screenshot crash, clean Exit Game relaunch, and a heap buffer for 1.6.4 virtual-asset copying.
- **Crash report QR code** — the crash report page now renders a scannable QR code to the GitHub issues page.
- **Status** — 1.6.4, 1.7.10 and 1.12.2 are **Confirmed** after PS4 tests; other numeric 1.6.4–1.12.2 releases map as **Experimental**. 1.6.2 and earlier, alpha/beta and snapshots/pre-releases stay **Not supported yet**.
- **Prior 1.14 features remain** — 26.1/26.2 Confirmed, 26.4.1/26.3, all prior Confirmed versions and the 768 MB default Java heap.

### 🆕 What's new in 1.16

- **Profile folder permissions** — every profile game folder and its `mods`, `resourcepacks`, `shaderpacks`, `saves`, `screenshots`, `config` and `logs` folders is `0777`; launcher-created files in them are `0666`; one-time startup migration repairs existing profile folders; Minecraft runs under a permissive umask. Account/settings/config/tmp/natives/libraries/versions keep their existing modes.
- **Modrinth browser** — Profiles → profile → **Browse Modrinth**: filter Mods, Shaders or Resource packs, search through the default PS4 keyboard, install verified files with required dependencies, and remove only manifest-owned Tessel-installed files. Uses only `api.modrinth.com` and `cdn.modrinth.com` with a descriptive User-Agent and rate-limit handling.
- **Optional Sodium + Iris** — one-tap install for Fabric profiles on `26.1`, `26.1.1`, `26.1.2`, `1.21.11`, `1.20.4` and `1.20.1` (OpenGL), with performance/RAM warnings (1024 MB profile memory suggested; 512/768 MB is too low and 1280+ MB can exhaust Mesa shader-compile memory); `26.2`, `26.3` and `26.4.1` are marked not supported for shaders (Vulkan backend).
- **D-pad Left = Shift** — in menus, inventory and chests, hold D-pad Left as Shift and press Cross to quick-move items between slots (the left stick still moves the cursor left); in gameplay Circle or D-pad Left holds Shift for sneak.
- **Opt-in IME chat confirm mode** — Settings → Controls → **IME chat confirm mode**, off by default. When enabled for chat/command input, IME confirm leaves the chat box open for Minecraft suggestions, with R3 = Tab, D-pad Up/Down and R2 = Enter while active. Default Cross/Circle/R2/Touchpad mappings and menu fields are unchanged.
- **Shader stability** — `libSDL3.so` adds a safe `realloc` path for large Mesa NIR buffers on Orbis musl (fixing a heap overflow when shrinking 256 KiB mmap-backed chunks), upstream Mesa NIR memory-corruption fixes, a NIR phi-serialization repair, and a GFX6/7 SMEM fix that clamps `load_constant` offsets against shader constant-data size (BSL's dynamically indexed `denseFogColor[isEyeInWater - 2]` could load at byte offset `-24`, wrapping past the mapped window into a VM fault/CE-36329-3). The release PRX is built clean with no diagnostic instrumentation.
- **OptiFine FAQ** — OptiFine is not implemented; use Sodium and Iris instead.
- **Notes** — 1.6.4, 1.7.10 and 1.12.2 remain Confirmed; other versions between 1.6.4 and 1.12.2 remain Experimental; Sodium + Iris shader rendering is hardware-confirmed on **26.1 only** (all other shader versions and modded setups remain Experimental).

### 🆕 What's new in 1.17

- **Dark green launcher theme** — a single theme palette in `src/tessel_theme.h`, sampled from the app icon/brand kit and applied across every launcher page with contrast-tested text and distinct semantic states.
- **App icon brand mark** — the header and loading screen use the app icon's 5x5 tile grid instead of the placeholder `ps` tile.
- **QR code and bug reporting** — the crash viewer's **Report a bug** action and **Settings → Report a bug** open a large centered QR overlay for a prefilled GitHub issue (crash reports include the redacted crash/log summary); the Microsoft sign-in waiting screen shows a QR code for the public device-login URL alongside the device code.
- **Testing fixes** — closing a report QR overlay now repaints the background cleanly, and the thin backdrop rim stays inside the wider ribbon across the screen.

### 🆕 What's new in 1.18

- **Sodium + Iris fixed (issue #5)** — Modrinth's `client_or_server_prefers_both` environment is parsed correctly, so pinned Fabric API + Sodium + Iris installs work again on every supported OpenGL Fabric version.
- **Clearer pinned-check errors** — errors now name the failed check (environment, loader, game version or hash) instead of a generic version mismatch, and unknown environment values are logged with the value.
- **Existing Fabric API jars** — a Fabric API jar already installed from the profile page is kept and used instead of blocking the one-tap Sodium + Iris install.
- **Diagnostics and notices** — Settings → Diagnostic logging now lists every verbose native log file, and third-party notices were updated for the packaged assets.
- **Build check** — `TESSEL_VERSION` is required at build time instead of falling back to a stale version.

### 🆕 What's new in 1.19

- **26.3 snapshots 1-3 (Confirmed)** — `26.3-snapshot-1`, `-2` and `-3` run on the staged GLFW 3.4.1/GLFWVulkan set with `--graphicsBackend vulkan` and are hardware-confirmed on PS4; no new native PRX or spng module was needed. `26.3-snapshot-4+` keep the Modern SDL path.
- **Pre-1.6 1.0-1.5.2 (hardware-confirmed selected releases)** — `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7` and `1.5.2` are PS4-confirmed; the other listed pre-1.6 releases remain Experimental. An owned `LegacyLaunch` bypasses the Java 25-incompatible launchwrapper/AWT main; a pre-1.6-only `java.desktop` `PlatformFontInfo` patch preloads the JRE FreeType module and restores AWT font drawing for the old missing-texture placeholder; the `pre-1.6` `map_to_resources` index is materialized into each profile's `resources/` folder; legacy performance options are applied. Offline singleplayer only; legacy online auth/skins remain unsupported.
- **Still unsupported** — `1.6.1`/`1.6.2`, alpha/beta, the `1.5` snapshot and other legacy snapshots/pre-releases remain refused.
- **Launcher text rendering fix** — Scene2D's frame-buffer count/index are now initialized before any draw, preventing launcher text from disappearing after a restart or package update (issue #7).
- **Resolution changer** — Profiles → profile → Resolution cycles 1920×1080 (default) and 1280×720 per profile; LWJGL 3 profiles get matching launch arguments, EGL sizing and window/framebuffer sizing, 26.4.1 also lists 720p/1080p in the Video menu, and higher resolutions use more GPU memory (may crash the Vulkan versions — issues #3 and #6). LWJGL 2/pre-1.6 stay at 1080p.
- **Notes** — untested mapped versions stay Experimental until individually confirmed on PS4; existing confirmed versions stay supported; `libSDL3.so` and the three `libglfw*.so` shims were rebuilt for the resolution launch-env propagation, and `OptiFine` is not supported.

### 🆕 What's new in 1.20

- **Accounts notice** — the Accounts screen now clearly states that Microsoft sign-in is currently unavailable and Play Offline is the way to play; the sign-in flow/code is kept for when it returns.
- **CPU diagnostic** — with Diagnostic logging on, Tessel logs the JVM's processor count and GC/JIT thread counts (`Runtime.availableProcessors`, OS bean count, `ParallelGCThreads`, `ConcGCThreads`, `CICompilerCount`) to `launcher.log`. F3's `CPU: 1x` is a cosmetic OSHI reporting failure; the Orbis JVM already sees 6 CPUs, so no `ActiveProcessorCount` launch flag was added.
- **Optional USB mouse and keyboard** — Settings → Controls → **Mouse and keyboard** (Off by default) and **Mouse sensitivity** (Low/Normal/High). When On, a USB mouse and keyboard control Minecraft alongside the pad (WASD, mouse look/buttons/wheel, Escape pause, direct text typing); unplugging releases held keys/buttons, and with no USB keyboard connected the pad/IME/Touchpad paths are unchanged. Text fields accept direct typing when a USB keyboard is connected; Touchpad still opens the default PS4 on-screen keyboard and the system IME remains available. Launcher menus remain controller-driven.
- **720p cursor scaling** — the software cursor now scales with the scan-out height (`height / 1080`), so 1280×720 keeps the same on-screen cursor size as 1920×1080 (Mesa `wsi_orbis` and the GL fallback).
- **Brand wordmark** — the launcher header and loading lockup now draw `tessel` as `tes` in Mist (`#F2FFF6`) + `sel` in Lime (`#C6FF3D`), matching the banner/wordmark in `assets/branding/tessel/`.
- **More Sodium + Iris versions (Experimental)** — one-tap pins added for `1.16.5`, `1.18.2`, `1.19.4`, `1.20.5`, `1.20.6`, `1.21`–`1.21.4` and `1.21.6`–`1.21.10` on top of the existing `26.1.x`, `1.21.11`, `1.20.4` and `1.20.1` pins. Every newly supported version remains Experimental; `1.21.5` stays unsupported (Sodium has beta builds only), and `26.2`, `26.3` and other `26.4.x` stay Vulkan-only.
- **26.4.1 OpenGL backend (Experimental)** — a per-profile **Graphics backend** row appears only for `26.4.1` profiles. Default stays Vulkan and the default launch is unchanged; choosing OpenGL (or confirming the Sodium + Iris installer for `26.4.1`) adds `--graphicsBackend opengl` and `preferredGraphicsBackend:"opengl"` on the existing Modern SDL native set (`libSDL3.so` EGL/zink plus the existing LWJGL OpenGL/SPIRV-Cross libraries). `libspirv-cross.so` was relinked with Orbis TLS to fix a startup SIGSEGV in SPIRV-Cross; no other native PRX changed in Round 13. 26.4.1 OpenGL was hardware-tested with shaders and remains Experimental; it is slower and uses more memory than Vulkan.
- **Shader RAM offer** — when installing Sodium + Iris on a profile below 1024 MB, the confirmation page offers three choices: **Raise RAM to 1024 MB + install**, **Install without changing RAM**, or **Cancel**. RAM changes only on the explicit confirmed action and is saved with the profile; nothing changes silently and the 512–1536 MB cap is respected. 1280+ MB keeps the OOM-risk warning.
- **Shader exit and SPIRV-Cross fixes** — handled Iris **Open Shader Pack Folder** errors no longer open a false crash page after a clean 1.20.1 exit, and `libspirv-cross.so` was relinked with Orbis TLS so 26.4.1 Experimental OpenGL no longer crashes at startup in `spvc_context_create_compiler`. `libspirv-cross.so` is the only native PRX changed in Round 13.
- **Native scope and test status** — six PRXs changed since v1.19: `libSDL3.so`, `libvulkan.so.1`, `libglfw322.so`, `libglfw340.so` and `libglfw341.so` in Round 12, plus `libspirv-cross.so` in Round 13 (`liblwjgl2.so` unchanged; LWJGL2/pre-1.6 consume the same SDL events). **USB input status:** USB keyboard was tested on 26.1 only; the USB mouse has never been tested, and USB input was not tested on other versions (USB input is not marked hardware-confirmed). Shader rendering was hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in); all other shader versions remain Experimental and untested.

### 🆕 What's new in 1.21

- **L2 Shift quick-move** — in Minecraft menus and inventory, hold **L2** as Shift and press Cross to quick-move items; **D-pad Left** moves the cursor left again, and gameplay sneak remains on **Circle**.
- **Options patch reporting** — successful launches log `profile`, `gameDir`, `renderDistance` and `simulationDistance` to `launcher.log`; failures keep launching, log the specific reason, and show a launch-screen notice. Read-only, non-regular, unreadable, oversized and temp/rename failures are handled.
- **Advanced overrides visibility** — startup and each launch log active override key names only (never values); Settings and the crash page show **Advanced overrides active**; the redacted crash report and bug-report URL include only key names; Settings can reversibly rename `runtime_env.cfg` to `runtime_env.cfg.disabled` with confirmation. `jvm_extra.txt` is never edited.
- **Crash and profile guidance** — 26.3-family profiles force Vulkan at launch to avoid the crash-reset loop back to OpenGL; Vulkan `VK_ERROR_OUT_OF_DEVICE_MEMORY` / descriptor-pool failures show a plain hint to try 720p, render distance 6 and 768 MB memory; the crash page also hints when the game switched to OpenGL after a crash (`SPVC_ERROR_OUT_OF_MEMORY`); the Resolution row is hidden for LWJGL 2/pre-1.6 profiles where it does nothing.
- **Support docs** — bug and feature request issue templates now request Tessel/Minecraft/profile, console model, firmware, GoldHEN, Diagnostic logging, the `options patch:` line and logs, with a reminder never to paste tokens or `account.json`; a short `CONTRIBUTING.md` covers tests and PR rules.
- **Scope** — launcher-side only plus the already-staged L2 Shift `libSDL3.so` rebuild; no native PRX changes in Round 14, no new confirmed versions, and existing confirmed behavior is unchanged.

### 🆕 What's new in 1.22

- **World delete and restore** — delete moves the world aside in one rename before removing files and ignores cancel after that point, so a world is never left half-deleted. Restore cancels cleanly before the swap and recovers the original world if interrupted; leftover hidden staging folders are cleaned safely on the next start.
- **Modrinth and Fabric downloads** — cancel removes partial or staged files and installs nothing. Once the final verified install step starts, cancel is hidden and refused. Fabric libraries and Fabric API jars are staged and verified before installation.
- **Sign-in safety** — a cancelled sign-in or token refresh never saves `/data/tessel/account.json`; saving is atomic with the cancellation check.
- **Scope** — launcher-only Round 15; no native PRX changed, controls/paths/launch arguments are unchanged, existing confirmed versions remain unchanged, and Microsoft sign-in is still unavailable.

### 🆕 What's new in 1.23

- **In-game pick block** — D-pad Left sends a middle click (pick block) during in-world gameplay only.
- **Menus unchanged** — D-pad Left still moves the cursor in menus and L2 (hold) remains Shift quick-move.
- **Safe transitions** — opening or closing a menu while D-pad Left is held releases the pad middle click without leaving it stuck, and a middle button held on a USB mouse is not released.
- **High-memory warning** — profiles set above 1024 MB show: "More memory can cause crashes on PS4. 768 or 1024 MB works best." Existing settings are not changed.
- **Screenshot viewer** — leaving or switching screenshots or profiles while an image is loading no longer races the decoder; stale decodes are discarded and the current selection loads cleanly.
- **Scope** — only `libSDL3.so` was rebuilt natively; controls, paths, launch arguments and existing confirmed versions are unchanged.

## ✅ Supported versions

Tessel labels every Minecraft version so you know what to expect:

- ✅ **Confirmed** — tested on PS4 hardware.
- 🟡 **Experimental** — maps to a supported native family, but is not hardware-confirmed; launching shows a warning.
- ⛔ **Not supported yet** — refused with a clear message; Tessel does not download, launch or count a play.

### Confirmed on PS4

- **Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** 26.4.1, 26.3, 1.16.5, 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11, 24w03a, 1.20.5, 1.18.2, 1.19.4, 1.14 Pre-Release 3, 1.14.3-pre1, 26.1-snapshot-7, 26.1, 26.2, 1.12.2, 1.7.10, 1.6.4, 1.5.2, 1.4.7, 1.3.2, 1.2.5, 1.1, 1.0, 26.3-snapshot-1, 26.3-snapshot-2, 26.3-snapshot-3

| Native family | Confirmed Minecraft versions | Notes |
| :--- | :--- | :--- |
| Modern SDL3 | 26.4.1, 26.3 | RenderPearl Vulkan / RADV path by default; `/data/tessel/natives/`; 26.4.1 also has an opt-in Experimental OpenGL backend using the same native set |
| Legacy LWJGL 3.2.2 | 1.16.5, 1.18.2 | Exact LWJGL 3.2.2 set; `/data/tessel/natives-lwjgl/3.2.2/` |
| LWJGL 3.1.6 (GLFW) | 1.13.2, 1.14 Pre-Release 3 | OpenGL backend; `/data/tessel/natives-lwjgl/3.1.6/` |
| LWJGL 3.2.1 (GLFW) | 1.14.2, 1.14.3-pre1 | OpenGL backend; `/data/tessel/natives-lwjgl/3.2.1/` |
| LWJGL 3.3.1 (GLFW) | 1.20.1, 1.19.4 | OpenGL backend; `/data/tessel/natives-lwjgl/3.3.1/` |
| LWJGL 3.3.2 (GLFW) | 1.20.4, 24w03a | OpenGL backend; `/data/tessel/natives-lwjgl/3.3.2/` |
| LWJGL 3.3.3 (GLFW) | 1.21.11, 1.20.5, 26.1-snapshot-7 | OpenGL backend; `/data/tessel/natives-lwjgl/3.3.3/` |
| LWJGL 3.4.1 (GLFW) | 26.1, 26.2, 26.3-snapshot-1, 26.3-snapshot-2, 26.3-snapshot-3 | 26.1 OpenGL / 26.2 and 26.3 snapshots Vulkan; `/data/tessel/natives-lwjgl/3.4.1/` |
| LWJGL 2.9.x | 1.5.2, 1.4.7, 1.3.2, 1.2.5, 1.1, 1.0, 1.6.4, 1.7.10, 1.12.2 | Legacy OpenGL path over the SDL3/zink fixed-function stack; `/data/tessel/natives-lwjgl/2.9.x/` |

**Experimental** covers other versions that map to a supported native family — for example the untested pre-1.6 releases `1.2.1`–`1.2.4`, `1.3.1`, `1.4.2`, `1.4.4`–`1.4.6`, `1.5.1` (owned legacy applet launcher, offline singleplayer; legacy online auth/skins are not supported), `1.13`/`1.13.1`, `1.14 Pre-Release 1`, `1.14.4`, `1.15.2`, `1.17.1`, `1.19`, `1.20.2`, `1.20.6`, `1.21.4`, `24w14potato`, `26.1-snapshot-8+`, `26w14a`, matching `26.2` snapshots/pre-releases and matching snapshots. Other numeric Minecraft releases in `1.6.4`–`1.12.2` map to the Experimental LWJGL 2.9.x native set (`/data/tessel/natives-lwjgl/2.9.x/`) until individually confirmed. Experimental versions show `Experimental: Minecraft <id> is not hardware-confirmed on PS4.` when launched.

**Not supported yet** includes `1.6.1`/`1.6.2`, alpha/beta and pre-release/snapshot IDs (including `1.5` snapshot), old LWJGL 3.1.2 snapshots, the LWJGL 3.3.6 outlier (`25w43a`), and unknown or ambiguous families.

> [!NOTE]
> `26.1` (OpenGL) and `26.2`/`26.3-snapshot-1`–`3` (Vulkan) use the staged GLFW 3.4.1/GLFWVulkan shim set and are hardware-confirmed on PS4 (`26.3-snapshot-1`–`3` confirmed in 1.19); `26.3-snapshot-4` and later use the Modern SDL path. `26.4.1` remains Vulkan by default; its opt-in OpenGL backend is Experimental (slower and memory-heavy, hardware-tested with shaders). The LWJGL 2.9.x path is hardware-confirmed on PS4 for `1.0`/`1.1`/`1.2.5`/`1.3.2`/`1.4.7`/`1.5.2`, 1.6.4, 1.7.10 and 1.12.2.

## 🚀 Quick start

### Requirements

- PS4 with **GoldHEN** active (target: PS4 Slim, firmware 9.00, GoldHEN 2.4b18.14).
- FTP access to the console (anonymous FTP on port 2121 is used in the examples below).
- Microsoft sign-in doesn't work at the moment, so Play Offline is the way to play. Online Play, when it works again, will require your own Microsoft account owning Minecraft: Java Edition.
- Internet access on the PS4 for official game and Fabric downloads.

### Install Tessel on your PS4

1. **Get the package.** Use the latest stable **v1.23** release. The filename is `IV0000-TESS00001_00-TESSEL0000000000.pkg`.
2. **Upload it to the console** (replace `<PS4_IP>`):

   ```sh
   curl -T IV0000-TESS00001_00-TESSEL0000000000.pkg ftp://<PS4_IP>:2121/data/pkg/
   ```

3. **Install it on the PS4:** open **Debug Settings → Game → Package Installer → Package Source `hdd:/data/pkg/`**, select the package and install it.
4. **Launch TESSEL** from the home screen. Reinstall over the existing title when updating.

> [!NOTE]
> Packages from 1.06 onward bundle the owned native PRX shims and the Orbis OpenJDK 25 runtime. On first launch Tessel copies them into `/data/tessel/`. Game files are never bundled: they download from Mojang's official servers when needed.

> [!IMPORTANT]
> The package `param.sfo` keeps `ATTRIBUTE = 2`, so the PS4 keyboard dialog uses **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**. Do not change this to `0`; some console regions reverse Cross and Circle otherwise.

## 🎮 Controls

### Launcher navigation

| Control | Action |
| :--- | :--- |
| Left stick up/down / D-pad Up, Down | Move selection |
| Cross | Select / Play |
| Circle | Back / cancel |
| Square | Show/hide snapshots on the Versions page |

Launcher text fields (for example **Rename offline account**, **Extra JVM options**, **Rename profile** and **Browse Modrinth → Search (PS4 keyboard)**) open the default PS4 system keyboard dialog automatically.

### Minecraft menus and inventory

| Control | Action |
| :--- | :--- |
| Left stick | Move the cursor |
| D-pad Up / Down / Left / Right | Move the cursor up / down / left / right |
| L2 (hold) | Shift — quick-move items with Cross (click) |
| Cross | Select / click |
| Circle | Right-click |
| Touchpad | Open the PS4 keyboard for the focused text field (fallback) |
| L1 / R1 | Scroll lists / hotbar |
| Options | Pause / back (`Esc`) |

### In-game mapping

Because Minecraft Java has no native PS4 gamepad API, Tessel's SDL shim translates the DualShock 4 into mouse and keyboard events:

| Input | Action |
| :--- | :--- |
| Left stick | Move (`WASD`) |
| Right stick | Camera look |
| R2 / L2 | Attack / destroy · Use / place |
| Cross / Circle | Jump / fly up · Sneak / fly down (`Shift`) |
| Triangle / Square | Inventory (`E`) · Swap off-hand (`F`) |
| L1 / R1 | Previous / next hotbar slot |
| D-pad up / down | Toggle perspective (`F5`) · Drop item (`Q`) |
| D-pad right / left | Open chat (`T`) · Pick block (middle click) |
| L3 / R3 | Sprint (hold or toggle) · Debug overlay (`F3`) |
| Touchpad / Options | Player list (`Tab`) · Pause (`Esc`) |

**Settings → Controls** changes **Look sensitivity**, **Invert Y axis**, **Sprint mode**, **Swap L2 / R2**, **Swap Triangle / Square**, **Stick deadzone**, **IME chat confirm mode** (off by default; when enabled for chat/command input, IME confirm keeps chat open for suggestions with **R3** = Tab, **D-pad Up/Down** = arrows and **R2** = Enter), **Mouse and keyboard** (Off by default; On enables optional USB mouse/keyboard input alongside the pad), and **Mouse sensitivity** (Low/Normal/High). Changes apply to the next Minecraft launch. The Controls page notes D-pad Left = pick block in gameplay, D-pad Left moves the cursor in menus, and L2 (hold) = Shift quick-move.

### Optional USB mouse and keyboard

With **Settings → Controls → Mouse and keyboard** set **On** and a USB mouse/keyboard plugged into the PS4, Minecraft accepts relative mouse look, left/right/middle buttons, wheel, USB keyboard keys (WASD, Space, Shift, **Escape** pause, chat, etc.) and direct typing in text fields. Pad input keeps working alongside USB input, and unplugging a device releases its held keys/buttons. With the setting Off (the default) or no USB device connected, pad mapping, IME mapping (Cross/Circle/R2), cursor and Touchpad behavior are unchanged. **USB input status:** USB keyboard was tested on Minecraft 26.1 only; the USB mouse has never been tested, and USB input was not tested on other versions; USB input is not marked hardware-confirmed. Launcher menus remain pad-driven.

### Text fields and the PS4 keyboard

In Minecraft menus, clicking an editable text field opens the **default PS4 system keyboard** automatically (newer GLFW clients on an I-beam click; older GLFW clients via a brief clipboard/IME probe). When editing an existing field, it opens prefilled so you can edit or backspace; confirming replaces the field with the edited text. In the keyboard dialog, **Cross** = enter/select, **Circle** = back/cancel, **R2** = confirm text (and send Enter for chat unless IME chat confirm mode is on). Touchpad opens the keyboard manually on the focused field as a fallback. With a USB keyboard connected and **Mouse and keyboard** On, text fields accept direct typing and the keyboard dialog does not pop up automatically; Touchpad still opens the system keyboard at any time.

## ⚙️ Settings & features

| Where | What it does |
| :--- | :--- |
| **Home → Profiles → profile** | Per-version profile with its own game folder, play count, last-played time and **Profile color** (8 accent colors). **Set active profile**; **Memory (RAM)** 512–1536 MB (default 768); **Resolution** 1920×1080 or 1280×720 (LWJGL 3 profiles such as 1.13+, 26.1 and 26.4.1; applies on the next launch; 26.4.1 also lists 720p/1080p in the in-game Video menu; higher resolutions use more GPU memory and may crash the Vulkan versions — see issues #3 and #6); **Graphics backend** for `26.4.1` only (Vulkan default / OpenGL Experimental); **Extra JVM options**; **Rename profile**; **Delete profile** (confirmation; game folder kept); **Worlds**, **Screenshots**, **Install Fabric API**, **Resource packs**, **Browse Modrinth** and **Install Sodium + Iris**. |
| **Worlds** (Profiles → profile → Worlds) | List, back up, restore or delete worlds. Version 2 backups include SHA-1 manifests; restore/delete first create an automatic safety backup. Legacy v1 backups restore with an unverified warning. |
| **Resource packs** (Profiles → profile → Resource packs) | Lists local packs in `resourcepacks/`; Cross enables/disables the selected pack in `options.txt` and keeps an `options.txt.bak` backup. Tessel never bundles packs. |
| **Browse Modrinth** (Profiles → profile → Browse Modrinth) | Filter **Mods**, **Shaders** or **Resource packs**, search with the PS4 keyboard, install SHA-512/SHA-1-verified files with required dependencies, and remove only manifest-owned unchanged Tessel-installed files. Uses only `api.modrinth.com` and `cdn.modrinth.com`; Mods and Shaders require a Fabric profile. |
| **Install Sodium + Iris** (Profiles → profile → Install Sodium + Iris) | One-tap pinned Fabric API + Sodium + Iris install via Modrinth for Fabric profiles on `1.16.5`, `1.18.2`, `1.19.4`, `1.20.1`, `1.20.4`, `1.20.5`, `1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.11`, `26.1`–`26.1.2` (OpenGL) and `26.4.1` (explicitly switches the profile to the Experimental OpenGL backend on confirmation). Below 1024 MB it explicitly offers **Raise RAM to 1024 MB + install**, **Install without changing RAM** or **Cancel**; 512/768 MB is too low, 1280+ MB risks OOM and the 1536 MB cap stays. Refuses `1.21.5` (Sodium beta-only) and Vulkan-only `26.2`/`26.3`/other `26.4.x`. |
| **Install Fabric** (Settings → Install Fabric) | Downloads official Fabric Loader metadata/libraries from Fabric servers, verifies them and creates/selects a Fabric profile. User mods go in the profile's `mods/` folder. |
| **Install Fabric API** (Profiles → profile → Install Fabric API) | Optional for Fabric profiles: downloads the official Fabric API jar and `.sha1` sidecar from `maven.fabricmc.net`, verifies SHA-1 and places it in the profile's `mods/` folder. No other mods are downloaded or deleted. |
| **Crash report** (Settings → Crash report) | Shows a redacted summary of the profile's `logs/latest.log` and newest `crash-reports/*.txt`, and opens automatically after a launch failure or crash evidence. It never reads `account.json`, `settings.cfg`, `launcher.log` or `java.log`. D-pad/left stick scrolls; **Cross → Report a bug** opens the QR overlay for a prefilled GitHub issue with the redacted crash/log summary; **Cross** or **Circle** closes the overlay, and **Circle** returns to the previous page. |
| **Report a bug** (Settings → Report a bug) | Opens the same large centered QR overlay, encoding a prefilled GitHub issue with the Tessel version and generic bug template (no crash logs). Scan it with a phone or type the URL; **Cross** or **Circle** closes the overlay. |
| **Screenshots** (Profiles → profile → Screenshots) | Lists PNG screenshots from the profile's `screenshots/` folder with an aspect-fit preview and fullscreen Cross view. |
| **Check for updates / Quiet startup check** (Settings) | Checks the latest GitHub release over HTTPS; the startup check is on by default and silent offline. It never downloads, installs, or sends tokens/account data. |
| **Back up settings** (Settings → Back up settings) | Export/import `/data/tessel/settings_backup.cfg` for controls, diagnostics and profiles. Account data, tokens, `client_id`, worlds and screenshots are excluded. |
| **What's new** (Settings → What's new) | Opens the built-in release notes page; also appears once automatically after an upgrade. |
| **Diagnostic logging** (Settings → Diagnostic logging) | Toggles verbose native/shim logs for troubleshooting. Off by default; changes apply on the next Minecraft launch. |
| **Controls** (Settings → Controls) | Look sensitivity, Invert Y axis, Sprint mode, Swap L2 / R2, Swap Triangle / Square, Stick deadzone, and IME chat confirm mode; saved to `/data/tessel/controls.cfg`. |
| **Test network (Mojang manifest)** (Settings) | Performs an HTTPS GET to `piston-meta.mojang.com/mc/game/version_manifest_v2.json` to check connectivity. |

## 📝 Logs & console files

`launcher.log` and `java.log` are appended normally. Verbose native logs (`sdl.log`, `mesa.log`, `vk_shim.log`, `gl.log` and the legacy shim logs) are **off by default**; to capture them, enable **Settings → Diagnostic logging**, relaunch Minecraft, then fetch them:

```sh
curl -sS -o launcher.log ftp://<PS4_IP>:2121/data/tessel/launcher.log
curl -sS -o sdl.log      ftp://<PS4_IP>:2121/data/tessel/sdl.log
curl -sS -o mesa.log     ftp://<PS4_IP>:2121/data/tessel/mesa.log
curl -sS -o java.log     ftp://<PS4_IP>:2121/data/tessel/java.log
```

Useful files:

- `launcher.log` — launcher actions and status (never tokens)
- `<game_dir>/logs/latest.log` and `<game_dir>/crash-reports/*.txt` — Minecraft logs and crash reports (the default profile uses `/data/tessel/game`; other profiles use `/data/tessel/games/<sanitized profile>/`)
- `/data/tessel/glfw.log`, `dlopen.log`, `openal.log`, `jit.log`, `lwjgl2.log` — legacy shim logs, gated by diagnostic logging
- `/data/tessel/vk_shim.log`, `gl.log` — verbose graphics shim logs, gated by diagnostic logging; `/data/tessel/gc.log` — JVM GC log (always written)
- `/data/tessel/jvm-native.log` — opt-in via `/data/tessel/jvm_native_debug`
- `/data/tessel/jvm_stderr.log` — JVM native stderr capture, appended on launch

Note: `native/src/orbis_crashlog.c` exists as unbuilt legacy source and is not linked into the shipped PRXs, so `/data/tessel/crashlog_enable`/`crash.log` are not active in release builds.

### Key console paths

| Path | Purpose |
| :--- | :--- |
| `/data/tessel/natives/` | Modern native PRXs (`libSDL3.so`, `libvulkan.so.1`, `libopenal.so`, …) |
| `/data/tessel/natives-lwjgl/<set>/` | Per-family native sets: `3.1.6`, `3.2.1`, `3.2.2`, `3.3.1`, `3.3.2`, `3.3.3`, `3.4.1`, `2.9.x` |
| `/data/tessel/jre/25/` | Orbis OpenJDK 25 runtime (plus `/data/tessel/jdkpatch/`) |
| `/data/tessel/versions/<id>/` | Verified Minecraft files and `.tessel-installed` marker |
| `/data/tessel/game/` | Default 26.4.1 profile game folder |
| `/data/tessel/games/<profile>/` | Other profile game folders (`saves/`, `screenshots/`, `mods/`, `resourcepacks/`, `options.txt`) |
| `/data/tessel/tmp/lwjgl2-unsealed/` | Derived unsealed LWJGL 2 jar classpath copies (official jars stay unchanged) |
| `/data/tessel/backups/` | World backups and automatic safety backups |
| `/data/tessel/launch_profiles.cfg` | Profiles, RAM/resolution/JVM settings, play stats and colors |
| `/data/tessel/controls.cfg` | Controller settings |
| `/data/tessel/diagnostics.cfg` | Diagnostic logging toggle |
| `/data/tessel/update_check.cfg` | Quiet startup update-check setting |
| `/data/tessel/whats_new.cfg` | Seen release-notes version |
| `/data/tessel/settings_backup.cfg` | Exported launcher settings |
| `/data/tessel/account.json` | Saved account and refresh token (mode `0600`, never logged) |
| `/data/tessel/settings.cfg` | Your Microsoft Entra public client ID (never in the repo) |
| `/data/tessel/last_launch.cfg` | Launch-outcome marker for crash detection |
| `/data/tessel/launch_env.cfg` | Per-launch native shim settings (profile resolution / SDL window sizing) applied inside each PRX's own environment |

Temporary directories under `/data/tessel/tmp/` are tightened to mode `0700`; downloads use `.part` files for resume.

## 🔐 Microsoft sign-in setup

> [!IMPORTANT]
> Microsoft sign-in doesn't work at the moment, so Play Offline is the way to play. The setup instructions below are kept for when sign-in works again.

Online Play uses Microsoft's device-code flow. The console shows a web address and code (plus a scannable QR code on the waiting screen); open the address on your phone or PC and enter the code to approve sign-in. To sign in, create a public-client app registration in Microsoft Entra ID:

1. Open <https://portal.azure.com> → **Microsoft Entra ID → App registrations → New registration**.
2. Choose **Accounts in any organizational directory and personal Microsoft accounts**, leave **Redirect URI** empty, and select **Register**.
3. Copy the **Application (client) ID**.
4. Open **Authentication**, enable **Allow public client flows**, and select **Save**.
5. Upload `settings.cfg` to the console:

   ```sh
   printf 'client_id=%s\n' '<YOUR-CLIENT-ID>' > /tmp/settings.cfg
   curl -T /tmp/settings.cfg ftp://<PS4_IP>:2121/data/tessel/
   ```

> [!IMPORTANT]
> Keep `client_id` on the console and out of this repository. Microsoft sign-in doesn't work at the moment; these steps are kept for when it works again.

Tessel refreshes saved Microsoft tokens automatically on a monotonic deadline, keeps the account through temporary network failures, and clears it only when Microsoft rejects the refresh (`invalid_grant`).

## 🛠️ Build from source

### Contributor quick-start

```sh
git clone https://github.com/MaCHeaMaRoBi/tessel.git
cd tessel
make test          # host C++/Python self-checks (no PS4 or Orbis toolchain needed)
make check-version # VERSION and README/confirmed-list consistency
```

- Launcher sources are in `src/`; owned PRX shim sources are in `native/src/` with build recipes in [`native/README.md`](native/README.md).
- `make test` is serial and self-contained; CI (`.github/workflows/host-tests.yml`) runs `make test` and `python3 tools/check_version.py` on push, pull request and manual dispatch.
- Keep changes minimal and run `make test` plus `make check-version` before sending changes. Do not commit build outputs, `.pkg`/`gp4` files, game files, `kernel.bin`, credentials/`client_id`, or third-party checkouts; PRX binaries and `assets/jre-runtime.bundle` are gitignored.

### Requirements

- Linux host with `clang`/`clang++`, `python3`, `git`, and the OpenOrbis toolchain v0.5.4 at `~/ps4/OpenOrbis/PS4Toolchain`.
- JDK 25 with `javac` and `jar` on `PATH` (needed for `make lwjgl2-compat-jar`) and JNI headers at `/usr/lib/jvm/java-25-openjdk/include` (needed for the launcher JNI build).
- Host PRX build directory `~/ps4/build-tessel`; Mesa PS4 tree/build at `~/ps4/src/mesa-ps4` (`build-orbis`); `orbis-compat` prebuilt at `~/ps4/src/orbis-compat/build`.
- OpenSSL 1.1 libraries at `~/ps4/ssl11/usr/lib` (the Makefile sets `LD_LIBRARY_PATH` and `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` for `PkgTool.Core`).

```sh
export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain
make                    # builds eboot.bin + IV0000-TESS00001_00-TESSEL0000000000.pkg
make test               # host-side launcher/helper self-checks (includes version check)
make check-version      # verify VERSION and README/confirmed-list consistency
make lwjgl2-compat-jar  # rebuild and verify the LWJGL 2 compatibility jar
```

The package build expects the gitignored native PRXs (`assets/lib*.so*`, `assets/tessel-lwjgl2-compat.jar`) and the runtime bundle (`assets/jre-runtime.bundle`) to be staged flat in `assets/`; `make` fails with `Missing assets/... - stage the deployed PRXs / runtime bundle in assets/ before packaging` if they are absent. Build PRXs with the recipes in [`native/README.md`](native/README.md). The runtime bundle is generated from a deployed Orbis OpenJDK 25 runtime and jdkpatch directory with:

```sh
python3 tools/make_runtime_bundle.py --jre <jre-25-dir> --jdkpatch <jdkpatch-dir> --out assets/jre-runtime.bundle
```

The build produces `IV0000-TESS00001_00-TESSEL0000000000.pkg`. Do **not** use `make -j` for the PS4 package build; run it serially. `.github/workflows/host-tests.yml` runs `make test` and `python3 tools/check_version.py` on push, pull request and manual dispatch.

### LWJGL 2 compatibility jar

`assets/tessel-lwjgl2-compat.jar` is the owned GPL-3.0-only Java platform layer for the LWJGL 2.9.x native set (`java/org/lwjgl/...` and `java/org/tessel/compat/...`, including `LegacyLaunch` for pre-1.6 applets). It is gitignored and generated locally; it is never tracked in git and never bundled with official LWJGL jars.

Build and verify it with:

```sh
make lwjgl2-compat-jar
# Or point at the downloaded official API jar if it is not in the Makefile's .work lookup paths:
make lwjgl2-compat-jar LWJGL2_API_JAR=/path/to/lwjgl-2.9.4-nightly-20150209.jar
```

The target compiles the nine owned Java sources listed in `Makefile` `LWJGL2_COMPAT_SOURCES` against the official LWJGL 2 API jar (`javac --add-exports java.desktop/sun.java2d=ALL-UNNAMED`), writes `build/tessel-lwjgl2-compat.jar`, and compares every entry name and uncompressed byte with the staged `assets/tessel-lwjgl2-compat.jar` using `python3 tools/check_jar_contents.py` (jar metadata is ignored). The target does not modify `assets/`; copy `build/tessel-lwjgl2-compat.jar` to `assets/tessel-lwjgl2-compat.jar` to stage a refreshed package asset, then rerun the target to confirm. If the staged asset does not exist yet, the check fails after building until you copy it into `assets/`.

The input is the official Mojang runtime library `lwjgl-2.9.4-nightly-20150209.jar` listed by Minecraft 1.12.2's version JSON (`org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209`), downloaded from Mojang's official library server: `https://libraries.minecraft.net/org/lwjgl/lwjgl/lwjgl/2.9.4-nightly-20150209/lwjgl-2.9.4-nightly-20150209.jar` (SHA-1 `697517568c68e78ae0b4544145af031c81082dfe`). It is downloaded, not committed, and must never be added to the repo or `assets/`; `tests/lwjgl2_compat_test.py` also rejects official LWJGL 2 jars in `assets/`. Its optional host compile probe looks for the downloaded jar at `.work/lwjgl2/lwjgl-2.9.4-nightly-20150209.jar`.

## 🔍 Troubleshooting & logs

| Symptom | What to check |
| :--- | :--- |
| Online Play does not sign in | Microsoft sign-in doesn't work at the moment; Play Offline is the way to play. The sign-in setup steps are kept for when it works again. |
| No notice when a new version is available | Keep **Settings → Quiet startup check** on, or run **Settings → Check for updates** manually. |
| A version shows `Experimental` | It is not on the hardware-confirmed list; it runs with an experimental warning. |
| A version is refused as `Not supported yet` | It needs an unsupported native family or windowing stack. See [Supported versions](#-supported-versions). |
| Text fields do not open the keyboard | In Minecraft menus, tap **Touchpad** as a fallback on the focused field, and reinstall the latest package so the rebuilt GLFW shims sync. Launcher text fields open the PS4 keyboard automatically when selected. With **Mouse and keyboard** On and a USB keyboard connected, text fields type directly by design; Touchpad still opens the PS4 keyboard. |
| USB mouse or keyboard not responding | Enable **Settings → Controls → Mouse and keyboard** (default Off), press the confirmation on the next launch, and check that Diagnostic logging is on and `/data/tessel/sdl.log` shows the `usb hid:` open/read lines. Pad input remains available regardless. |
| Need logs for a bug report | Enable **Settings → Diagnostic logging**, reproduce the issue, and fetch the logs above. For Minecraft crashes use **Settings → Crash report**; **Cross → Report a bug** opens the prefilled QR overlay. |
| Shader pack freezes or crashes while compiling | On Fabric with Sodium + Iris, use light shader packs first, expect a long first load, use a profile RAM of 1024 MB (512/768 MB is too low; 1280+ MB risks OOM), and remove or rename any old `/data/tessel/runtime_env.cfg` debug override (for example `ORBIS_ARENA_MIB=1536`) before relaunching. Since 1.16, releases include a safe large-buffer `realloc` fix, upstream Mesa NIR memory-corruption fixes, the NIR phi-serialization repair and the GFX6/7 SMEM constant-load clamp (fixes the BSL/ComplementaryReimagined GPU fault) in the rebuilt `libSDL3.so`; shader rendering has been hardware-tested on Minecraft 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in), and all other shader versions remain Experimental and untested. On 26.4.1 OpenGL, switching BSL profiles in-game can exhaust Mesa/driver memory and crash; choose the profile before loading a world or restart after changing it, and try 720p or a lighter pack if memory is tight. |

**Known limitations**

- Minecraft Java has no native gamepad input API; Tessel's SDL shim exposes the pad as mouse/keyboard input rather than a native gamepad.
- Microsoft sign-in doesn't work at the moment; Play Offline is the way to play.
- `26.1`/`26.2` are hardware-confirmed on the GLFW 3.4.1 set (26.1 OpenGL, 26.2 Vulkan); 26.2 launches pass `--graphicsBackend vulkan`; `26.3-snapshot-1`–`3` are hardware-confirmed on the same set with Vulkan, and `26.3-snapshot-4+` use Modern SDL. `26.4.1` launches Vulkan by default (unchanged); its opt-in OpenGL backend uses the existing Modern SDL set and is Experimental. Pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7` and `1.5.2` are hardware-confirmed on the LWJGL 2.9.x set; other pre-1.6 releases remain Experimental.
- If relaunch is rejected, Tessel falls back to clean `"exit"` and finally `_exit(0)` rather than idling.
- **v1.23** is the unreleased test package on `round16` awaiting PS4 confirmation; **v1.22** is the current release on `main` (tag `v1.22`), **v1.21** is the previous release, and **v1.20**, **v1.19**, **v1.18**, **v1.17**, **v1.16**, **v1.15**, **v1.14**, **v1.13** and **v1.12** remain available for rollback.
- 1.6.4, 1.7.10 and 1.12.2 are hardware-confirmed on the LWJGL 2.9.x set; other numeric 1.6.4–1.12.2 releases remain Experimental.
- Sodium + Iris shader rendering has been hardware-tested on **26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in)**; all other shader versions remain Experimental and untested (version labels and `MC_CONFIRMED_VERSIONS` are unchanged). `1.21.5` is not supported (Sodium beta-only); Vulkan-only `26.2`, `26.3` and other `26.4.x` are not supported for shaders; OptiFine is not supported.
- Higher resolutions use more GPU memory and may crash the Vulkan versions (see issues #3 and #6); if a Vulkan profile crashes, switch its profile Resolution back to 1920×1080 (the default).
## ❓ FAQ

**Which memory setting should I use?** Use the default **768 MB** for normal play, and **1024 MB** if you use Sodium + Iris shaders. Tessel warns above 1024 MB because more memory can cause crashes on PS4.

**How do I add mods over FTP?** Install **Fabric** for the profile (Settings → Install Fabric), then upload your `.jar` mod files to that profile's `mods/` folder over anonymous FTP on port 2121 — for example `/data/tessel/games/<profile>/mods/` (the default profile uses `/data/tessel/game/mods/`). Tessel makes profile folders writable (`0777`), and only Fabric profiles load mods from that folder.

**Which versions support shaders?** The one-tap **Sodium + Iris** installer supports Fabric profiles on `1.16.5`, `1.18.2`, `1.19.4`, `1.20.1`, `1.20.4`–`1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.11`, `26.1`–`26.1.2`, and `26.4.1` (which switches the profile to the Experimental OpenGL backend). Shader rendering has been hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL), while every other supported shader version is Experimental. `1.21.5` and Vulkan-only `26.2`, `26.3` and other `26.4.x` versions are not supported for shaders.

**Where are the logs?** The main launcher logs are `/data/tessel/launcher.log` and `/data/tessel/java.log`, while Minecraft's own log is `<game_dir>/logs/latest.log` and crash reports are in `<game_dir>/crash-reports/` (`/data/tessel/game` for the default profile; `/data/tessel/games/<sanitized profile>/` for other profiles). Extra native logs such as `sdl.log`, `mesa.log`, `vk_shim.log`, and `gl.log` are only written after you turn on **Settings → Diagnostic logging** and relaunch. You can fetch the files over FTP from `ftp://<PS4_IP>:2121/data/tessel/`; the full list is under **Logs & console files** above.

**Does Tessel support OptiFine?** No. OptiFine is closed-source and its files are not redistributable, so Tessel does not implement, bundle, download or automate OptiFine. If you use OptiFine, obtain it yourself from OptiFine's official download pages and follow its terms. For performance and shaders, use **Sodium** and **Iris** from their official Modrinth pages instead (via the optional installer when available, or as local mods placed in the profile's `mods/` folder).

## ⚖️ Legal & credits

Tessel is an independent community project and is not affiliated with, endorsed by, or sponsored by Microsoft, Mojang Studios, Sony Interactive Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL, JNA, Modrinth, Sodium, Iris, OptiFine, or any other third party. "Minecraft", "PlayStation", "PS4" and other names are trademarks of their respective owners.

- This repository does not contain Minecraft game files, account credentials, or Sony proprietary SDK binaries.
- Release packages bundle the owned native PRX shims and the Orbis OpenJDK 25 runtime; see [`LEGAL.md`](LEGAL.md), [`docs/source-offer/README.md`](docs/source-offer/README.md) and [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
- The project's own source is licensed under **GPL-3.0-only**; see [`LICENSE`](LICENSE).
- Online Play is unavailable at the moment; when it is available it will use your own legitimate Microsoft account owning Minecraft: Java Edition and download game files only from Mojang's official servers. Do not use Tessel to bypass ownership or licensing requirements.

## 🗂️ Branches & further reading

- `main` — released **v1.22** (Round 15 data-safety fixes, launcher-only; includes v1.21 support/robustness, 26.3 Vulkan crash-loop fix and L2 Shift); `round15` was merged and deleted.
- `round16` — unreleased **v1.23** test package (D-pad Left in-game pick block; only `libSDL3.so` rebuilt natively).
- `v1.21` / `v1.20` / `v1.19` / `v1.18` / `v1.17` / `v1.16` / `v1.15` / `v1.14` / `v1.13` / `v1.12` tags — releases, available for rollback (`v1.21`/`v1.20` tested scope is noted above).
- [`HANDOFF.md`](HANDOFF.md) — current hardware test state, environment, known issues and next steps.
- [`native/README.md`](native/README.md) — native PRX stack, ABI notes and PRX build/link recipes.
- [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) — detailed engineering notes and source map.
- [`LEGAL.md`](LEGAL.md) · [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) — legal and attribution details.
