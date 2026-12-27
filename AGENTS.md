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
- Current state: **v1.18** is the latest released/hardware-confirmed package
  (issue #5, tag `v1.18`, SHA-256
  `24d01b2d73d623c41740e1b46263740aaa4709eb4112e318c419814caef9b2c4`);
  branch `round11` holds the unreleased **v1.19** test package (Experimental
  `26.3-snapshot-1`..`3` on the existing GLFW 3.4.1 set and Experimental
  pre-1.6 `1.0`–`1.5.2` via owned `LegacyLaunch`/`map_to_resources`; no
  existing native PRX changed; test package awaiting PS4 confirmation), with
  the 20-ID `MC_CONFIRMED_VERSIONS` list (26.4.1, 26.3, 1.16.5, 1.13.2,
  1.14.2, 1.20.1, 1.20.4, 1.21.11, 24w03a, 1.20.5, 1.18.2, 1.19.4,
  1.14 Pre-Release 3, 1.14.3-pre1, 26.1-snapshot-7, 26.1, 26.2, 1.12.2,
  1.7.10, 1.6.4). Rounds 2-10 and `fix-issue-5` are merged into `main`;
  `round10` and `fix-issue-5` were deleted; `fabric-support` was left untouched.
  Release 1.18 fixes issue #5 (Modrinth environment parsing for pinned Sodium +
  Iris installs and keeping an existing Fabric API jar installed from the
  profile page), updates `THIRD_PARTY_NOTICES.md`/What's New/Diagnostic logging
  file list, and requires `TESSEL_VERSION` at build time; native PRXs are
  unchanged from 1.16.
- Known limits: online sign-in may require Mojang app approval. `26.1`/`26.2`
  are hardware-confirmed on the GLFW 3.4.1 set (26.1 OpenGL, 26.2 Vulkan);
  `26.3-snapshot-1`..3 are Experimental on the GLFW 3.4.1/GLFWVulkan set;
  `26.3-snapshot-4+` use Modern SDL. Sodium +
  Iris shader rendering is hardware-confirmed on Minecraft 26.1 only; all
  other shader versions remain Experimental and Vulkan versions (26.2/26.3/
  26.4.1) do not support shaders. 1.6.1, 1.6.2, 1.5.2 and earlier, alpha/beta
  and snapshots are unsupported; numeric 1.6.4-1.12.2 releases other than
  1.6.4/1.7.10/1.12.2 are Experimental. Legacy shim logs
  (`glfw.log`/`dlopen.log`/`openal.log`/`jit.log`) are gated off by default
  via `diagnostics.cfg`; `native/src/orbis_crashlog.c` is unbuilt legacy source.
  `jvm_native_debug` is opt-in; `jvm_stderr.log` is appended on launch.
- Docs: `HANDOFF.md` is the current state/build/runtime/native-table/limits/
  troubleshooting reference; per-round diaries and historical release notes
  are in `docs/history/`; build/usage details are in `README.md` and
  `native/README.md`; legal/attribution details are in `LEGAL.md` and
  `THIRD_PARTY_NOTICES.md`.
