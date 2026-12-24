# tessel agent rules

- Read `HANDOFF.md` first for current state, environment, known issues and next
  steps. `README.md` documents the project and build/deploy flow.
- This is a native PS4 (Orbis) launcher and runtime stack for Minecraft: Java
  Edition 26.4.1, built with OpenOrbis, orbis-compat, Mesa PS4 (RADV/Orbis) and
  the Orbis OpenJDK 25 runtime.
- Hard constraints:
  - Legitimate Microsoft account owning Minecraft: Java Edition for online Play;
    download game files only from Mojang official servers; never bundle game
    files. Do not add DRM/ownership-check bypasses or unlicensed code/binaries.
  - Assume GoldHEN; do not do kernel/exploit work. Ask before anything that could
    brick the console or lose user data. `kernel.bin` is user-supplied and never
    analyzed or patched.
  - Keep tokens/client secrets out of logs and source. `client_id` lives on the
    console in `/data/tessel/settings.cfg`, never in the repo.
  - Do not change network configuration (`nmcli` etc.); FTP deployment is fine.
  - Never claim hardware success until the user confirms it on the PS4.
- Own code only. Do not copy unlicensed code or rely on unlicensed binaries
  (CyreneLauncher, mesa-orbis, lwjgl-orbis, openal-soft-orbis, sdl-orbis,
  orbis-runtime-support). Reading docs/API facts is fine.
- Project name is **Tessel** (`tessel` / `TESSEL`); project code is GPL-3.0-only
  (see `LICENSE` and `THIRD_PARTY_NOTICES.md`). Keep attribution/notices in sync.
- Prefer minimal working changes; add a small host self-check for non-trivial
  logic. Run `make test` after launcher/helper changes.
- Launcher text uses `src/text_render.cpp` (`tessel_draw_text_blended`); do not
  switch back to stock `Scene2D::DrawText`, which is non-blended and mishandles
  glyph coverage.
- Local reference extracts live in `.local/opencode` (gitignored). Do not commit
  build outputs, `kernel.bin`, `.pkg` files, `pkg.gp4`, or third-party source
  checkouts (`lwjgl3/`, `opk/`, `orbis-compat/`).
- Host build dir is `~/ps4/build-tessel`; third-party trees are under `~/ps4/src/`.
  Launcher package build:

  ```sh
  export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain
  make               # builds eboot.bin + IV0000-TESS00001_00-TESSEL0000000000.pkg
  make test          # host-side self-checks (includes check-version/CI)
  make check-version # VERSION consistency across Makefile/docs/tests
  ```

  The GitHub Actions **Host tests** workflow runs `make test` and
  `python3 tools/check_version.py`; keep the explicit current-version markers
  in `README.md`, `HANDOFF.md` and `native/README.md` in sync with the Makefile
  `VERSION` (historical release notes must stay in non-matching form, e.g.
  `**1.10 release (historical):**`).

  Do not use `make -j` for the PS4 package build; host tests are fine serially.

- Package install via FTP: upload `.pkg` to `/data/pkg/` on the PS4
  (`ftp://<PS4_IP>:2121/data/pkg/`) and install from
  `Debug Settings → Game → Package Installer → hdd:/data/pkg/`. Verify user-facing
  native uploads via FTP readback/SHA-256.
- Native PRXs live on console in `/data/tessel/natives/` and can be updated without
  reinstalling the package. `libSDL3.so` must be rebuilt/relinked whenever
  `native/src/sdl3_shim.c`, `sdl_stubs.c`, `libSceImeDialog`/IME glue or related
  shim code changes; a stale object caused a stuck-at-center cursor before.
- Keyboard/IME rule: keep the **default PS4 system IME keyboard dialog**; do not
  replace it with a custom-drawn keyboard unless the user explicitly asks. The
  package `param.sfo` must keep `ATTRIBUTE --value 2` (`enter_button_cross`); with
  `0` the PS4 IME can fall back to the console-region default and reverse
  Cross/Circle on text entry. The launcher's `-Dos.name=FreeBSD` must stay because
  LWJGL's `Platform` only recognizes standard OS names; the `jdk.net.BsdSocketOptions`
  patch via `--patch-module=jdk.net=/data/tessel/jdkpatch` must stay for
  `sun.nio.ch.Net`/multicast/multiplayer on the Orbis JDK, and the
  `--patch-module=java.base=/data/tessel/jdkpatch/base` SRV DNS resolver patch
  plus `/data/tessel/dns.conf` must stay for multiplayer server-name resolution.
