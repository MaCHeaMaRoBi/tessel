# Round 7 — Tessel 1.14 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Round 7 was developed on branch `round7` and is now fast-forward merged into
`main` and released as **v1.14**; it adds hardware-confirmed support for
`26.1` (GLFW 3.4.1 + OpenGL) and `26.2` (GLFW 3.4.1 + GLFWVulkan), with both
IDs added to `MC_CONFIRMED_VERSIONS` (17 IDs). The release package SHA-256 is
`70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`.

Commits (Stage A/B separable so either can be dropped):

- `1536c4a` `native: add GLFW 3.4.1 shim ABI and 3.4.1 native set for 26.1
  (Stage A)`:
  - `native/src/glfw_shim.c`: new opt-in `TESSEL_GLFW_341` guard (implies
    `TESSEL_GLFW_EXTENDED`; legacy `libglfw322.so`/`libglfw340.so` builds
    unchanged). Adds the seven LWJGL 3.4.1 IME/preedit ABI symbols
    (`glfwSetPreeditCallback`, `glfwSetIMEStatusCallback`,
    `glfwSetPreeditCandidateCallback`, `glfwGetPreeditCursorRectangle`,
    `glfwSetPreeditCursorRectangle`, `glfwResetPreeditText`,
    `glfwGetPreeditCandidate`), `GLFW_IME = 0x33007`,
    `GLFW_MANAGE_PREEDIT_CANDIDATE = 0x50004`, per-window `GLFW_IME` state and
    preedit rectangle storage, and reports version 3.4.1. Pad/mouse/keyboard
    bridge, PS4 IME dialog behavior, I-beam click/Touchpad trigger paths and
    GLFWVulkan stubs remain unchanged in this commit.
  - `src/mc_version.{h,cpp}`: `MC_NATIVE_GLFW_341` plan (`glfw-3.4.1`,
    label `GLFW 3.4.1`, dir `/data/tessel/natives-lwjgl/3.4.1`); exact
    `org.lwjgl:lwjgl:3.4.1` + rules-allowed `lwjgl-glfw` without
    `lwjgl-vulkan` maps to it (26.2 stayed unsupported in Stage A). Manifest
    estimates map 26.1 release/patch and `26.1-snapshot-8+`/`26w14a` to it,
    while `26.1-snapshot-7` remains the confirmed 3.3.3 set.
  - `src/natives_sync.{h,cpp}`: optional `GLFW_341_FILES` set with probes
    `liblwjgl341.so`→`liblwjgl.so`, `liblwjgl_opengl341.so`→
    `liblwjgl_opengl.so`, `liblwjgl_stb341.so`→`liblwjgl_stb.so`; maps
    `libglfw341.so`→`libglfw.so`, `liblwjgl_tinyfd33.so`→
    `liblwjgl_tinyfd.so`, plus existing freetype/GL/OpenAL/JNA. Bumps the
    fixed per-set working array capacity to 16 (`static_assert` guard).
  - `src/mc_launch.{h,cpp}`, `src/main.cpp`: plan-aware backend preference
    accepts optional `version_id` (26.1 selects OpenGL in Stage A).
  - `Makefile`: adds `liblwjgl341.so liblwjgl_opengl341.so liblwjgl_stb341.so
    libglfw341.so` to `NATIVE_NAMES`.
- `dfe088e` `native: add GLFWVulkan bridge and enable 26.2 on the 3.4.1 native
  set (Stage B)`:
  - `native/src/glfw_shim.c`: behind `TESSEL_GLFW_341`, real
    `glfwVulkanSupported`, `glfwGetRequiredInstanceExtensions`,
    `glfwGetInstanceProcAddress`, `glfwGetPhysicalDevicePresentationSupport`
    and `glfwCreateWindowSurface` backed by the existing SDL3 Vulkan bridge
    (`SDL_Vulkan_LoadLibrary`, `SDL_Vulkan_GetVkGetInstanceProcAddr`,
    `SDL_Vulkan_GetInstanceExtensions` returning `VK_KHR_surface`+
    `VK_EXT_headless_surface`, `SDL_Vulkan_GetPresentationSupport`,
    `SDL_Vulkan_CreateSurface`). `glfwInitVulkanLoader` stores an optional
    application loader. No change to the confirmed SDL3/26.4.1 Vulkan path.
  - `src/mc_version.cpp`: accepts 26.2 family JSON (`id` `26.2`, `26.2-*`,
    `26.2.x`) with `lwjgl-vulkan` on `MC_NATIVE_GLFW_341`; `26.3-snapshot-1`..3
    and unidentified `lwjgl-vulkan` metadata remain `MC_NATIVE_UNSUPPORTED_GLFW`.
    Manifest estimates map 26.2 release/patch/snapshots/pre-releases to
    `glfw-3.4.1`; 26.3-snapshot-1..3 remain unsupported.
  - `src/natives_sync.cpp`: adds existing `libvulkan.so.1`, `liblwjgl_vma.so`,
    `libshaderc.so`, `libspirv-cross.so` mappings into the 3.4.1 set (shared,
    non-probe, content-verified on same-version sync). No VMA rebuild needed:
    existing 3.4.3/VMA 3.4.0 PRX is ABI-compatible with 26.2's VMA usage.
  - `src/mc_launch.cpp`: `MC_NATIVE_GLFW_341` selects Vulkan for 26.2 family
    IDs and OpenGL for 26.1 (default/NULL remains OpenGL).
  - `tests/native_glfw341_test.py` added and wired into `make test`.
