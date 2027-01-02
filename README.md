<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/branding/tessel/png/lockup_horizontal_dark_1600x480.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/branding/tessel/png/lockup_horizontal_light_1600x480.png">
  <img alt="Tessel — console launcher and runtime" src="assets/branding/tessel/png/lockup_horizontal_dark_1600x480.png" width="680">
</picture>

# Tessel

**A native PS4 launcher and runtime for Minecraft: Java Edition.**

[![Latest release](assets/badges/latest_release-v1.28.svg)](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.28)
[![Previous release](assets/badges/previous_release-v1.27.svg)](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.27)
[![Platform](assets/badges/platform-PS4_Orbis.svg)](#-install)
[![License](assets/badges/license-GPL-3.0-only.svg)](LICENSE)

[Install](#-install) · [Screenshots](#-screenshots) · [Controls](#-basic-controls) · [Versions](#-supported-versions) · [FAQ](#-faq) · [Docs](docs/README.md)

</div>

> [!IMPORTANT]
> **Tessel is an unofficial community project.** You need your own legitimate copy of **Minecraft: Java Edition**; Tessel does not include game files, mods or account credentials, and downloads game files only from Mojang's official servers. **Microsoft sign-in doesn't work right now, so Play uses the local offline profile unless a saved Microsoft account is available.**

Tessel brings **Minecraft: Java Edition** to the PS4 without Linux, a PC or game streaming. It pairs a controller-first C/C++ launcher with a custom PS4 stack — Orbis OpenJDK 25, Mesa RADV Vulkan, SDL3/GLFW shims, OpenAL audio and a verified downloader — plus profiles, Fabric and Modrinth browsing, world backups, a screenshot viewer and crash reports.

## 📸 Screenshots

| Home | Profiles |
| :---: | :---: |
| <img src="docs/screenshots/home.png" alt="Tessel Home screen" width="440"> | <img src="docs/screenshots/profiles.png" alt="Tessel Profiles screen with the launch profile list" width="440"> |
| **Profile detail** | **Browse Modrinth** |
| <img src="docs/screenshots/profile-detail.png" alt="Tessel profile detail with memory, loader and game folder settings" width="440"> | <img src="docs/screenshots/modrinth.png" alt="Tessel Browse Modrinth screen with example search results" width="440"> |
| **Settings → Controls → Button remapping** | |
| <img src="docs/screenshots/controls.png" alt="Tessel Settings → Controls → Button remapping screen with default mappings and no conflicts" width="440"> | |

*Rendered from the current launcher UI code at 1920x1080 with example data. No player names, account details or server addresses are shown.*

## 🚀 Install

1. **Prepare the PS4:** GoldHEN active (target: PS4 Slim, firmware 9.00, GoldHEN 2.4b18.14), FTP access on port 2121, and internet access.
2. **Get the package:** use the latest **v1.28** release, `IV0000-TESS00001_00-TESSEL0000000000.pkg`. It has been tested on a PS4; if something breaks, use the [v1.24 release](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.24).
3. **Upload it to the console** (replace `<PS4_IP>`):

   ```sh
   curl -T IV0000-TESS00001_00-TESSEL0000000000.pkg ftp://<PS4_IP>:2121/data/pkg/
   ```

4. **Install and launch:** open **Debug Settings → Game → Package Installer → Package Source `hdd:/data/pkg/`**, install the package, then open **TESSEL** and choose **Play**.

> [!NOTE]
> Packages bundle the owned native PRX shims and Orbis OpenJDK 25 runtime; game files download from Mojang's official servers when needed. Full steps and package notes: [Install guide](docs/INSTALL.md). Microsoft sign-in setup is kept in [Sign-in setup](docs/SIGNIN.md) for when it works again.

**Current status:** **v1.28** is the latest release and **has been tested on a PS4**. If something breaks, use [v1.24](https://github.com/MaCHeaMaRoBi/tessel/releases/tag/v1.24). A **v1.29 test package** on branch `native-controller` (not merged, pushed or released; PS4 confirmation pending) adds the Experimental per-profile **Native controller (mods)** setting for `1.21.11`, per-profile **controller button remapping** under **Settings → Controls** (separate Menus/In-game profiles, defaults unchanged), a **LAN discovery** fix (`java.net.MulticastSocket` java.base patch) and a fresh unique **offline profile identity**. Full history and hashes: [Status & release notes](docs/RELEASES.md).

### 🆕 What's new in 1.23

- **Pick block:** D-pad Left sends a middle click (pick block) during in-world gameplay only; menus keep D-pad Left cursor and L2 Shift quick-move. Opening or closing a menu releases the pad middle click without leaving it stuck, and a middle button held on a USB mouse is not released.
- **Memory warning:** profiles above 1024 MB show a short warning; existing settings are unchanged.
- **Screenshot viewer:** leaving or switching while an image loads discards stale decodes; only `libSDL3.so` was rebuilt natively.
- **Documentation:** shorter README with rendered screenshots, a plain-language FAQ and detailed guides under `docs/`.

### 🆕 What's new in 1.24

- **Single Play button:** Home now has one **Play** button. A saved Microsoft account starts online; otherwise Play starts offline with the local profile. A small line under Play shows **Online as …** or **Offline as …**. If sign-in or token refresh fails, Tessel asks **Couldn't sign in. Play offline?** instead of switching silently.
- **Performance presets:** each profile can choose Low, Balanced (default, still render 6 / simulation 5), Far (warns it can crash, especially on Vulkan) or Keep my own (leaves game distance settings alone). Invalid saved values fall back to Balanced and pre-1.6 options keep working.
- **Scope:** launcher-only; no native PRX changes, and existing confirmed versions/paths/launch arguments are unchanged.

### 🆕 What's new in 1.25

- **Note:** Not yet tested on a PS4. If something breaks, use 1.24.
- **Lucide icons:** Home, menus and lists now use a consistent icon set from pinned Lucide v1.97.0, converted to built-in vector paths for the dark-green theme. No runtime library was added, and the controller button glyphs are unchanged.
- **Screenshots:** README screenshots were regenerated from the launcher UI with the new icons.
- **Scope:** launcher-only; no native PRX changes, and existing confirmed versions/paths/launch arguments are unchanged.

### 🆕 What's new in 1.26

- **Smoother Minecraft on PS4** — the launcher now reserves a 384 MB JVM code cache and delays Tier 4 JIT compilation at startup (2× thresholds), reducing startup JIT contention while keeping C2 compilation for in-game speed. Hardware-tested with Fabric 26.4.1: 60 FPS with better p98/p99.5 frame pacing and no heap full GCs after the early startup pass.
- **Fast graphics defaults** — the options patch now applies Clouds: Fast, Biome Blend: 0 and Filtering: Anisotropic 2x (with Mipmap 4) instead of resetting to Fancy / Biome Blend 2 / RGSS.
- **Much faster launcher startup** — native PRX sync uses a build-time package fingerprint plus recorded destination sizes for a fast steady-state check, and the one-time profile-permission migration now completes instead of rescanning every launch. Steady-state startup to the UI loop dropped from ~5.1 s to ~0.09 s (first launch after updating does a one-time refresh).
- **Profiling tools** — optional host launcher flamegraph and PS4 startup timeline tools are documented in `docs/PROFILING.md`; startup timeline marks are written to `launcher.log`.
- **Also includes 1.25** — the Lucide v1.97.0 launcher icon refresh and regenerated README screenshots.
- **Scope** — launcher-only; no native PRX changes; controls, paths, launch arguments and confirmed versions are unchanged. Hardware test scope: Fabric 26.4.1 profile with the Low distance preset (render 4 / simulation 3) and 1024 MB profile RAM; Balanced/default and other versions were not individually re-tested for this release.

### 🆕 What's new in 1.27

- **Tested on PS4:** the exact v1.27 package was confirmed working on PS4 (fresh no-saved-account/offline-profile flow; individual preflight branches were host-tested only).
- **Guided launch errors:** user-fixable pre-launch problems no longer open a crash report. Missing saved accounts offer **Play offline**; offline-profile errors open **Accounts**; invalid profiles open **Profiles**; incomplete Fabric installs open **Settings → Install Fabric**; missing game/native files show repair guidance.
- **No false crashes:** these pre-launch failures no longer write crash markers or prefilled bug reports, and an old preflight failure marker is ignored on startup.
- **Scope:** launcher-only; no native PRX changes; controls, paths, launch arguments and confirmed versions unchanged.

### 🆕 What's new in 1.28

- **Tested on PS4:** the exact v1.28 package was confirmed working on PS4.
- **Online skins (needs internet):** an optional per-profile setting for offline play on **1.21.11** and **26.4.1**; **Off by default** and needs internet.
- **Clean exit:** a normal Exit Game no longer opens the crash page.
- **Modrinth dependency conflicts:** better handling when a required dependency is already in the profile.
- **Scope:** launcher-only; no native PRX changes; confirmed versions unchanged.

### 🆕 What's new in 1.29

- **Note:** Test package on branch `native-controller`; not merged, pushed or released yet.
- **Controller button remapping:** **Settings → Controls → Button remapping** edits separate **Menus** and **In-game** profiles per profile, saved to `/data/tessel/controls.cfg` and included in settings backup. Defaults are unchanged; protected **Click / Back / Keyboard / Right click** (menus) and **Pause / Attack / Use** (in-game) stay reachable, protected buttons cannot be shared, duplicate non-essential buttons warn and resolve first listed wins, and **Reset to default** restores both profiles. Native controller (mods) raw pad mode and launcher controller navigation are unchanged.
- **LAN discovery fix:** LAN world discovery uses an OpenJDK-derived GPLv2+CE `java.base` `java.net.MulticastSocket` patch (modified for Orbis; class in rebuilt `assets/jre-runtime.bundle`) that avoids the Orbis `ENOPROTOOPT` interface error. No new launch flags and no account, session or signature checks were patched.
- **Fresh offline identity:** a new offline profile gets a unique `Player_<random>` name and v4 UUID; existing profiles, UUIDs and worlds are preserved, and Rename keeps the stored UUID.
- **Online-mode servers:** STOP/known limitation — online-mode servers still reject offline identities. Tessel patches no account/session/signature checks and adds no mods for this.
- **Crash report cleanup:** Minecraft's handled `Error while loading the narrator` startup block on FreeBSD/PS4 is ignored as crash evidence and hidden from the crash summary instead of causing a false crash report.
- **Offline LAN guests on PC:** join the PS4 world from the **LAN** entry in the PC multiplayer list, not **Add Server**/a saved direct-IP entry. **Online skins** does not change session checks; a PC offline account using a direct join gets `Invalid session` from the PC client, and Tessel does not bypass it. Use a legitimate signed-in PC account for direct joins.
- **Native controller (mods):** Experimental per-profile setting, **Off by default**, shown only for exact **1.21.11** profiles. When On, GLFW exposes the raw PS4 pad and Tessel stops turning it into mouse and keyboard; it needs a controller mod such as Legacy4J on Fabric, or the pad will not work in game.
- **Safe fallback:** the setting is written fresh for each launch and never carries over to another launch or profile. Touchpad still opens the PS4 keyboard.
- **Legacy4J fullscreen fix:** whenever Legacy4J is installed, fullscreen uses the profile resolution instead of Legacy4J's 720x408 override window size, regardless of the Native controller setting; profiles without Legacy4J are unchanged.
- **Legacy4J save fix:** when Legacy4J is installed, Tessel sets its `saveCache` option to `false` before each launch (including first launch) so worlds save and load straight from `saves/`; other Legacy4J settings are kept and `current-world/` is never modified. If a complete world (with `level.dat`) is left in `current-world/`, Home warns with its name and location without moving or deleting anything.
- **Sharper UI icons:** Lucide icons are rendered from their SVGs at exact screen sizes with anti-aliased alpha blending and even stroke widths; controller-button rings use the same smoothing. The Native controller warning now appears only while its row is selected.
- **Smooth shapes and crisp header:** every filled/stroked circle (profile dots, status dots, avatars, controller rings), pill, rounded panel and rounded outline uses anti-aliased coverage; the header backdrop now resets each frame so the two-tone **tessel** wordmark and **Minecraft: Java Edition** stay crisp instead of thickening from repeated alpha blending. The decorative background arcs, bands and rim also have anti-aliased edges now.
- **Unchanged when Off:** controls, launch arguments and behavior are unchanged on every profile when Native controller is Off.
- **Native scope:** `libSDL3.so` was rebuilt for button remapping; `libglfw340.so` is unchanged since the fullscreen fix (`7e12dca...`), and `assets/jre-runtime.bundle` was rebuilt (`63f05b90...`, 292 entries) for the MulticastSocket patch. Full hashes are in `HANDOFF.md` and `native/README.md`; confirmed versions unchanged.

## 🎮 Basic controls

| Minecraft menus & inventory | Action |
| :--- | :--- |
| D-pad Up / Down / Left / Right | Move the cursor up / down / left / right |
| L2 (hold) | Shift — quick-move items with Cross (click) |
| Cross / Circle | Select / click · Right-click |

| In-game | Action |
| :--- | :--- |
| Left stick / right stick | Move (`WASD`) · Camera look |
| R2 / L2 | Attack / destroy · Use / place |
| Cross / Circle | Jump / fly up · Sneak / fly down (`Shift`) |
| Triangle / Square | Inventory (`E`) · Swap off-hand (`F`) |
| L1 / R1 | Previous / next hotbar slot |
| D-pad up / down | Toggle perspective (`F5`) · Drop item (`Q`) |
| D-pad right / left | Open chat (`T`) · Pick block (middle click) |
| L3 / R3 | Sprint (hold or toggle) · Debug overlay (`F3`) |
| Touchpad / Options | Player list (`Tab`) · Pause (`Esc`) |

Launcher: left stick/D-pad moves, **Cross** selects, **Circle** goes back, **Square** toggles snapshots. **Settings → Controls** adjusts sensitivity, triggers/face buttons, deadzone, USB mouse/keyboard, IME confirm and **Button remapping** (separate **Menus** and **In-game** profiles; defaults above are unchanged; essential actions stay protected; conflicts warn; Reset restores defaults). D-pad Left = pick block in gameplay and moves the cursor in menus. Full mappings, remapping rules, USB input and PS4 keyboard details: [Controls & input](docs/CONTROLS.md).

## ✅ Supported versions

- ✅ **Confirmed on PS4:** 26.4.1, 26.3, 26.2, 26.1, 26.1-snapshot-7, 26.3-snapshot-1–3, 1.21.11, 1.20.5, 1.20.4, 1.20.1, 1.19.4, 1.18.2, 1.16.5, 1.14.3-pre1, 1.14 Pre-Release 3, 1.14.2, 1.13.2, 1.12.2, 1.7.10, 1.6.4, 1.5.2, 1.4.7, 1.3.2, 1.2.5, 1.1, 1.0, 24w03a.
- 🟡 **Experimental:** maps to a supported native family but is not hardware-confirmed; launching shows a warning.
- ⛔ **Not supported yet:** refused with a clear message — for example `1.6.1`/`1.6.2`, alpha/beta and unknown or ambiguous families.

Confirmed versions span Modern SDL3, GLFW 3.4.1, earlier LWJGL 3 sets and legacy LWJGL 2. Full native-family table, Experimental list, unsupported rules and notes: [Supported versions](docs/VERSIONS.md).

## ❓ FAQ

**Which memory setting should I use?** Use the default **768 MB** for normal play, and **1024 MB** if you use Sodium + Iris shaders. Tessel warns above 1024 MB because more memory can cause crashes on PS4.

**How do I add mods over FTP?** Install **Fabric** for the profile (Settings → Install Fabric), then upload `.jar` mod files over anonymous FTP on port 2121 to that profile's `mods/` folder — `/data/tessel/games/<profile>/mods/`, or `/data/tessel/game/mods/` for the default profile. Profile folders are writable (`0777`), and only Fabric profiles load mods from that folder.

**Which versions support shaders?** The one-tap **Sodium + Iris** installer supports Fabric profiles on `1.16.5`, `1.18.2`, `1.19.4`, `1.20.1`, `1.20.4`–`1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.11`, `26.1`–`26.1.2`, and `26.4.1` (which switches the profile to the Experimental OpenGL backend). Rendering is hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL); other supported shader versions are Experimental. `1.21.5` and Vulkan-only `26.2`, `26.3` and other `26.4.x` versions are not supported for shaders.

**Where are the logs?** The main logs are `/data/tessel/launcher.log` and `/data/tessel/java.log`; Minecraft's log is `<game_dir>/logs/latest.log`, with crash reports in `<game_dir>/crash-reports/` (`/data/tessel/game` for the default profile, `/data/tessel/games/<sanitized profile>/` for others). Extra native logs such as `sdl.log`, `mesa.log`, `vk_shim.log` and `gl.log` appear after **Settings → Diagnostic logging** is on and you relaunch. Fetch files over FTP from `ftp://<PS4_IP>:2121/data/tessel/`; full list in [Logs & console files](docs/LOGS.md).

**Does Tessel support OptiFine?** No — OptiFine is closed-source and its files are not redistributable, so Tessel does not implement, bundle, download or automate it; if you use it yourself, obtain it from OptiFine's official download pages and follow its terms. For performance and shaders, use **Sodium** and **Iris** from their official Modrinth pages instead (via the optional installer, or as local mods in the profile's `mods/` folder).

## ⚖️ Disclaimer

Tessel is an independent, unofficial community project and is not affiliated with, endorsed by, or sponsored by Microsoft, Mojang Studios, Sony Interactive Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, GLFW, SDL, FreeType, OpenAL, JNA, Fabric, Modrinth, Sodium, Iris or OptiFine. You need your own legitimate copy of **Minecraft: Java Edition**; Tessel does not include Minecraft game files, mods or account credentials and must not be used to bypass ownership or licensing. Project code is **GPL-3.0-only**; see [LEGAL.md](LEGAL.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and the [documentation index](docs/README.md).

## 📚 Documentation

- [Install guide](docs/INSTALL.md) · [Controls & input](docs/CONTROLS.md) · [Features & settings](docs/FEATURES.md) · [Troubleshooting](docs/TROUBLESHOOTING.md)
- [Logs & console files](docs/LOGS.md) · [Supported versions](docs/VERSIONS.md) · [Sign-in setup](docs/SIGNIN.md) · [Build from source](docs/BUILDING.md)
- [Status & release notes](docs/RELEASES.md) · [Docs index](docs/README.md) · [Development notes](docs/DEVELOPMENT.md) · [History](docs/history/README.md) · [Native stack](native/README.md)
