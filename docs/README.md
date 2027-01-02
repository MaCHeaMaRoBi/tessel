# Tessel documentation

The main [README](../README.md) is the quick overview: what Tessel is,
screenshots, install steps, basic controls, supported-version summary, FAQ and
disclaimer. The detailed material lives here.

| Document | Contents |
| :--- | :--- |
| [INSTALL.md](INSTALL.md) | PlayStation requirements, FTP upload, Package Installer steps, `ATTRIBUTE=2` keyboard note |
| [CONTROLS.md](CONTROLS.md) | Full launcher/menu/in-game mappings, USB mouse and keyboard, PS4 keyboard and IME behavior |
| [FEATURES.md](FEATURES.md) | Feature overview and every Settings / profile feature |
| [LOGS.md](LOGS.md) | Log files, FTP fetch commands and key `/data/tessel` console paths |
| [SIGNIN.md](SIGNIN.md) | Microsoft device-code sign-in setup (kept for when sign-in works again) |
| [VERSIONS.md](VERSIONS.md) | Full confirmed, Experimental and unsupported version lists and native families |
| [TROUBLESHOOTING.md](TROUBLESHOOTING.md) | Common problems and known limitations |
| [BUILDING.md](BUILDING.md) | Host checks, toolchain requirements and the LWJGL 2 compatibility jar |
| [RELEASES.md](RELEASES.md) | Current status, historical release notes and all What's New entries |
| [DEVELOPMENT.md](DEVELOPMENT.md) | Detailed engineering notes and source map |
| [PROFILING.md](PROFILING.md) | Host launcher flamegraph and PS4 startup timeline tools |
| [history/README.md](history/README.md) | Round-by-round history diaries and early release notes |
| [native/README.md](../native/README.md) | Native PRX stack, ABI notes and build/link recipes |
| [HANDOFF.md](../HANDOFF.md) | Current hardware test state, environment, known issues and next steps |
| [LEGAL.md](../LEGAL.md) | Full legal, licensing, source-offer and disclaimer notes |
| [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) | Packaged third-party notices and attribution |

## ⚖️ Legal & credits

Tessel is an independent community project and is not affiliated with, endorsed by, or sponsored by Microsoft, Mojang Studios, Sony Interactive Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL, JNA, Modrinth, Sodium, Iris, OptiFine, or any other third party. "Minecraft", "PlayStation", "PS4" and other names are trademarks of their respective owners.

- This repository does not contain Minecraft game files, account credentials, or Sony proprietary SDK binaries.
- Release packages bundle the owned native PRX shims and the Orbis OpenJDK 25 runtime; see [`LEGAL.md`](../LEGAL.md), [`docs/source-offer/README.md`](source-offer/README.md) and [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md).
- The project's own source is licensed under **GPL-3.0-only**; see [`LICENSE`](../LICENSE).
- Online Play is unavailable at the moment; when it is available it will use your own legitimate Microsoft account owning Minecraft: Java Edition and download game files only from Mojang's official servers. Do not use Tessel to bypass ownership or licensing requirements.

## 🗂️ Branches & further reading

- `main` — latest release **v1.29** (tag `v1.29`, Round 22: controller button remapping, Experimental Native controller (mods), Legacy4J save/fullscreen fixes, LAN discovery fix, fresh offline identity, crash-report cleanup, anti-aliased UI/background arcs; exact package hardware-tested on PS4); `native-controller` was merged and deleted, and `online-skins`, `preflight-errors`, `perf-profiling`, `round17`/`round18` were merged and deleted earlier.
- `v1.28` — previous release (Round 21: Online skins setting for offline 1.21.11/26.4.1, no crash page after a normal exit, Modrinth dependency conflict handling; exact package hardware-tested on PS4).
- `v1.27` — older release (Round 20: guided pre-launch error prompts instead of crash reports; exact package hardware-tested on PS4).
- `v1.26` — older release (Round 19: PS4 performance/JIT tuning, fast graphics defaults, faster launcher startup, profiling tools; functional changes hardware-tested via test builds).
- `v1.24` — older tested release (Round 17: single Play button with online/offline choice, per-profile performance presets).
- `v1.23` — older release (Round 16: D-pad Left in-game pick block, high-memory warning, screenshot viewer race fix, shorter README/docs).
- `v1.22` / `v1.21` / `v1.20` / `v1.19` / `v1.18` / `v1.17` / `v1.16` / `v1.15` / `v1.14` / `v1.13` / `v1.12` tags — releases, available for rollback (`v1.21`/`v1.20` tested scope is noted in [RELEASES.md](RELEASES.md)).
- [`HANDOFF.md`](../HANDOFF.md) — current hardware test state, environment, known issues and next steps.
- [`native/README.md`](../native/README.md) — native PRX stack, ABI notes and PRX build/link recipes.
- [`docs/DEVELOPMENT.md`](DEVELOPMENT.md) — detailed engineering notes and source map.
- [`LEGAL.md`](../LEGAL.md) · [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md) — legal and attribution details.