- `bb53a19` `launcher: allow sun.misc.Unsafe memory access on Java 25`:
  `mc_launch_spec` passes `--sun-misc-unsafe-memory-access=allow` (present in
  Mojang 26.1/26.2 JVM args; Orbis OpenJDK 25.0.4 has FFM and
  `sun.misc.Unsafe`; warning-only on 25) and `profile_jvm.h` reserves the
  prefix. The missing `logging.client.argument` (`log4j.configurationFile`)
  parity is non-blocking (Mojang logging jar has a default config) and was
  left alone.

Native PRXs (new/staged; existing confirmed assets untouched):

- LWJGL 3.4.1 built from official tag `3.4.1` (commit
  `b800ccffab14396fc529ddb6c931b7c5c5226763`) in `.work/lwjgl341/` using
  current `lwjgl_glue.c`/TLS/contract/libffi 3.5.2 (see
  `.work/lwjgl341/BUILD_NOTES.md`, `build.sh`):
  - `assets/liblwjgl341.so` = `327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26`
  - `assets/liblwjgl_opengl341.so` = `5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e`
  - `assets/liblwjgl_stb341.so` = `a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa`
- `assets/libglfw341.so` built from current `native/src/glfw_shim.c` with
  `-DTESSEL_GLFW_341` (same clang/Orbis flags as `glfw340`, adding
  `orbis_tls.o`/`orbis_contract.o`/orbis-compat `crtlib.o`, patch TLS reloc,
  `create-fself`): SHA-256
  `1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd`.
- Reused unchanged: `liblwjgl_tinyfd33.so`, `libfreetype.so`, `libGL.so.1`,
  `libopenal.so`, `libjnidispatch.so`, `libvulkan.so.1`, `liblwjgl_vma.so`,
  `libshaderc.so`, `libspirv-cross.so`, and all confirmed-version native assets
  (`libSDL3.so`, `liblwjgl*.so` modern/legacy/GLFW sets, `libglfw322.so`,
  `libglfw340.so`).

- `966b096` + `79ff5d2` `native: add LWJGL 3.4.1 OpenAL entry points for
  26.1/26.2`: first 26.1 PS4 test reached `SoundEngine` then crashed with a
  null pointer in LWJGL 3.4.1 `SOFTSystemEvents.alcEventIsSupportedSOFT`,
  because the existing shared `libopenal.so` lacked the 3.4.1 ALC event/reopen
  entry points and did not advertise `ALC_SOFT_system_events` (LWJGL only
  fills those pointers when the extension is present). `native/src/openal_fake.c`
  now exports the four missing ALC functions (`alcEventIsSupportedSOFT`
  returning `ALC_EVENT_NOT_SUPPORTED_SOFT` so Minecraft uses its polling
  device tracker, `alcEventControlSOFT`, `alcEventCallbackSOFT`,
  `alcReopenDeviceSOFT`), the remaining optional AL extension stubs reported
  by LWJGL 3.4.1 `ALCapabilities` (`alBufferDataStatic`, `alDebugMessage*EXT`/
  `alGetDebugMessageLogEXT`/`alGetObjectLabelEXT`/`alObjectLabelEXT`/
  `alPush/PopDebugGroupEXT`/`alGetPointer*EXT`, `alSourcePlayAtTime*SOFT`),
  all registered in `find_sym`, and advertises `ALC_SOFT_system_events` (with
  `ALC_SOFT_HRTF`) so LWJGL resolves the event pointers. Rebuilt as a **new**
  `assets/libopenal341.so`
  (`da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`) mapped
  only in the 3.4.1 set to `libopenal.so`; existing shared `assets/libopenal.so`
  and all confirmed sets remain byte-identical. OpenAL host self-check covers
  the new entries/extension; native sync tests cover the 3.4.1 mapping. A
  second PS4 test with the first rebuilt PRX still hit the same null pointer
  because the extension flag was false; `79ff5d2` advertises the extension so
  LWJGL populates the pointers and Minecraft selects its polling tracker.
