# Tessel project history

Historical round diaries and early-release notes moved out of the main
[`../../HANDOFF.md`](../../HANDOFF.md) reference so that HANDOFF stays a current
index while every hash, path, rule and hardware-test lesson remains preserved.

Detailed engineering notes and the source map also live in
[`../DEVELOPMENT.md`](../DEVELOPMENT.md); native PRX stack details live in
[`../../native/README.md`](../../native/README.md).

| File | Release / scope |
| --- | --- |
| [round-1.md](round-1.md) | Early releases `v1.00`–`v1.08`: repository rename/deployment, version-compat (LWJGL 3.2.2), loading screen, bundled runtime/native PRXs, 1.08 rebuilt PRXs |
| [round-2.md](round-2.md) | Round 2 — `v1.09`: relaunch, async workers, auth refresh, HTTP hardening, PS4 stat/file ABI, fsync/temp sweep, legacy log gating, 1.16.5 shutdown-hook relaunch, 26.3 OOM/VA fixes |
| [round-3.md](round-3.md) | Round 3 — `v1.10`: Fabric profiles, per-profile RAM/JVM/rename/delete, screenshot viewer, background SHA-1 install integrity, native TLS/contract/diagnostics parity, OpenAL 3D/HRTF, CI/version tooling |
| [round-4.md](round-4.md) | Round 4 — `v1.11`: redacted crash report viewer, world manager/backups, resource packs, play stats/settings backup, optional Fabric API installer, version compatibility sweep (no native PRX changes) |
| [round-5.md](round-5.md) | Round 5 — `v1.12`: GLFW native sets and version gating, What's new page, profile colors, hash-verified world backups/safety backups, OpenAL high-priority mixer, PS4 crash-viewer/audio fixes |
| [round-6.md](round-6.md) | Round 6 — `v1.13`: background GitHub update checker, Confirmed/Experimental/Not supported labels, GLFW 3.3.2 freetype mapping, same-version native verification, menu text-field IME trigger, prefilled redacted crash issue URL, 26.1/26.2 audit |
| [round-7.md](round-7.md) | Round 7 — `v1.14`: GLFW 3.4.1 shim/GLFWVulkan wrappers and 3.4.1 native set; 26.1 OpenGL and 26.2 Vulkan confirmed; Java 25 Unsafe flag; OpenAL 3.4.1 entry points; 26.2 `--graphicsBackend vulkan` |
| [round-8.md](round-8.md) | Round 8 — `v1.15`: Stage 1 LWJGL 2.9.x support for Minecraft 1.6.4–1.12.2, owned Java platform layer/bridge PRX and compat jar, sealed-jar derived classpath copy, 1.6.4 virtual assets, crash-report QR code |
| [fix-issues-1.14.md](fix-issues-1.14.md) | Post-1.14 issue fixes on `fix-issues`: multiplayer SRV DNS resolution via `dns.conf`/jdkpatch, and restoring the 768M default heap after the 1024M Vulkan OOM report |
| [round-9.md](round-9.md) | Round 9 — `v1.16`: profile folder permissions, Modrinth browser, optional Sodium + Iris install, opt-in IME chat confirm mode, D-pad Left = Shift, Mesa NIR/realloc/SMEM shader fixes |
| [round-10.md](round-10.md) | Round 10 — `v1.17`: dark-green theme palette (`src/tessel_theme.h`), app-icon brand mark, crash/settings QR overlays, Microsoft sign-in QR, privacy/redaction/contrast tests |
| [round-11.md](round-11.md) | Round 11 / issue #5 — `v1.18`: Modrinth environment parsing and pinned Sodium + Iris fixes (existing Fabric API jar kept), notices/What's New/build/diagnostics updates, live pin audit |

All release package SHA-256 hashes and historical PRX hashes recorded in old
HANDOFF entries are kept in the corresponding round files above.
