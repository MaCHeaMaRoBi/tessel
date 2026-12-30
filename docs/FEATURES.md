# Features & settings

## ✨ Features

| Feature | What you get |
| :--- | :--- |
| 🎮 **Controller-first launcher** | Navigate the whole launcher with a DualShock 4; the default PS4 keyboard opens automatically for text fields. |
| 🖱️ **Optional USB mouse + keyboard** | Turn on **Settings → Controls → Mouse and keyboard** to play with a USB mouse and keyboard alongside the pad; Off by default. USB keyboard tested on 26.1 only; USB mouse and other versions untested. |
| ⚡ **Native Vulkan graphics** | RenderPearl through Mesa RADV/Orbis WSI at **1920×1080** and **60 FPS**, with fast clouds/filtering defaults. |
| 📦 **Verified installs** | SHA-1 and exact-size verification, resumable downloads, strict HTTPS allowlists and Mojang-only game files. |
| 🧩 **Profiles & Fabric** | Per-profile RAM, performance preset (Low/Balanced/Far/Keep my own), resolution (1080p/720p), JVM options, accent colors, play stats, optional Fabric Loader and Fabric API installation. |
| 🌍 **Worlds & screenshots** | Hash-verified world backups with automatic safety backups, plus an in-launcher PNG screenshot viewer. |
| 🛠️ **Crash reports & updates** | Redacted crash viewer with a Report a bug QR overlay for prefilled GitHub issue drafts, GitHub release update checking and a quiet startup toggle. |
| 💾 **Settings backup & resource packs** | Export/import safe launcher settings and enable/disable local resource packs without editing files by hand. |
| 🏷️ **Clear version status** | `Confirmed`, `Experimental` and `Not supported yet` labels, with a launch warning on Experimental versions. |
| 🔓 **FTP-friendly profile folders** | Profile game folders/subfolders are `0777` and launcher-created files `0666`, with a one-time migration for existing profiles. |
| 🧱 **Modrinth browser** | Browse Mods, Shaders and Resource packs from a profile, search with the PS4 keyboard, verify SHA-512/SHA-1 and remove only Tessel-installed files. |
| 🎨 **Optional Sodium + Iris** | One-tap pinned install for 22 Fabric versions from `1.16.5` to `26.4.1` (`26.4.1` uses the opt-in Experimental OpenGL backend), with an explicit 1024 MB RAM-raise offer and clear refusal on `1.21.5` and Vulkan-only targets. |

## ⚙️ Settings & features