- `fff0bd5` `launcher: force Vulkan for 26.2 via graphicsBackend launch
  argument`: 26.2 launched successfully but F3 showed OpenGL. 26.2's
  `OptionsForceDefaultGraphicsApiFix` resets `preferredGraphicsBackend` to
  `"default"` when `options.txt` lacks a `version` line (fresh launcher-made
  files have none), and its safe-startup fallback can downgrade after unclean
  exits; `PreferredGraphicsApi.DEFAULT` tries OpenGL first. `mc_launch_spec`
  now adds `--graphicsBackend vulkan` for 26.2-family IDs (Main's existing
  override argument; 26.1/confirmed versions unchanged), with host-test
  coverage.

Host verification: `make test` green (new `tests/native_glfw341_test.py`;
extended `tests/mc_version_test.cpp`, `tests/version_sweep_test.cpp`,
`tests/natives_sync_test.cpp`, `tests/mc_launch_test.cpp`,
`tests/whats_new_test.cpp`, `tests/version_check_test.py`), `make
check-version` green (`Makefile VERSION = 1.14`). The release package was
rebuilt after adding `26.1`/`26.2` to `MC_CONFIRMED_VERSIONS` and uploaded
(version 1.14, 49 files): `IV0000-TESS00001_00-TESSEL0000000000.pkg`
SHA-256 `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`
(FTP readback matched; exact copy preserved at
`.work/v1.14_release_new.pkg`). `param.sfo` has `APP_VER`/`VERSION` = `1.14`
and `ATTRIBUTE` = `2`; all packaged asset files matched the staged `assets/`.
The release package differs from the console-tested package only in
`eboot.bin` (confirmed-list/release-notes update); all 48 other files are
byte-identical.

PS4 hardware confirmation: **26.1 works (OpenGL)**, **26.2 works (Vulkan)**,
and **26.4.1 regression passed**; all 73 mapped native files under
`/data/tessel/natives*/` matched `assets/`.

Round 7 test checks (completed on the tested package before the release
rebuild):

1. Reinstalled over 1.13 so `natives_sync` created
   `/data/tessel/natives-lwjgl/3.4.1/`; verified every file under
   `/data/tessel/natives*/` matches `assets/` and package SHA-256 matches the
   uploaded copy.
2. `26.1`: `Using graphics backend OpenGL` / GLFW path, 1920x1080 60 FPS
   menus/world, controls, audio, menu text-field IME (I-beam
   click/Touchpad/chat), close/relaunch; `glfw.log` reported GLFW 3.4.1.
3. `26.2`: Vulkan backend after the `--graphicsBackend vulkan` launch
   argument fix (`Using graphics backend Vulkan`, F3 showing Vulkan), swapchain
   rendering, menu IME, shader compile and close/relaunch; the launcher also
   writes `options.txt` `preferredGraphicsBackend:"vulkan"`.
4. Refusal boundaries: `26.3-snapshot-1`..3 stay `Not supported yet`;
   `26.1-snapshot-7` stays Confirmed GLFW 3.3.3; `26.1.1`/`26.2` family
   labels Experimental.
5. Regression on confirmed versions: 26.4.1 passed; no new crash reports/log
   errors reported.

## Staged 1.14 PRX hashes (from old HANDOFF environment list)

    - **Round 7 (released in 1.14; hardware-confirmed) new staged PRXs:**
      - `assets/liblwjgl341.so` = `327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26`
      - `assets/liblwjgl_opengl341.so` = `5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e`
      - `assets/liblwjgl_stb341.so` = `a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa`
      - `assets/libglfw341.so` = `1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd`
      - `assets/libopenal341.so` = `da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`
      all other hashes above unchanged.

## Release packaging note (from old HANDOFF Next steps)

Round 7 is released as **v1.14** (hardware-confirmed on PS4; `round7` fast-forward merged into `main` and deleted; release package SHA-256 `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`). The fresh release build matched the console-tested package except for `eboot.bin` (confirmed-list/release-notes update), and the release package was uploaded to `/data/pkg/` with matching FTP readback and attached to the GitHub release.
