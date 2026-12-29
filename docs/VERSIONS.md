# Supported Minecraft versions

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