| Where | What it does |
| :--- | :--- |
| **Home → Profiles → profile** | Per-version profile with its own game folder, play count, last-played time and **Profile color** (8 accent colors). **Set active profile**; **Memory (RAM)** 512–1536 MB (default 768); **Performance** Low / Balanced (default: renderDistance 6, simulationDistance 5) / Far (renderDistance 10, simulationDistance 8 — can crash, especially on Vulkan versions) / Keep my own (leaves the game's distance settings alone); **Resolution** 1920×1080 or 1280×720 (LWJGL 3 profiles such as 1.13+, 26.1 and 26.4.1; applies on the next launch; 26.4.1 also lists 720p/1080p in the in-game Video menu; higher resolutions use more GPU memory and may crash the Vulkan versions — see issues #3 and #6); **Graphics backend** for `26.4.1` only (Vulkan default / OpenGL Experimental); **Extra JVM options**; **Rename profile**; **Delete profile** (confirmation; game folder kept); **Worlds**, **Screenshots**, **Install Fabric API**, **Resource packs**, **Browse Modrinth** and **Install Sodium + Iris**. |
| **Worlds** (Profiles → profile → Worlds) | List, back up, restore or delete worlds. Version 2 backups include SHA-1 manifests; restore/delete first create an automatic safety backup. Legacy v1 backups restore with an unverified warning. |
| **Resource packs** (Profiles → profile → Resource packs) | Lists local packs in `resourcepacks/`; Cross enables/disables the selected pack in `options.txt` and keeps an `options.txt.bak` backup. Tessel never bundles packs. |
| **Browse Modrinth** (Profiles → profile → Browse Modrinth) | Filter **Mods**, **Shaders** or **Resource packs**, search with the PS4 keyboard, install SHA-512/SHA-1-verified files with required dependencies, and remove only manifest-owned unchanged Tessel-installed files. Uses only `api.modrinth.com` and `cdn.modrinth.com`; Mods and Shaders require a Fabric profile. |
| **Install Sodium + Iris** (Profiles → profile → Install Sodium + Iris) | One-tap pinned Fabric API + Sodium + Iris install via Modrinth for Fabric profiles on `1.16.5`, `1.18.2`, `1.19.4`, `1.20.1`, `1.20.4`, `1.20.5`, `1.20.6`, `1.21`–`1.21.4`, `1.21.6`–`1.21.11`, `26.1`–`26.1.2` (OpenGL) and `26.4.1` (explicitly switches the profile to the Experimental OpenGL backend on confirmation). Below 1024 MB it explicitly offers **Raise RAM to 1024 MB + install**, **Install without changing RAM** or **Cancel**; 512/768 MB is too low, 1280+ MB risks OOM and the 1536 MB cap stays. Refuses `1.21.5` (Sodium beta-only) and Vulkan-only `26.2`/`26.3`/other `26.4.x`. |
| **Install Fabric** (Settings → Install Fabric) | Downloads official Fabric Loader metadata/libraries from Fabric servers, verifies them and creates/selects a Fabric profile. User mods go in the profile's `mods/` folder. |
| **Install Fabric API** (Profiles → profile → Install Fabric API) | Optional for Fabric profiles: downloads the official Fabric API jar and `.sha1` sidecar from `maven.fabricmc.net`, verifies SHA-1 and places it in the profile's `mods/` folder. No other mods are downloaded or deleted. |
| **Crash report** (Settings → Crash report) | Shows a redacted summary of the profile's `logs/latest.log` and newest `crash-reports/*.txt`, and opens automatically after a Minecraft launch failure or crash evidence. User-fixable pre-launch issues (missing account/offline profile, invalid profile, incomplete Fabric or game install) show guided status/page prompts instead, so they are not presented as crashes. It never reads `account.json`, `settings.cfg`, `launcher.log` or `java.log`. D-pad/left stick scrolls; **Cross → Report a bug** opens the QR overlay for a prefilled GitHub issue with the redacted crash/log summary; **Cross** or **Circle** closes the overlay, and **Circle** returns to the previous page. |
| **Report a bug** (Settings → Report a bug) | Opens the same large centered QR overlay, encoding a prefilled GitHub issue with the Tessel version and generic bug template (no crash logs). Scan it with a phone or type the URL; **Cross** or **Circle** closes the overlay. |
| **Screenshots** (Profiles → profile → Screenshots) | Lists PNG screenshots from the profile's `screenshots/` folder with an aspect-fit preview and fullscreen Cross view. |
| **Check for updates / Quiet startup check** (Settings) | Checks the latest GitHub release over HTTPS; the startup check is on by default and silent offline. It never downloads, installs, or sends tokens/account data. |
| **Back up settings** (Settings → Back up settings) | Export/import `/data/tessel/settings_backup.cfg` for controls, diagnostics and profiles. Account data, tokens, `client_id`, worlds and screenshots are excluded. |
| **What's new** (Settings → What's new) | Opens the built-in release notes page; also appears once automatically after an upgrade. |
| **Diagnostic logging** (Settings → Diagnostic logging) | Toggles verbose native/shim logs for troubleshooting. Off by default; changes apply on the next Minecraft launch. |
| **Controls** (Settings → Controls) | Look sensitivity, Invert Y axis, Sprint mode, Swap L2 / R2, Swap Triangle / Square, Stick deadzone, and IME chat confirm mode; saved to `/data/tessel/controls.cfg`. |
| **Test network (Mojang manifest)** (Settings) | Performs an HTTPS GET to `piston-meta.mojang.com/mc/game/version_manifest_v2.json` to check connectivity. |
| **Performance** (Profiles → profile) | Per-profile distance preset saved in `launch_profiles.cfg` (`performance=<profile>|<low|balanced|far|keep>`; Balanced omitted). Balanced matches the existing PS4 patch exactly; Low=4/3, Far=10/8 with a crash warning, Keep=leave render/simulation/viewDistance untouched. Invalid saved values fall back to Balanced; legacy pre-1.6 `viewDistance` options keep working. |