- Native Vulkan facts: `libvulkan` bridges RADV Orbis (`vk_icdGetInstanceProcAddr`)
  through `native/src/vulkan_shim.c`; `libSDL3` reuses the loaded `libvulkan.so.1`
  module and its WSI `wsi_orbis.c` draws the software cursor into the scan-out swap
  image with `tessel_vk_cursor_state`. The scan-out buffer is cached ONION memory;
  CPU-written pixels (cursor/overlays) must `clflush`/`sfence` their bounding box
  before flip or the display shows stripes. The external Mesa tree is at
  `~/ps4/src/mesa-ps4`; keep its orbis patches (including `ac_orbis_drm.c` DCB
  split/staging and `wsi_orbis.c`) in sync when relinking `libvulkan`.
- Engine constraints: Minecraft Java has no native controller/gamepad API. The SDL
  shim reads the PS4 pad via `scePad` and emits SDL mouse/keyboard events. Do not
  claim a native controller path exists; improve the controller→Minecraft mapping
  only if asked.
- Known open issues: online sign-in may require Mojang app approval. Round-2
  relaunch (v1.09), Round 3 (v1.10: Fabric profiles, per-profile RAM/JVM/
  rename/delete, screenshot viewer, background SHA-1 install integrity, native
  TLS/contract/diagnostics parity, OpenAL 3D/API/HRTF/audio fixes), Round 4
  (v1.11 release: redacted crash report viewer, background world manager/
  backups, resource pack manager, profile play stats/settings backup, optional
  official Fabric API installer, version compatibility sweep), Round 5
  (v1.12 release: What's new page, profile colors, hash-verified world backups
  with safety backups, hardware-confirmed GLFW sets for Minecraft 1.13.2,
  1.14.2, 1.20.1, 1.20.4 and 1.21.11; explicit refusal for unsupported LWJGL
  2/alpha-beta/3.1.2/3.3.6/unknown versions; crash-viewer benign filtering;
  highest-priority OpenAL mixer fix) and Round 6 (v1.13 release: background
  GitHub release update checker + quiet startup check, Confirmed/Experimental/
  Not supported labels with 15-ID `MC_CONFIRMED_VERSIONS` and launch warning,
  GLFW 3.3.2 freetype mapping fix, same-version native content verification,
  menu text-field IME trigger from rebuilt `libSDL3.so`/GLFW shims, prefilled
  redacted crash report issue URL) are hardware-confirmed on PS4 and merged
  into `main`; **v1.13** is the latest released/hardware-confirmed package
  (SHA-256
  `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`), and
  `round6` was fast-forward merged and deleted. Round 7 is on branch `round7`
  as the **1.14 test package** (pending PS4 hardware confirmation; not merged/
  pushed/released; host-tested with `make test`/`make check-version`): Stage A
  adds the guarded GLFW 3.4.1 shim IME/preedit ABI plus the new optional
  `natives-lwjgl/3.4.1/` native set and classifies `26.1` (OpenGL) as
  Experimental; Stage B adds real GLFWVulkan wrappers over the existing SDL3
  Vulkan/headless-WSI bridge, accepts `26.2` (Vulkan) on the same set, and
  keeps `26.3-snapshot-1`..3 unsupported; Java 25 launches add
  `--sun-misc-unsafe-memory-access=allow`. New staged 3.4.1 PRXs:
  `liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so`,
  `libglfw341.so`, `libopenal341.so` (the last adds the LWJGL 3.4.1 ALC
  event/reopen + optional AL extension entry points after the first 26.1 PS4
  launch crashed in `SOFTSystemEvents.alcEventIsSupportedSOFT`; existing shared
  `libopenal.so` stays unchanged for confirmed sets); all existing confirmed
  native PRXs/assets remain unchanged and reused (`libvulkan.so.1`/VMA/shaderc/
  spirv-cross reused unchanged for 26.2). `26.1`/`26.2` remain Experimental
  until the user confirms on PS4; `26.3` snapshots with unstaged
  `lwjgl-tinyfd`/`lwjgl-spng` remain a known Experimental caveat. Round 4 had
  no native PRX changes (staged 1.10 PRXs reused); Round 5 added 17 staged PRXs
  plus the rebuilt shared high-priority `libopenal.so`; Round 6 rebuilt
  `libSDL3.so`/`libglfw322.so`/`libglfw340.so`; Round 7 adds five new 3.4.1
  PRXs. Existing PRX hashes stay unchanged, rebuilt/new PRXs must be staged in
  `assets/` before packaging, and hardware
  success is never claimed until the user confirms on PS4. Legacy shim logs
  (`glfw.log`/`dlopen.log`/`openal.log`/`jit.log`) are gated off by default
  via `diagnostics.cfg` in rebuilt PRXs. See `HANDOFF.md`.
