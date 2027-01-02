# tessel native PS4 stack

This directory holds the owned PS4/Orbis native shim sources that run alongside
the launcher and the official Minecraft Java client. The launcher package
(`eboot.bin`) is built by the root `Makefile`; the runtime PRXs are built/linked
on the host in `~/ps4/build-tessel` and deployed to `/data/tessel/natives/` on the
console as `.so` files (PRX containers).

Package builds from 1.05 onward expect the deployed PRXs and runtime bundle
to be staged under `assets/` in the repo worktree (gitignored; flat names such
as `assets/libSDL3.so`, `assets/libvulkan.so.1`, `assets/tessel-lwjgl2-compat.jar`,
`assets/jre-runtime.bundle`). `create-gp4` packs them and the launcher's
`natives_sync_bundle` copies them to `/data/tessel/natives*` on first launch
when the version stamp differs. New directories under `assets/` are not
auto-created by the OpenOrbis `create-gp4` CLI, so keep the staged files flat
in `assets/`. No PRX binaries, compatibility jar, runtime bundle or staged
assets are tracked in git.

The latest release is **v1.28** (Round 21, tag `v1.28`, branch `online-skins`
merged and deleted; GitHub release; package SHA-256
`1a43eb7ae6eb85d11f77a149ef64103b68eea7786a7c07b1d3053bf0fd1c0406`;
exact copy `.work/release-v1.28/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the release). It is launcher-only and **hardware-tested on PS4**
(exact package confirmed working), uploaded to `/data/pkg/` with matching
readback. No native PRX changed, and the staged assets are the same set used by
v1.24–v1.27 for the 1.28 package.
An unreleased **v1.29 test package** is on branch `native-controller` (not
merged, pushed or released): per-profile Experimental Native controller (mods)
for exact `1.21.11`, per-profile controller button remapping under
Settings -> Controls, a LAN discovery fix via a project-owned java.base
`MulticastSocket` patch and a fresh unique offline profile identity. Staged
native changes are `assets/libSDL3.so` (rebuilt for Native controller and again
for button remapping) and `assets/libglfw340.so` (final
`7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f`, unchanged
since the Legacy4J fullscreen fix), plus rebuilt `assets/jre-runtime.bundle`
(`63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`, 292
entries) for package version **1.29** (the latest launcher-only builds also add
pre-rasterized anti-aliased Lucide icons, smooth controller-button rings,
selected-row Native controller warning, online-guest LAN warning on the
Online skins row, anti-aliased circles/pills/rounded panels, anti-aliased
background arcs and a crisp re-rendered header, with no additional native PRX
change;
host-tested; final package built serially and uploaded to `/data/pkg/` with
matching readback, SHA-256
`33eb27d245d8906e14d7c603397fb00669e25acc933500611a1a4b5619777c60`,
copy `.work/v1.29_test_package.pkg` / `.work/v1.29_test_readback.pkg`; previous
pre-arc-AA package `.work/v1.29_test_package_before_arc_aa.pkg`, pre-issue-25 package `.work/v1.29_test_package_before_issue25.pkg`, pre-hint package `.work/v1.29_test_package_before_online_skins_lan_hint.pkg`, pre-license-fix package `.work/v1.29_test_package_before_license_fix.pkg`, pre-remap/LAN package `.work/v1.29_test_package_before_remap_lan.pkg`, pre-shapes package `.work/v1.29_test_package_before_shapes_aa.pkg`, pre-icon package `.work/v1.29_test_package_before_icons.pkg`, warning package
`.work/v1.29_test_package_warning.pkg`, save-cache package
`.work/v1.29_test_package_savecache.pkg`, fullscreen-fix package
`.work/v1.29_test_package_fullscreenfix.pkg`, pre-windowfix package
`.work/v1.29_test_package_first.pkg`; PS4 confirmation pending).
The previous release is **v1.27** (Round 20, tag `v1.27`, branch
`preflight-errors` merged and deleted; GitHub release; package SHA-256
`237f6dadafde251104db20552697770f355de39ea14ab49101d6cee40c6ab2a0`;
exact copy `.work/release-v1.27/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the release; launcher-only, exact package confirmed working on
PS4). Earlier release **v1.26** (Round 19, tag `v1.26`, branch
`perf-profiling` merged and deleted; GitHub release; package SHA-256
`6ea6a064c36b2338450eb8e9469ea4a4718ccb6cc63a01132a1b40934224a451`;
exact copy `.work/release-v1.26/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the release; launcher-only, functional changes hardware-tested on
PS4 via test builds; exact release package not uploaded to `/data/pkg/`). No
native PRX changed for v1.26 either.
Earlier release **v1.25** (Round 18, tag `v1.25`, branch `round18`
merged and deleted; GitHub release; package SHA-256
`7a26c49d46a75461845bd835261e86ded4eda0afbcd3c4d5c41e3e69a1207921`;
exact copy `.work/release-v1.25/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the release; launcher-only Lucide icon refresh; not yet tested on
a PS4; not uploaded to `/data/pkg/`). The previous tested release is **v1.24**
(Round 17, released from `main`/tag `v1.24`; package SHA-256
`e49b5ddb4f84394d1295ec4a68cfba03608eafd1deb5db43557dced4229066aa`;
exact tested copy `.work/release-v1.24/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the GitHub release; user-confirmed package passed on PS4). Round 17
is launcher-only: no native PRX changed, and the staged assets for v1.24
are the same set used by v1.23. Earlier release **v1.23** (Round 16,
released from `main`/tag `v1.23`, package SHA-256
`c5a18618ab961d41eee9252cb79e092ddfe840e3242ca785af41e780d56d83b1`;
exact tested copy `.work/release-v1.23/IV0000-TESS00001_00-TESSEL0000000000.pkg`
attached to the GitHub release; user-confirmed package passed on PS4). Earlier
release **v1.22** (Round 15,
released from `main`/tag `v1.22`, package SHA-256
`179f08bedcee24d03f918115b9ebcec44edbc2ca15409ca17584ac6f9d46e9cf`;
launcher-only, no native PRX changed). Earlier release **v1.21** (`v1.21` tag,
package SHA-256
`4c109e321fd46d2a71a1dbb5bf4daa6d9213d225ba03f8ebf6abb3fed20c1a54`; its only
native change was the staged L2 Shift `libSDL3.so` rebuild `f58898f2...`)
and **v1.20** (`v1.20` tag, package SHA-256
`2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd`) remain
available for rollback.
Round 12 adds the Accounts sign-in notice, opt-in JVM processor/GC/
JIT diagnostic logging, optional USB keyboard/mouse input default Off and
resolution-scaled 720p software cursor; Round 13 adds expanded pinned Sodium +
Iris versions, the opt-in Experimental 26.4.1 OpenGL backend, the explicit
1024 MB shader RAM offer, and benign handling of clean shader-exit log errors.
Round 12 rebuilt `libSDL3.so`, `libvulkan.so.1` and
`libglfw322.so`/`libglfw340.so`/`libglfw341.so`; all other PRXs unchanged.
Round 13 changes only one native PRX: `assets/libspirv-cross.so` was relinked
with Orbis TLS (`orbis_tls.c` + `patch_tls_relocs.py`) to fix a 26.4.1
OpenGL startup SIGSEGV in `spvc_context_create_compiler`; all other Round 12
assets and native-set mappings are reused. 26.4.1 OpenGL uses the existing
Modern SDL set, `libSDL3.so` EGL/zink GL path, `liblwjgl_opengl.so` and the
relinked `libspirv-cross.so`, while the default 26.4.1 Vulkan launch is
unchanged. **v1.19** is the previous hardware-confirmed package.
Shader rendering was hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1
(OpenGL opt-in); all other shader versions remain Experimental and untested.
**USB input status:** USB keyboard was tested on 26.1 only; USB mouse has
never been tested; USB input was not tested on other versions (USB input is
not marked hardware-confirmed). Release history by round:

- **Round 3 (1.10, hardware-confirmed):** rebuilt/relinked TLS/contract/
  diagnostics and OpenAL PRXs (SDL3, Vulkan, GL, GLFW, modern/legacy LWJGL,
  OpenAL, tinyfd, freetype, shaderc, spirv-cross, JNA, opengl/stb).
- **Round 4 (1.11, hardware-confirmed):** no native PRX changes; reused the
  1.10 staged set.
- **Round 5 (1.12, hardware-confirmed):** 17 new GLFW/TinyFD PRXs plus the
  rebuilt shared high-priority `libopenal.so`; existing 1.10/1.11 PRX hashes
  unchanged.
- **Round 6 (1.13, hardware-confirmed):** rebuilt `libSDL3.so`,
  `libglfw322.so` and `libglfw340.so` for the menu text-field IME trigger; all
  other staged assets reused.
- **Round 7 (1.14, hardware-confirmed):** new optional GLFW 3.4.1 set
  (`liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so`,
  `libglfw341.so`, `libopenal341.so`); exact `26.1` (OpenGL) and `26.2`
  (Vulkan) confirmed on PS4, other 3.4.1-family entries remain Experimental.
- **Round 8 (1.15, hardware-confirmed):** new optional LWJGL 2.9.x set
  (`liblwjgl2.so`, `tessel-lwjgl2-compat.jar`); `1.6.4`, `1.7.10` and `1.12.2`
  confirmed on PS4, other numeric `1.6.4`–`1.12.2` releases remain Experimental.
- **Round 9 (1.16, hardware-confirmed):** rebuilt `libSDL3.so` with the safe
  large-chunk `realloc` wrapper, Mesa NIR fixes and GFX6/7 SMEM clamp;
  `assets/libSDL3.so` SHA-256
  `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324`.
- **Round 10 (1.17, hardware-confirmed):** no native PRX or staged asset
  changes; reuses the 1.16 assets.
- **Issue #5 / 1.18 (hardware-confirmed):** no native PRX or staged asset
  changes; reuses the 1.16/1.17 assets.
- **Round 11 (1.19, hardware-confirmed):** no native PRX or
  native-set mapping changes; owned shared `tessel-lwjgl2-compat.jar` rebuilt
  with `LegacyLaunch` and its `TesselCanvas` fix (existing 8 classes
  byte-identical); runtime bundle adds only the project-owned
  `jdkpatch/desktop/sun/font/PlatformFontInfo.class` patch loaded by pre-1.6
  launches for AWT font rendering (it preloads the JRE `libfreetype.so` before
  returning `OrbisFontManager` so the Orbis module initializers run). The
  launcher also initializes Scene2D's frame-buffer count/index before drawing
  (launcher text fix).
- **Round 12 (1.20, released):** rebuilt
  `libSDL3.so`, `libvulkan.so.1` and
  `libglfw322.so`/`libglfw340.so`/`libglfw341.so` for optional USB
  keyboard/mouse input (public `libSceKeyboard`/`libSceMouse` sysmodules,
  default Off in Settings → Controls; USB key source tag in GLFW skips
  duplicate char synthesis) and resolution-scaled 720p software cursor
  (`wsi_orbis.c` and GL fallback scale by `height / 1080`; `libvulkan.so.1`
  relinked from the current patched Mesa tree). All other PRXs unchanged.
  USB keyboard was tested on 26.1 only; USB mouse has not been tested and USB
  input was not tested on other versions.
- **Round 17 (1.24, released):** launcher-only; no native PRX
  or staged asset changed (staged assets are the same set used by v1.23).
- **Round 19 (1.26, released and PS4-tested via test builds):** launcher-only;
  no native PRX or staged asset changed (staged assets are the same set used by
  v1.24/v1.25). Adds 384 MB reserved code cache, 2× Tier 4 JIT thresholds, fast
  graphics defaults, native-sync fingerprint/size fast path,
  permission-migration fix and profiling tools.
- **Round 20 (1.27, released and PS4-tested):** launcher-only; no native PRX
  or staged asset changed (staged assets are the same set used by
  v1.24/v1.25/v1.26). Adds guided handling for user-fixable pre-launch errors
  instead of crash reports.
- **Round 22 (1.29 test package, unreleased):** rebuilt `assets/libSDL3.so`
  (Experimental Native controller mods for exact `1.21.11`, then controller
  button remapping) and `assets/libglfw340.so` (Native controller + Legacy4J
  fullscreen fix), and rebuilt `assets/jre-runtime.bundle` (LAN multicast
  patch). `libSDL3.so`: old
  `8c0e51b3e914785c93a69fcee2b60b96a71e2e07269ed6d0b5d8d8977fd013f1`
  -> native controller
  `178ac288f35ae69b738669525f1d58d7521a519a1492476f4227f26a42bbad5f`
  (exports raw `tessel_sdl_pad_state()`; when `TESSEL_NATIVE_PAD=1`, skips
  synthetic pad→mouse/keyboard but keeps Touchpad→PS4 IME and neutral raw
  state while IME owns the pad) -> final button remapping
  `3b63e538ba8c39eb8d1541400e5635243ff65e404d7f0265cca427820f7e0899`
  (per-profile Menus/In-game remap tables mirroring `src/controls.*`:
  defaults unchanged, protected essentials, first-listed-wins duplicates,
  mode-transition seed/reset safety, IME release; Native controller path
  returns before remap). `libglfw340.so`: old
  `088e6306eac88b68ddf6cd5a77d7be02f119f24a3140578c0f295dc4741d9e6f`
  -> native controller `234a48c4202dd6f6ea86baddfa68b5b0c81dc1073c5e310af15309d1fec0eeee`
  -> Legacy4J fullscreen `2a3027afab8050e3d70a84d307c505367bb025d1eb79b51cdd2f67cd56bdf40c`
  -> final `7e12dca49421aa851dd645c32c8eaf49349131a940098dae1a5db28da34f9d9f`
  (exposes GLFW joystick/gamepad 0 from that snapshot in native mode; returns
  no joystick when off). The final rebuild also fixes Legacy4J's
  `overrideWidth=720` / `overrideHeight=408` fullscreen window whenever
  Legacy4J is installed (separate `TESSEL_LEGACY4J_FULLSCREEN=1|0` per-launch
  flag, independent of Native controller mode): `glfwCreateWindow` and
  `glfwSetWindowMonitor` use the monitor video mode instead of the requested
  size (matching real GLFW) and resize the SDL window, so the 1920x1080
  scan-out is filled instead of drawing 720x408 in the bottom-left. Profiles
  without Legacy4J receive `0` and keep the old path. `assets/jre-runtime.bundle`:
  old `eeac80d5f32886b2cd9beb852e5724e0aac908d7ea7f9f2c057f91f64dda1e71`
  -> new `63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`
  (292 entries; adds `jdkpatch/base/java/net/MulticastSocket.class`,
  SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`,
  OpenJDK-derived GPLv2+CE source `java/java/net/MulticastSocket.java`, SHA-256
  `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`).
  Button remapping is a launcher + `libSDL3.so` change; no new launch flags,
  no `preferIPv4Stack`, and no account/session/signature patches or mods.
  Old assets backed up in `.work/native_controller_old/`,
  `.work/native_controller_windowfix_old/` and
  `.work/legacy4j_fullscreen_old/`. Host-tested only; PS4 confirmation
  pending.
- **Round 21 (1.28, released and PS4-tested):** launcher-only; no native PRX
  or staged asset changed (staged assets are the same set used by
  v1.24–v1.27). Adds the per-profile Online skins (needs internet) setting for
  offline play on 1.21.11/26.4.1, no crash page after a normal exit, and better
  Modrinth dependency conflict handling.
- **Round 18 (1.25, untested release):** launcher-only; no native PRX
  or staged asset changed (staged assets are the same set used by v1.24).
- **Round 16 (1.23, released):** rebuilt only
  `assets/libSDL3.so` (SHA-256
  `8c0e51b3e914785c93a69fcee2b60b96a71e2e07269ed6d0b5d8d8977fd013f1`) for D-pad Left in-game middle click
  (pick block); menus keep D-pad Left cursor movement and L2 Shift quick-move;
  no other PRX or staged asset changed.
- **Round 13 (1.20, released):** relinked
  `assets/libspirv-cross.so` with Orbis TLS (`db49242f...`) to fix the 26.4.1
  OpenGL startup crash in SPIRV-Cross; no other PRX or native-set mapping
  changed and the Round 12 five-PRX set is reused. Launcher adds 15 more
  Experimental pinned Fabric API + Sodium + Iris targets, opt-in per-profile
  `26.4.1` OpenGL (existing Modern SDL `/data/tessel/natives/` set;
  `libSDL3.so` EGL/zink + existing `liblwjgl_opengl.so` + relinked
  `libspirv-cross.so`; default Vulkan launch byte-identical) and the explicit
  1024 MB shader RAM-raise confirmation offer. Shader rendering was
  hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in); all
  other shader versions remain Experimental and untested.

Detailed per-round notes, hashes and build recipes follow below. Release
package hashes are recorded in `HANDOFF.md` and the per-round sections.

## Source files

| File | Purpose |
| --- | --- |
| `src/sdl3_shim.c` | Real SDL3 core shim: window/display/EGL GL path, event queue, PS4 pad → SDL mouse/keyboard bridge, PS4 system IME keyboard dialog integration (including menu text-field click clipboard probe and Touchpad fallback → `SDL_StartTextInput` on legacy GLFW clients), clipboard, Vulkan loader bridge + `tessel_vk_cursor_state` hook. Round 9 adds the opt-in IME chat-confirm mode (`ime_chat_confirm`); menu/inventory Shift quick-move is now held on L2, D-pad Left moves the cursor, and gameplay Circle = sneak; Round 12 adds default-off optional USB keyboard/mouse input via public `libSceKeyboard`/`libSceMouse` sysmodules (per-source pad/USB merge, direct typing, hotplug cleanup); Round 16 maps D-pad Left to a middle click (pick block) in-world only, clearing the pad middle button on menu transitions without releasing a USB mouse middle hold; Round 22 adds per-profile Menus/In-game button remapping (mirrors `src/controls.*`, defaults unchanged, protected essentials, first-listed-wins duplicates, transition seed/reset safety, Native controller path returns before remap) |
| `src/sdl_stubs.c` | Generated link-only SDL3 stubs for the remaining LWJGL SDL symbol set (do not hand-edit; edit only if removing symbols implemented in `sdl3_shim.c`) |
| `src/realloc_safe.c` | `realloc` interposer linked with `-Wl,--wrap=realloc` into `libSDL3.so`: routes chunks at/above 192 KiB through `malloc` + bounded `min(old,new)` copy + `free` to avoid the OpenOrbis musl mmap-shrink overflow; smaller heap chunks keep musl's normal in-place `realloc` |
| `src/vulkan_shim.c` | `libvulkan.so.1` loader entry point over Mesa RADV Orbis (`vk_icdGetInstanceProcAddr`): loader-style `vkEnumerateInstanceLayerProperties`, Mesa logging env, present/submit diagnostics |
| `src/lwjgl_glue.c` | POSIX dlopen/dlsym/dlclose over Orbis modules, LWJGL library-path override (handle/path registry), Orbis JDK PRX contract hooks |
| `src/lwjgl2_shim.c` | Owned LWJGL 2 platform bridge for the LWJGL 2.9.x set (Minecraft 1.6.4–1.12.2): loads the confirmed `/data/tessel/natives/libSDL3.so` for EGL/Mesa zink fixed-function GL, window/context, pad→mouse/keyboard SDL3 event queue and IME/clipboard; exposes `TesselBridge` JNI and `extgl_*` hooks. Compiled into `assets/liblwjgl2.so` with upstream LWJGL 2.9.x generated GL/AL JNI wrappers |
| `src/lwjgl2_al.c` | Owned LWJGL 2 OpenAL loader/glue: loads `/data/tessel/natives-lwjgl/2.9.x/libopenal.so` with `sceKernelLoadStartModule`/`sceKernelDlsym`, Orbis contract/initializer hooks and `AL_nCreate`/`nDestroy`/`resetNativeStubs` (complete LWJGL 2 native surface) |
| `src/glfw_shim.c` | GLFW 3.3/3.4 C ABI shim over the libSDL3 PRX, loaded as `libglfw.so` in per-version native directories. Shape-aware `glfwCreateStandardCursor`/`glfwSetCursor` tokens detect the I-beam over editable EditBoxes and open the PS4 IME on click (Round 6). Round 12 skips synthetic char callbacks for USB-sourced key events (`TESSEL_USB_KEY_SRC`) so USB text arrives once via `SDL_EVENT_TEXT_INPUT`. Compile-time `TESSEL_GLFW_EXTENDED` adds the GLFW 3.3+/3.4 API subset (title storage/query, `GLFW_NO_API` handling, version reported as 3.4.0) only for `libglfw340.so`; `libglfw322.so` is unchanged. Round 7 adds `TESSEL_GLFW_341` (implies `TESSEL_GLFW_EXTENDED`) for `libglfw341.so`: version 3.4.1, the mandatory LWJGL 3.4.1 IME/preedit ABI (`glfwSetPreeditCallback`, `glfwSetIMEStatusCallback`, `glfwSetPreeditCandidateCallback`, `glfwGetPreeditCursorRectangle`, `glfwSetPreeditCursorRectangle`, `glfwResetPreeditText`, `glfwGetPreeditCandidate`, `GLFW_IME`, `GLFW_MANAGE_PREEDIT_CANDIDATE`) and real `GLFWVulkan` wrappers backed by the existing SDL3 Vulkan/headless-WSI bridge (`glfwCreateWindowSurface`, `glfwGetInstanceProcAddress`, `glfwGetRequiredInstanceExtensions`, `glfwGetPhysicalDevicePresentationSupport`, `glfwVulkanSupported`, `glfwInitVulkanLoader`) |
| `src/tinyfd_shim.c` | Minimal TinyFileDialogs JNI stub for legacy LWJGL 3.2.2 clients. Compile-time `TESSEL_TINYFD_33` adds the LWJGL 3.3+ `ntinyfd_getGlobalChar`/`getGlobalInt`/`setGlobalInt` JNI surface only for the `liblwjgl_tinyfd33.so` build; the legacy `liblwjgl_tinyfd322.so` build and JNI surface remain unchanged |
| `src/lwjgl316_threadlocal.c` | Owned JNI replacement for LWJGL 3.1.6's JVMTI-dependent `ThreadLocalUtil` native surface, compiled only into `liblwjgl316.so`: `jvmtiGetJNIFunctionTable` allocates a copy of the current JNIEnv function table using `GetVersion`-derived sizing (same layout LWJGL 3.2.1+ uses) and `jvmtiDeallocate` frees it, avoiding the NULL JVMTI environment on the Orbis JDK |
| `src/dyncall_wx_orbis.c` | Orbis executable-memory allocator for legacy dyncall callbacks |
| `src/orbis_crashlog.c` | Legacy diagnostic crash-logger source; **not linked into shipped PRXs** (so `/data/tessel/crashlog_enable`/`crash.log` are not active in release builds) |
| `src/openal_fake.c` | OpenAL 1.1 software mixer over 48 kHz stereo S16 `sceAudioOut`; round 3 adds mono spatial panning, cone attenuation, per-source/global distance models (`AL_EXT_source_distance_model`/`AL_EXT_LINEAR_DISTANCE`), scalar/vector getters, validated API error handling, audio-output pacing/fresh-source fixes and `ALC_SOFT_HRTF` binaural rendering; the 1.12 release runs the mixer thread at `ORBIS_KERNEL_PRIO_FIFO_HIGHEST` so FPS drops do not starve `sceAudioOutOutput` and distort audio. Round 7 adds the LWJGL 3.4.1 ALC/AL capability entry points (`alcEventIsSupportedSOFT` reporting unsupported so Minecraft uses polling tracking, `alcEventControlSOFT`/`alcEventCallbackSOFT`/`alcReopenDeviceSOFT`, plus optional AL extension stubs) for the new 3.4.1-only `libopenal341.so` |
| `src/jnidispatch.c` | Minimal JNA `jnidispatch` JNI entry points (JNA 7.0.4 ABI) |
| `src/ffi_orbis.c`, `src/ffi_stub.c` | libffi executable closure arena + link-time stubs |
| `src/gl_shim.c` | Minimal `libGL.so.1` proc-address shim forwarding to `SDL_GL_GetProcAddress`; exports `glXGetProcAddress`/`glXGetProcAddressARB` aliases for LWJGL 3.2.x |
| `src/orbis_contract.c` | Orbis JDK loader contract exports (`orbis_set_debug_log`, `orbis_configure_runtime_v2`, `orbis_run_initializers`); init-array constructor enables musl thread locks via named `__libc` `threads_minus_1` offset `0x0c` |
| `src/orbis_tls.c` | External 16 KiB per-thread TLS block for PRXs (loader supplies none); round 3 uses 128 slots recycled via an Orbis pthread key destructor + generation token, with offset bounds check |
| `src/tessel_diag.h` | Shared optional-log gate (`/data/tessel/diagnostics.cfg`); round 3 matches launcher parser semantics (`verbose_logs`/`enabled`, trimmed exact case-insensitive `1/on/true/yes`, last line wins, 255-byte `fgets` chunking within 511-byte read window); included by the SDL3, Vulkan, GL, GLFW, LWJGL glue, LWJGL 2 bridge/OpenAL, OpenAL, tinyfd and dyncall shims |
| `src/profiles/default_offline.json` | Local offline profile sample identity (runtime generates fresh unique `Player_<random>` + v4 UUID; existing profiles/UUIDs/worlds preserved) |
| `patch_tls_relocs.py` | Patches `R_X86_64_DTPMOD64` relocations to `NONE` and rejects unsupported TLS relocations before `create-fself` (atomic rewrite) |

External host trees used by the build (not vendored/tracked here): OpenOrbis
toolchain `~/ps4/OpenOrbis/PS4Toolchain`, orbis-compat
`~/ps4/src/orbis-compat`, Mesa PS4 `~/ps4/src/mesa-ps4` (`build-orbis/`),
LWJGL 3 source `~/ps4/src/lwjgl3` (plus tag checkouts such as
`~/ps4/src/lwjgl3-3.4.1`), LWJGL 2 source `~/ps4/src/lwjgl2`, libffi
`~/ps4/src/libffi-3.5.2`, and host build directory `~/ps4/build-tessel`
(symlinked to `~/ps4/build-ps4mc` on the dev host).

## PRX build recipe

All PRX links use the Orbis TLS linker script and reloc patch:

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

Remove stale `.elf/.oelf/.prx` before `create-fself`.

### `libSDL3.so`

Compile `src/sdl3_shim.c` with `-O2` and the existing `src/sdl_stubs.c` object
(kept at `-O0` matching its original build) with clang for the Orbis target and
include dirs:

- `~/ps4/build-tessel/sdl/inc` (host SDL3 3.4.22 headers)
- `~/ps4/src/mesa-ps4/include` (EGL headers)
- `~/ps4/src/orbis-compat/include` (or `<repo>/orbis-compat/include` for a local checkout; `orbis_log.h` etc.)
- `-isystem $TC/include`

Compile `src/realloc_safe.c` with the same target flags and link it with
`-Wl,--wrap=realloc`. It only changes `realloc` for chunks at/above 192 KiB
(the OpenOrbis musl mmap-backed shrink overflow); smaller heap chunks use the
normal musl path.

The link (see host `.work/link_sdl.sh`; recreate if missing) combines:

- `sdl/sdl3_shim.o.new`, `sdl/sdl_stubs.o`, `sdl/realloc_safe.o`,
  `core/orbis_tls.o.new`, `core/orbis_contract.o`,
  `$ORBISCOMPAT/build/crt/crtlib.o` (with `ORBISCOMPAT=$HOME/ps4/src/orbis-compat`)
  and `-Wl,--wrap=realloc`
- Mesa static archives: `libaddrlib.a`, `libamd_common.a`, `libEGL.a`,
  `libzink.a`, `libdri.a`, `libgallium-26.3.0-devel.a`, `libswdri.a`,
  `libzinkwinsys.a`, `libGLESv1_CM.a`, `libGLESv2.a`, `libglapi.a`,
  `libmesa_sse41.a`, `libz.a`, `liborbis-compat.a`
- `--whole-archive libvulkan_radeon.a --no-whole-archive`
- `-L$TC/lib -lc -lc++ -lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut
  -lScePad -lSceUserService -lSceImeDialog -lSceIme -lSceCommonDialog
  -lSceSysmodule -lSceSystemService -lSceMouse -lSceKeyboard`

Upload `libSDL3.new.prx` to `/data/tessel/natives/libSDL3.so` (and restage it
as `assets/libSDL3.so` for package builds). `libSDL3` must be rebuilt whenever
`sdl3_shim.c`/`sdl_stubs.c` changes; the deployed `.so` is loaded by LWJGL and
by `libGL.so.1`'s `eglGetProcAddress` shim.

### `libvulkan.so.1`

Link `vulkan_shim.o` + `orbis_tls.o.new` + `orbis_contract.o` + compat
`crtlib.o` + Mesa `libaddrlib.a`/`libamd_common.a`/`libz.a`/`liborbis-compat.a` +
`--whole-archive libvulkan_radeon.a --no-whole-archive` + Sce libs (`-lc -lc++
-lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut -lScePad
-lSceUserService`), patch TLS relocs and `create-fself`. Upload
`libvulkan.prx` to `/data/tessel/natives/libvulkan.so.1`. See host
`.work/opencode/vkbuild/link_vulkan.sh` for the current recipe.

### Other PRXs

`liblwjgl.so`, `liblwjgl_vma.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`,
`libopenal.so`, `libfreetype.so`, `libshaderc.so`, `libspirv-cross.so`,
`libjnidispatch.so`, `libGL.so.1` are built in `~/ps4/build-tessel` from the
corresponding `native/src` sources and host libraries, then uploaded to
`/data/tessel/natives/` with `.so`/`.so.1` names. The JVM loads them from
`/data/tessel/natives/` via `java.library.path`, JNA paths and
`org.lwjgl.librarypath`.

### Legacy LWJGL 3.2.2 native set (`natives-lwjgl/3.2.2/`)

For old Minecraft clients (1.16.5-era / LWJGL 3.2.2) the launcher selects the
separate `/data/tessel/natives-lwjgl/3.2.2/` directory when the version JSON's
`org.lwjgl:lwjgl` artifact is `3.2.2`. Build the LWJGL 3.2.2 core/opengl/stb
native sources from a `lwjgl3` 3.2.2 source checkout plus dyncall 1.x with the
same clang flags as the modern LWJGL natives, link `lwjgl_glue.o` into core as
`liblwjgl322.so`, and build `native/src/glfw_shim.c` (using host SDL3 and GLFW
headers) as `libglfw322.so`. `glfw_shim.c` resolves SDL3 symbols at runtime from
`/data/tessel/natives/libSDL3.so`. The launcher syncs the staged legacy assets
(`assets/liblwjgl322.so`, `liblwjgl_opengl322.so`, `liblwjgl_stb322.so`, `liblwjgl_tinyfd322.so`,
`libglfw322.so`) into that directory, alongside copies of `libGL.so.1`
(with `glXGetProcAddress` aliases), `libopenal.so`, and `libjnidispatch.so`.
The legacy set is included in package/launcher 1.07+ and rebuilt for 1.09;
1.16.5 menu/world are supported with the native fixes and bundled legacy set
(hardware-confirmed in 1.09). The 1.10/1.11 staged binaries are unchanged in
Round 5 except the shared `libopenal.so` rebuilt with the high-priority mixer
thread for the 1.12 release. Round 5 adds hardware-confirmed GLFW sets under
separate directories for the tested LWJGL 3 families (1.13.2, 1.14.2, 1.20.1,
1.20.4 and 1.21.11; below); remaining unsupported LWJGL 2/unknown/ambiguous
families stay refused (supported LWJGL 2.9.x numeric releases use the separate
`2.9.x` set below). Round 6 rebuilds the shared `libSDL3.so` for the menu text-field IME
trigger and maps the existing staged `libfreetype.so` into the GLFW 3.3.2 set
too (launcher-side `natives_sync`, no freetype rebuild; see Round 6 below).

### GLFW native sets (`natives-lwjgl/3.1.6`, `3.2.1`, `3.3.1`, `3.3.2`, `3.3.3`, `3.4.1`)

The five legacy GLFW sets (`3.1.6`, `3.2.1`, `3.3.1`, `3.3.2`, `3.3.3`) are
**hardware-confirmed on PS4 in the 1.12 release** (tested with 1.13.2, 1.14.2,
1.20.1, 1.20.4 and 1.21.11). The `3.4.1` set is **hardware-confirmed on PS4 in
the 1.14 release** for exact `26.1` (OpenGL) and `26.2` (Vulkan); other
`3.4.1`-family snapshots/pre-releases stay Experimental.
`natives_sync_bundle()` treats them as additive optional
sets: each is copied only when all of its unique probe assets are present in
`/app0/assets/`, an absent optional set is skipped cleanly, and a partially
staged set fails loudly. Modern SDL3 and legacy 3.2.2 remain required.
`natives_set_ready()` verifies every destination file for the selected plan; the
launcher refuses to launch/download `client.jar` if the set is incomplete. When
the package version stamp already matches, the small optional GLFW sets
and the small shared PRXs (`libopenal.so`, `libGL.so.1`, `libjnidispatch.so`,
`libfreetype.so`) in required sets are content-verified (SHA-1) and any
mismatched mapped file is repaired, so a same-version rebuilt PRX hotfix (for
example the high-priority `libopenal.so`) still replaces a stale installed
copy; large modern/legacy PRXs remain stamp-skipped.

| Plan/family | Minecraft range | Destination directory | Source assets → destination names |
| --- | --- | --- | --- |
| LWJGL 3.1.6 | 1.13–1.13.2 | `/data/tessel/natives-lwjgl/3.1.6/` | `liblwjgl316.so`→`liblwjgl.so`, `liblwjgl_opengl316.so`→`liblwjgl_opengl.so`, `liblwjgl_stb316.so`→`liblwjgl_stb.so`, existing `libglfw322.so`→`libglfw.so`, existing `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` (no tinyfd/freetype) |
| LWJGL 3.2.1 | 1.14–1.14.2 | `/data/tessel/natives-lwjgl/3.2.1/` | `liblwjgl321.so`→`liblwjgl.so`, `liblwjgl_opengl321.so`→`liblwjgl_opengl.so`, `liblwjgl_stb321.so`→`liblwjgl_stb.so`, existing `libglfw322.so`→`libglfw.so`, existing `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` (no tinyfd/freetype) |
| LWJGL 3.3.1 | 1.19–1.20.1 | `/data/tessel/natives-lwjgl/3.3.1/` | `liblwjgl331.so`, `liblwjgl_opengl331.so`, `liblwjgl_stb331.so`, `libglfw340.so`→`libglfw.so`, `liblwjgl_tinyfd33.so`→`liblwjgl_tinyfd.so`, existing `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` |
| LWJGL 3.3.2 | 1.20.2–1.20.4 | `/data/tessel/natives-lwjgl/3.3.2/` | `liblwjgl332.so`, `liblwjgl_opengl332.so`, `liblwjgl_stb332.so`, `libglfw340.so`, `liblwjgl_tinyfd33.so`, existing `libfreetype.so` (Round 6 mapping fix), `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` |
| LWJGL 3.3.3 | 1.20.5–1.21.11 and matching snapshots | `/data/tessel/natives-lwjgl/3.3.3/` | `liblwjgl333.so`, `liblwjgl_opengl333.so`, `liblwjgl_stb333.so`, `libglfw340.so`, `liblwjgl_tinyfd33.so`, existing `libfreetype.so`, `libGL.so.1`, `libopenal.so`, `libjnidispatch.so` |
| LWJGL 2.9.x | 1.0–1.5.2 and 1.6.4–1.12.2 numeric releases (`1.6.4`, `1.7.10`, `1.12.2` plus `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7`, `1.5.2` confirmed; other pre-1.6 and other numeric releases Experimental) | `/data/tessel/natives-lwjgl/2.9.x/` | new `assets/liblwjgl2.so`→`liblwjgl64.so` and `liblwjgl.so`, new `assets/tessel-lwjgl2-compat.jar`→same, shared `libopenal.so`, `libjnidispatch.so`; reuses confirmed `libSDL3.so` from `/data/tessel/natives/` at runtime |
| LWJGL 3.4.1 | 26.1 (OpenGL), 26.2 (Vulkan) confirmed; matching 26.1-snapshot-8+/26w14a/26.2 snapshots Experimental | `/data/tessel/natives-lwjgl/3.4.1/` | new `liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so`, new `libglfw341.so`→`libglfw.so`, `liblwjgl_tinyfd33.so`, existing `libfreetype.so`, `libGL.so.1`, `libopenal.so`, `libjnidispatch.so`, `libvulkan.so.1`, `liblwjgl_vma.so`, `libshaderc.so`, `libspirv-cross.so`; 26.1 uses OpenGL, 26.2 uses Vulkan |

The LWJGL cores/opengl/stb PRXs for 3.1.6/3.2.1/3.3.1/3.3.2/3.3.3/3.4.1 are
built externally from the corresponding LWJGL source tags with the project's
`lwjgl_glue.c`/dyncall or libffi setup (see `THIRD_PARTY_NOTICES.md`). For 3.1.6,
`native/src/lwjgl316_threadlocal.c` is compiled in place of the stock
JVMTI-dependent `ThreadLocalUtil` source; 3.2.1/3.3.x/3.4.1 use their stock
implementations. LWJGL 3.4.1 uses current libffi 3.5.2 built against the
3.4.1 bundled headers (no dyncall). `libglfw340.so` is built from
`native/src/glfw_shim.c` with `-DTESSEL_GLFW_EXTENDED`; `libglfw341.so` uses
`-DTESSEL_GLFW_341` and reports GLFW 3.4.1; `liblwjgl_tinyfd33.so` is built
from `native/src/tinyfd_shim.c` with `-DTESSEL_TINYFD_33` and is compatible
with 3.4.1. Do not rebuild the legacy `libglfw322.so`/`liblwjgl_tinyfd322.so`
with those macros; the 1.10/1.11 legacy assets are unchanged. All 17 Round 5
assets plus the five Round 7 new assets are staged flat in `assets/` (see
`Makefile` `NATIVE_NAMES`) for packaging. Launcher-side native selection and
plan-aware OpenGL/Vulkan backend behavior (`version_id` selects Vulkan for
26.2 and OpenGL for 26.1 on the same 3.4.1 plan) live in `src/mc_version.cpp` /
`src/natives_sync.cpp` / `src/mc_launch.cpp`.

`libglfw341.so` build recipe (Round 7): compile `native/src/glfw_shim.c` with
the Orbis clang flags plus `-D__PS4__ -DPS4 -D__ORBIS__ -D_BSD_SOURCE=1
-D_FILE_OFFSET_BITS=64 -I.work/glfwbuild/include -isystem
~/ps4/build-tessel/sdl/inc` and `-DTESSEL_GLFW_341`; link with
`orbis_tls.o`/`orbis_contract.o` (current sources), orbis-compat
`build/crt/crtlib.o`, `-L$TC/lib -lc -lkernel`, patch TLS relocs and run
`create-fself`. LWJGL 3.4.1 core/opengl/stb recipes and reproducible build
script are in `.work/lwjgl341/build.sh` / `BUILD_NOTES.md` (which copy the
external `~/ps4/src/lwjgl3-3.4.1` tag checkout, not vendored).

### LWJGL 2.9.x native set (`natives-lwjgl/2.9.x/`)

For numeric Minecraft `1.6.4`–`1.12.2` releases and pre-1.6 `1.0`–`1.5.2`
releases using `org.lwjgl.lwjgl:lwjgl` `2.9.x`, the launcher selects
`/data/tessel/natives-lwjgl/2.9.x/` and adds
`tessel-lwjgl2-compat.jar` to the classpath. The set contains
`liblwjgl2.so` mapped as both `liblwjgl64.so` and `liblwjgl.so`, plus
`tessel-lwjgl2-compat.jar`, shared `libopenal.so` and `libjnidispatch.so`.
Official `lwjgl.jar`/`lwjgl_util.jar` are downloaded by Minecraft's verified
install from Mojang and remain byte-identical (the launcher derives an
unsealed classpath copy under `/data/tessel/tmp/lwjgl2-unsealed/`).

Bridge PRX (`assets/liblwjgl2.so`): compile the external upstream LWJGL
source tag `lwjgl2.9.3` at `~/ps4/src/lwjgl2` (not vendored) with the patched
generator to emit the GL/AL JNI wrapper C (157 GL C files, 3 AL C files, plus
common/AL/ALC/EFX/tools/BufferUtils/GLContext support objects), link with
`native/src/lwjgl2_shim.c`/`lwjgl2_al.c`, current
`orbis_contract.c`/`orbis_tls.c`, orbis-compat `crtlib.o`, patch TLS relocs and
run `create-fself` into `assets/liblwjgl2.so` (gitignored). See the Round 8
section below for hashes and details.

Compatibility jar (`assets/tessel-lwjgl2-compat.jar`): owned GPL-3.0-only
Java platform layer under `java/` with no official LWJGL code or jars
bundled. Build and verify it from the repo root with:

```sh
make lwjgl2-compat-jar
# Or pass the downloaded official API jar explicitly:
make lwjgl2-compat-jar LWJGL2_API_JAR=/path/to/lwjgl-2.9.4-nightly-20150209.jar
```

The target compiles the nine sources in `Makefile` `LWJGL2_COMPAT_SOURCES`
(`LinuxSysImplementation`, `LinuxDisplay`, `LinuxContextImplementation`,
`TesselBridge`, `TesselPeerInfo`, `TesselToolkit`, `TesselClipboard`,
`TesselGraphicsEnvironment`, and `LegacyLaunch` for pre-1.6 applets) against
the official `lwjgl-2.9.4-nightly-20150209.jar`
with `javac --add-exports java.desktop/sun.java2d=ALL-UNNAMED`, creates
`build/tessel-lwjgl2-compat.jar`, and compares every entry name and
uncompressed byte with `assets/tessel-lwjgl2-compat.jar` via
`python3 tools/check_jar_contents.py` (jar metadata ignored). The target
writes only under `build/` and does not modify `assets/`; copy
`build/tessel-lwjgl2-compat.jar` over `assets/tessel-lwjgl2-compat.jar` to
stage a refreshed package asset, then rerun the target to verify. If the
staged asset is absent the final comparison fails after building, so stage the
copy and rerun.

The official API jar input is downloaded from Mojang's library server as
Minecraft 1.12.2's `org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209` runtime
library: `https://libraries.minecraft.net/org/lwjgl/lwjgl/lwjgl/2.9.4-nightly-20150209/lwjgl-2.9.4-nightly-20150209.jar`
(SHA-1 `697517568c68e78ae0b4544145af031c81082dfe`). It is downloaded, not
committed, and must never be added to the repo or `assets/`; the Makefile's
default lookup paths are scratch `.work/` paths. `tests/lwjgl2_compat_test.py`
also rejects official LWJGL 2 jars under `assets/`; its optional host compile
probe uses `.work/lwjgl2/lwjgl-2.9.4-nightly-20150209.jar` when present.

## PS4 keyboard (IME) notes

`sdl3_shim.c` implements SDL's text-input entry points using the **default PS4
system IME dialog** (`sceImeDialogInit` etc.), not a custom keyboard:

- `SDL_StartTextInput` marks a pending open; `pump_pad` waits for controller
  neutral, releases game input, hides the Vulkan software cursor and calls
  `sceImeDialogInit` with centered position (960,540), UTF-16 buffers cast to
  `wchar_t*`, `ORBIS_TYPE_BASIC_LATIN`, `ORBIS_BUTTON_LABEL_DEFAULT`.
- `SDL_PollEvent`/`SDL_PumpEvents` poll `sceImeDialogGetStatus` every frame;
  `ORBIS_DIALOG_OK` converts UTF-16 → UTF-8 and pushes `SDL_EVENT_TEXT_INPUT`
  (Minecraft inserts it into the focused `EditBox`), then `sceImeDialogTerm`.
  Cancel/timeout/`SDL_StopTextInput` use `ForceClose`/`Term`.
- While the dialog is up the system intercepts pad input
  (`OrbisPadData.buttons` exposes `0x80000000` Intercepted and masks buttons);
  the shim suppresses game input until the controller is neutral.
- **Menu text-field click trigger (Round 6)**: legacy Minecraft GLFW clients
  have no `SDL_StartTextInput`/GLFW text-input-start call for menu fields. On a
  menu/cursor Cross press, `sdl3_shim.c` schedules a Ctrl+A/C probe 30 ms
  later; Minecraft focuses the clicked EditBox synchronously. If the EditBox
  writes its selected text through the clipboard callback
  (`SDL_SetClipboardText`), the captured text is reused directly as IME
  prefill and `SDL_StartTextInput(NULL)` opens the IME immediately once the
  controller is neutral (no second capture wait). An unbound Touchpad press in
  menu/cursor mode remains a manual fallback (`[sdl] menu touchpad ->
  StartTextInput`). In-world gameplay Touchpad still maps to `Tab` (player
  list); chat/command still opens the IME from D-pad right/`T` or `/` in
  `glfw_shim.c`.
- **Package `param.sfo` must have `ATTRIBUTE = 2` (bit 1, `enter_button_cross`).**
  With `ATTRIBUTE = 0` the common dialog falls back to the console-region default
  and Circle becomes Enter / Cross Back even when
  `sceSystemServiceParamGetInt(ENTER_BUTTON_ASSIGN)` reports Cross. With
  `ATTRIBUTE = 2`, Cross enters/selects, Circle backs/cancels, R2 confirms.

The shim also keeps diagnostic IME logging (`StartTextInput`, panel/result lines,
`enterAssign`, pad transition logs) in `/data/tessel/sdl.log` when verbose logging
is enabled (`/data/tessel/diagnostics.cfg`); useful while verifying keyboard
changes.

## Vulkan WSI / cursor

- `wsi_orbis.c` lives in the external Mesa tree
  (`~/ps4/src/mesa-ps4/src/vulkan/wsi/wsi_orbis.c`) and is linked into
  `libvulkan`. It exports `tessel_vk_cursor_state(int x, int y, int visible)`;
  `sdl3_shim.c` resolves this via `sceKernelDlsym` and pushes cursor state.
- Verbose diagnostic logging in `sdl3_shim.c`/`vulkan_shim.c`/`gl_shim.c` and
  Mesa is gated by `/data/tessel/diagnostics.cfg` (`verbose_logs=1`, toggled from
  launcher Settings -> Diagnostic logging). Off by default; when off no new
  `sdl.log`, `mesa.log`, `vk_shim.log` or `gl.log` output is written.
- Round 2 routes the legacy `glfw.log`, `dlopen.log`, `openal.log` and `jit.log`
  writers through the same gate in `src/tessel_diag.h` (first 512 bytes read
  once per PRX; changes apply on next launch). Legacy log files and
  `jvm_stderr.log` use mode 0644; `jvm_stderr.log` is appended by the JVM
  runner on each launch, and `jvm-native.log` remains opt-in via
  `/data/tessel/jvm_native_debug`. `src/orbis_crashlog.c` is unbuilt legacy
  source and is not linked, so `crashlog_enable`/`crash.log` are inactive. The
  affected PRXs were rebuilt/relinked and are bundled in `assets/` for the
  1.09 release (historical). Round 3 extends the shared parser to full launcher
  parity (see above).
- `wsi_orbis_scanout_present` calls `sceGnmSubmitDone()` once per frame by
  default (after the GPU-idle wait) because Sony's driver expects it from a
  GPU-using app; without it, closing from the PS menu can end in CE-34878-0.
  `ORBIS_SUBMIT_DONE=0` is a debug-only opt-out.
- `SDL_StartTextInput` asks the focused Minecraft `EditBox` for its existing
  text via synthetic Ctrl+A/C and snapshots the resulting clipboard into the
  PS4 IME input buffer, so editing existing fields opens prefilled and
  backspace works; the selected old text is replaced on confirm.
- `orbis_draw_software_cursor` rasterises a smooth signed-distance arrow (white
  fill, dark outline, soft drop shadow) into the CPU-mapped linear
  scan-out/swapchain image during present and flushes the cursor's bounding box
  with `clflush` + `sfence`. The arrow scales with `height / 1080` so 720p
  scan-out keeps the same on-screen cursor size as 1080p. The GL fallback in
  `sdl3_shim.c` draws the same vector shape as 1px spans regenerated for the
  current window height scale. The scan-out memory is cached ONION
  memory; any CPU-painted overlay must flush its touched cache lines before flip
  or the display shows stale rows/stripes.
- RADV Orbis DCB submissions in `ac_orbis_drm.c` are split at packet boundaries
  into multiple 256-byte-aligned entries submitted in one
  `sceGnmSubmitCommandBuffers` call (Sony `0x3ffffc` byte limit; 32 MiB × 4
  staging slots, 128 MiB private slice). Keep those patches in sync when
  relinking `libvulkan`.
## JDK / JNA / libffi notes

- The Orbis JDK 25 runtime is at `/data/tessel/jre/25/`. `src/jvm_runner.cpp` loads
  `lib/server/libjvm.prx` and calls the repo's PRX contract hook exports.
- To keep LWJGL's platform detection working, the launcher passes
  `-Dos.name=FreeBSD`. The Orbis JDK's `jdk.net.ExtendedSocketOptions` checks for
  `"Orbis"`, so online/multiplayer/LAN discovery needs the minimal
  `jdk.net.BsdSocketOptions` patch class under `/data/tessel/jdkpatch` and
  `--patch-module=jdk.net=/data/tessel/jdkpatch` in `/data/tessel/jvm_extra.txt`
  (and eventually in the launcher package).
- Server SRV records need the Java DNS JNDI provider (`com.sun.jndi.dns`). The
  PS4 has no readable `/etc/resolv.conf`, so the launcher queries the console's
  configured DNS servers with `sceNetCtlGetInfo` and writes
  `/data/tessel/dns.conf` before JVM startup. The owned
  `java/sun/net/dns/ResolverConfigurationImpl.java` patch in
  `/data/tessel/jdkpatch/base` is loaded with
  `--patch-module=java.base=/data/tessel/jdkpatch/base` and makes the JDK DNS
  provider read that file (falling back to `/etc/resolv.conf`). Both
  patch-module lines are ensured by `runtime_sync_bundle()`. Pre-1.6 launches
  additionally use `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop`
  so `java/sun/font/PlatformFontInfo.java` supplies the missing
  `PlatformFontInfo` hook returning the bundled `sun.font.OrbisFontManager` for
  Java2D font drawing (confirmed launches do not load it). LAN multicast
  discovery uses the OpenJDK-derived GPLv2+CE `java/java/net/MulticastSocket.java`
  patch (modified from OpenJDK 25 `java.net.MulticastSocket`) in the same
  `/data/tessel/jdkpatch/base` directory
  (`jdkpatch/base/java/net/MulticastSocket.class`, SHA-256
  `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`);
  it resolves a concrete IPv4-capable interface before delegating join/leave
  to avoid Orbis `ENOPROTOOPT` in `sun.nio.ch.Net.getInterface4` /
  `IP_MULTICAST_IF`, and adds no launch flag. No account, session or
  signature checks are patched.
- `liblwjgl` overrides `SharedLibraryUtil.getLibraryPath` with a handle/path
  registry and refcounted dlopen/dlclose because Orbis libc's
  `dl_iterate_phdr(NULL auxv)` faults.
- `libvulkan.so.1` loader behavior is RADV's ICD entry plus the shim; LWJGL's
  `VK.getInstanceProcAddr` and SDL's Vulkan bridge share the already-loaded
  module.

## Round 3 native changes (released in 1.10; hardware-confirmed on PS4)

- **TLS slot recycling**: `src/orbis_tls.c` looks up slots by Orbis kernel
  thread id, creates an Orbis pthread key whose destructor releases the slot,
  and stores a generation-tagged token (`(generation << 16) | (index + 1)`).
  A destructor only frees a slot whose generation matches, so a late cleanup
  from an exited thread cannot reclaim a slot reused by a newer thread. If the
  key cannot be created/set the slot still works for that thread's lifetime
  (just not recycled); if all 128 slots are busy it falls back to the shared
  fallback block. TLS offsets >= `TLS_BLOCK_SIZE` (16 KiB) clamp to 0.
- **musl `__libc` ABI check**: `src/orbis_contract.c` keeps
  `TESSEL_MUSL_LIBC_THREADS_MINUS_1_OFFSET = 0x0c` and also enables thread locks
  from an init-array constructor. `tests/musl_libc_abi.py` checks OpenOrbis
  `libc.a` for `__libc` size `0x70` and that `__lock`'s PC32 relocation targets
  `__libc + 0x0c` (it skips cleanly if the toolchain or `ar`/`nm`/`objdump` is
  unavailable; CI runners without the toolchain skip it).
- **Diagnostics parser parity**: `src/tessel_diag.h` now agrees with
  `src/diagnostics.cpp` for files within the 511-byte read window: recognized
  keys `verbose_logs` and `enabled` (case-sensitive), trimmed key/value, exact
  case-insensitive `1/on/true/yes`, last recognized line wins, and emulation of
  the launcher's `fgets(line, 256, f)` chunking for long lines. The launcher
  only writes `verbose_logs=0/1`; parser behavior is covered by
  `tests/native_diag_test.cpp` and `tests/diagnostics_test.cpp`.
- **OpenAL 3D/API fixes**: `src/openal_fake.c` pans mono spatialized sources
  left/right from listener-relative lateral position (center is unity;
  unpositioned/`AL_NONE`/relative and stereo buffers stay unpanned), applies
  cone attenuation from `AL_DIRECTION`/`AL_CONE_*`, supports per-source and
  global distance models including `AL_EXT_source_distance_model` and
  `AL_EXT_LINEAR_DISTANCE`, exposes listener/source scalar and 3-vector
  getters/setters and `alSpeedOfSound`, and validates enums/values with
  sticky-first `alGetError` handling. The host build
  (`clang -DOPENAL_HOST_TEST native/src/openal_fake.c -lm`) self-checks
  resampling, queue/processed/unqueue, deferred delete, attenuation, panning,
  listener rotation, stereo bypass, cone, HRTF, API getters and error state. The
  1.10 mixer also fixes `sceAudioOutOutput` success-return pacing (no periodic
  silent gaps/clicks), initializes fresh sources as `AL_INITIAL` so the first
  sound is not dropped, and implements `ALC_SOFT_HRTF` binaural rendering
  (ITD/ILD/head shadow/front-back cue) for Minecraft's Directional Audio option.
- **Rebuild requirement**: the round-3 rebuilt PRXs linked from `orbis_tls.c`,
  `orbis_contract.c`, `tessel_diag.h` and `openal_fake.c` (SDL3, Vulkan, GL,
  GLFW, modern/legacy LWJGL core, OpenAL, tinyfd, freetype, shaderc,
  spirv-cross, JNA, opengl/stb modern shims) are staged in `assets/` and
  bundled in the 1.10 release. `liblwjgl_vma.so` and the legacy
  opengl/stb shims were left at their prior binaries (no changed source is
  compiled into them); 26.4.1/1.16.5 play paths use the rebuilt core PRXs.
  Hardware-confirmed on PS4 (diagnostics parity, thread-heavy
  crashes/recycling, audio panning/cone/3D/HRTF).

## Round 4 (released in 1.11, hardware-confirmed, no native PRX changes)

Round 4 adds no changes under `native/src` and requires no rebuilt or relinked
PRXs. The existing 1.10 staged PRX set remains applicable for the 1.11 release
(launcher-side changes only: crash report viewer, world manager/backups,
resource pack manager, profile play stats/settings backup, optional Fabric API
installer and the version compatibility sweep). The 1.11 release is
hardware-confirmed on PS4. There are no new native PRX hashes for Round 4.

## Round 5 (released in 1.12, hardware-confirmed)

Round 5 adds guarded API surface in `native/src/glfw_shim.c` and
`native/src/tinyfd_shim.c` plus the owned JVMTI-free 3.1.6
`native/src/lwjgl316_threadlocal.c` replacement (see source table and
GLFW sets above), and stages 17 new PRXs in `assets/` for the five GLFW
families. PS4 testing of 1.13.2 found the stock 3.1.6
`ThreadLocalUtil` dereferenced a NULL JVMTI env (SIGSEGV during GL capability
setup); `liblwjgl316.so` was rebuilt with the replacement. PS4 testing also
found audio distortion when FPS drops on all versions: `native/src/openal_fake.c`
now raises the mixer thread to `ORBIS_KERNEL_PRIO_FIFO_HIGHEST`, and the shared
`assets/libopenal.so` was rebuilt from the same Orbis recipe; this fix is
hardware-confirmed on PS4 in the 1.12 release. The
existing 1.10/1.11 PRXs (`libSDL3.so`, `libvulkan.so.1`, modern LWJGL set,
`libGL.so.1`, `libjnidispatch.so`, `libshaderc.so`, `libspirv-cross.so`,
`libfreetype.so`, `liblwjgl_vma.so`, legacy 3.2.2 set, `libglfw322.so`,
`liblwjgl_tinyfd322.so`, etc.) are unchanged byte-for-byte; their hashes remain
as recorded in `HANDOFF.md`. The rebuilt `libopenal.so` is the only shared
1.10/1.11 PRX changed in Round 5; no native changes touch `libSDL3.so`,
Vulkan/Mesa, GL, JNA, TLS/contract or diagnostics code.

Staged Round 5 assets (flat in `assets/`, hashes verified from the current
worktree; **hardware-confirmed in the 1.12 release**):

| Asset | SHA-256 | Used by |
| --- | --- | --- |
| `libopenal.so` | `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877` | rebuilt shared mixer (all sets) |
| `liblwjgl316.so` | `a251dba53283121232386d6cfd465d4b7e9f96d6fb8c3ac43bbf03fb4149efed` | 3.1.6 core |
| `liblwjgl_opengl316.so` | `73eb3f7e53842875c00bf687c19d64a09ca085bf926d64386873a160efc4f7b8` | 3.1.6 opengl |
| `liblwjgl_stb316.so` | `817db9a6316a8a3c30c6e142dbea30766e756c497de39bd63168b558b38ce002` | 3.1.6 stb |
| `liblwjgl321.so` | `830e90b489695fcdc5dc34c153859dcbc0a20dc00a429a70aa0c4c172e65824f` | 3.2.1 core |
| `liblwjgl_opengl321.so` | `d565d6e8c8e6d21aa626d35e1eb487dd7e4861e4f6c91f86ebe69c243775ca45` | 3.2.1 opengl |
| `liblwjgl_stb321.so` | `255f79a2406770dfdce78a134291a0d0f2380b65a7d20113e3992c8f5f154474` | 3.2.1 stb |
| `liblwjgl331.so` | `702509d23060a891c20bab2cdde85641f5b31a5b4b3e3dbaf280b2ca86b1f98d` | 3.3.1 core |
| `liblwjgl_opengl331.so` | `aa53efe3c8594047a33348aaaa90264d542296a610de6439943e4ee751574978` | 3.3.1 opengl |
| `liblwjgl_stb331.so` | `40a4dacdbc8236987fdda7495eba3f1a35ee083796cb22dea678575f4ae6d227` | 3.3.1 stb |
| `liblwjgl332.so` | `135142d7e7fcabfa8edc2778fb7c6afb167b3f99c7efc7bb3656529992d1ed53` | 3.3.2 core |
| `liblwjgl_opengl332.so` | `4029ffccbdd6b51635e96d12d864a6a9413ecc9c99ed200d1ac9f0477beac2d4` | 3.3.2 opengl |
| `liblwjgl_stb332.so` | `438d69de78b02a63b62d8201cdcd81d159024465354396df112f9fc75225b314` | 3.3.2 stb |
| `liblwjgl333.so` | `6d4bbe74f2810fc16b723c6e064b22b160240875e993d463ecbdb0062d9f55ea` | 3.3.3 core |
| `liblwjgl_opengl333.so` | `85484fb07f6b87ba424d4ffe91b42e10929d7fb1d5df690cca836d6a23ae58f2` | 3.3.3 opengl |
| `liblwjgl_stb333.so` | `d5423fcfb86d4bb25dbb05f3fab7ddcb209fef8da49df123e45b32f2cd860fb1` | 3.3.3 stb |
| `libglfw340.so` | `f8d09f667cd13086a64953dbc7bb4d25d52d86a124de7b2e582f298835c14601` | 3.3.1/3.3.2/3.3.3 `libglfw.so` (Round 5; replaced in 1.13 by `6ec3ae...`) |
| `liblwjgl_tinyfd33.so` | `00e53a5fc99c93f260d13c1cdb65342eed0a9ac8c9d5a94c4580ce7fc2d716e2` | 3.3.1/3.3.2/3.3.3 and 3.4.1 `liblwjgl_tinyfd.so` |
| `liblwjgl341.so` | `327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26` | Round 7 / 1.14 release: 3.4.1 core (26.1/26.2) |
| `liblwjgl_opengl341.so` | `5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e` | Round 7 / 1.14 release: 3.4.1 opengl |
| `liblwjgl_stb341.so` | `a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa` | Round 7 / 1.14 release: 3.4.1 stb |
| `libglfw341.so` | `1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd` | Round 7 / 1.14 release: 3.4.1 `libglfw.so` (IME/preedit + GLFWVulkan) |
| `libopenal341.so` | `da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425` | Round 7 / 1.14 release: 3.4.1 `libopenal.so` (LWJGL 3.4.1 ALC/AL entry points) |

`create-gp4` does not auto-create directories under `assets/`; keep all staged
PRXs flat. The 1.12 package version stamp makes `natives_sync` copy the modern
and legacy sets into their existing directories and populate the GLFW
directories when those staged assets are present; on a same-version reinstall
the small shared PRXs are content-verified so the rebuilt `libopenal.so` is
updated everywhere without bumping the package version. The GLFW families,
high-priority mixer PRX, What's new, profile colors, and world hash/safety
backup behavior are hardware-confirmed on PS4 in the 1.12 release.

## Round 6 (released in 1.13, hardware-confirmed)

Round 6, merged into `main` and released as **v1.13** (hardware-confirmed on
PS4), changes `native/src/sdl3_shim.c` and `native/src/glfw_shim.c`, and
rebuilds `assets/libSDL3.so`, `assets/libglfw322.so` and
`assets/libglfw340.so` for the menu text-field click/Touchpad IME trigger. The
GLFW shims implement shape-aware standard cursor tokens and open the PS4 IME
directly when a Cross click lands on an I-beam-hovered EditBox (modern GLFW
clients such as `26.1-snapshot-7`); the SDL3 shim keeps the Ctrl+A/C click
probe and Touchpad fallback. SHA-256 hashes: `libSDL3.so` =
`d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`,
`libglfw322.so` =
`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`,
`libglfw340.so` =
`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`; built
with the Orbis recipes above and staged flat. All other 1.12 staged PRX
set/assets and hashes above (including the rebuilt shared `libopenal.so`, the
other GLFW/TinyFD PRXs and all existing 1.10/1.11 assets) are reused
byte-identical. All native sets (modern, legacy 3.2.2 and optional GLFW sets)
are content-verified by size/SHA-1 on same-version sync after the retest fix,
so reinstalling the updated 1.13 package refreshes stale copies such as
`libSDL3.so` and `libglfw322.so`/`libglfw340.so` (including
`/data/tessel/natives-lwjgl/3.2.2/libglfw.so`); direct PRX FTP upload remains
possible for hotfixes. The 1.13 release package SHA-256 is
`7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`.
Launcher-side `src/natives_sync.cpp` now maps the existing staged
`assets/libfreetype.so` into `/data/tessel/natives-lwjgl/3.3.2/` as well
(previously only 3.3.3 had it), fixing missing freetype for LWJGL 3.3.2
snapshots (`24w03a`..`24w14potato`). It uses the existing 1.12 `libfreetype.so`
(SHA-256 `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061`,
unchanged) as a content-verified shared PRX; no freetype rebuild is needed.
Round 8 stages `assets/liblwjgl2.so` and
`assets/tessel-lwjgl2-compat.jar` for the 1.15 package; all prior
staged PRXs/assets remain unchanged.

`26.1`/`26.2` feasibility summary (Round 6 Area 1 audit, historical): both
require LWJGL `3.4.1` with GLFW, including mandatory GLFW 3.4.1 IME/preedit ABI
and `GLFWVulkan` wrappers not implemented in the 1.13 `glfw_shim.c`/staged
PRXs, plus `26.1` FFM/unsafe risk. Round 6 therefore left them unsupported;
Round 7 below implements the guarded 3.4.1 shim/set and both were
hardware-confirmed on PS4 in the 1.14 release.
`26.3` snapshots adding `lwjgl-tinyfd`/`lwjgl-spng` have no staged modules and
remain a known native-set gap (do not claim them as confirmed). Round 6
hardware confirmation is complete (released as v1.13).

## Round 13 (1.20, released)

Round 13 relinks **only `assets/libspirv-cross.so`** (old
`390d2321ca5eceeb28a0bf96fa7920c0fd7f70deb544656b33bb3bc2b73c3329` -> new
`db49242f8736af1f4860a6c5c2b172b7bf3b051dfdaa2d0b562bdba3150541a6`); the
five Round 12 staged PRXs below and all native-set mappings are reused
unchanged. The old asset linked musl's `fs:0`/DTV `__tls_get_addr` instead of
`orbis_tls.c`; 26.4.1 OpenGL called `spvc_context_create_compiler` during
`preloadUiShader` and crashed (SIGSEGV, `hs_err_123.log`) before the game
window finished. The new PRX links clean SPIRV-Cross
`vulkan-sdk-1.4.370.0` (C API object + glsl/hlsl/msl/cpp/reflect/core/util
archives) with `native/src/orbis_tls.c`, current `orbis_contract.c`,
orbis-compat `crtlib.o`/`orbis_cxa_guard.o`/`orbis_mmap.o`/`orbis_log.o`,
`native/patch_tls_relocs.py` (patched 1 DTPMOD64 relocation) and
`create-fself --lib`; exports all 168 required `spvc_*` symbols, imports only
`libkernel.so`, and has no debug instrumentation. Final 1.20 released package
`IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256
`2af22cfdab6bc42aad4e1a0f6ad3a3f01ead9c76bbbfc35ffa6ad42a582b27dd` (uploaded to
`/data/pkg/` with matching FTP readback; exact tested copy
`.work/v1.20_test_shaders_more.pkg` attached to the GitHub release). Launcher-side changes: expanded pinned
Fabric API + Sodium + Iris versions (new shader versions stay Experimental),
opt-in per-profile `26.4.1` OpenGL backend on the existing Modern SDL
set/EGL-zink GL shim (`--graphicsBackend opengl` +
`preferredGraphicsBackend:"opengl"`, default Vulkan unchanged), explicit
1024 MB RAM-raise confirmation offer, and benign handling of Iris Open Shader
Pack Folder `xdg-open` errors on clean exit. Shader rendering was
hardware-tested on 26.1, 1.20.1, 1.21.1 and 26.4.1 (OpenGL opt-in); all other
shader versions remain Experimental and untested. `26.2`, `26.3` and other
`26.4.x` remain Vulkan-only for shaders.

## Round 12 (1.20, optional USB mouse/keyboard)

Round 12 adds optional USB keyboard/mouse input (`Settings -> Controls ->
Mouse and keyboard`, default Off; mouse sensitivity Low/Normal/High) merged
with the existing pad state per source. `libSDL3.so` reads the public PS4
`libSceKeyboard`/`libSceMouse` sysmodules lazily only when enabled and injects
SDL key/mouse/wheel/text events; `libglfw322.so`/`libglfw340.so`/
`libglfw341.so` skip pad-style char synthesis for USB-sourced keys so text is
delivered once through `SDL_EVENT_TEXT_INPUT`. The software cursor now scales
with the scan-out height (`height / 1080`) so 720p looks the same size as
1080p (`wsi_orbis.c` in the external Mesa tree plus the SDL3 GL fallback);
`libvulkan.so.1` was relinked from the current patched Mesa tree. LWJGL2
consumes the same SDL events without a PRX change. All other PRXs are
unchanged. Rebuilt staged assets for package version 1.20 are the five
PRXs below; the earlier Round 12 test build `IV0000-TESS00001_00-TESSEL0000000000.pkg` SHA-256
`5a0cbc7b6c1dec1ee868bd45da3bd083f0f5b08b5eb98c3de4c418b04072071c`
(uploaded to `/data/pkg/` with matching FTP readback; copy
`.work/v1.20_test.pkg`); final released package hash is in Round 13 above.
The initial 1.20 test build had `libSDL3.so`
`dafe679bd8af82b1683af1072c52d799a37b4fc054c3ab722a3f38d1b1ec2c82` before the
720p cursor scaling fix.

- `assets/libSDL3.so`: `d91d54b480ead5b42ccc5695861e269c97259845ffbbe172ed3a5414165dcd5e`
  -> `2ca9e8457f098da3f1b0e5794385f4fb501f53fda6e7c9079e8f086bf4860be8`.
- `assets/libvulkan.so.1`: `3400c9445d874dcf4102c9e55b23c8fb5d9f98e8fa10d9e6819b78f977626682`
  -> `8c82201059b9a978e78f52b5ba2eda852579eb7d1e9665609a8b745c2ded3168`.
- `assets/libglfw322.so`: `961fd71228a746287768029e7af0a2ed37cfc575bb0d223f938f266deaee7bd7`
  -> `041a385843fb630b1f4117f9474cc8497cd45057a76c4f67a63c7770e826ef1c`.
- `assets/libglfw340.so`: `3be9f29ae26793fec91c08dc8e4ad63ef775257adbb31bef6d2887248ce3019a`
  -> `088e6306eac88b68ddf6cd5a77d7be02f119f24a3140578c0f295dc4741d9e6f`.
- `assets/libglfw341.so`: `442b8d5240971c5805310bcb1a08a26c807b9c21f0fabee9574c61c3174c1368`
  -> `3b2a310d317379973364de52e2e9567f8a4c610a5335244a9d7fa8ffdcb1ab9f`.

## Round 11 (1.19 test package, pending PS4 confirmation)

Round 11 adds `26.3-snapshot-1`..`3` on the existing GLFW 3.4.1/GLFWVulkan set and pre-1.6 `1.0`–`1.5.2` via owned `LegacyLaunch` + `map_to_resources` profile copies. Hardware-confirmed on PS4: `26.3-snapshot-1`..`3` and pre-1.6 `1.0`, `1.1`, `1.2.5`, `1.3.2`, `1.4.7`, `1.5.2`; other pre-1.6 releases remain Experimental. No native PRX or native-set mapping changed; `assets/tessel-lwjgl2-compat.jar` was rebuilt only to add `LegacyLaunch`/`LegacyLaunch$Stub`/`LegacyLaunch$TesselCanvas` (existing 8 classes byte-identical, new SHA-256 `b7689893f98da1e5d4bed36cd70efb7ffd7bd26eab68741e67da6f864c0a1466`). Staged assets were reused for the **1.19** test package:
- `assets/libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (unchanged release build).
- Test package (unreleased): `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.19. Local confirmed-list candidate SHA-256 `463544d0d405ce9681e0b667ed80aee42d35f95e77656aadedac8bf3307246a5` at `.work/v1.19_confirmed_local.pkg` (**not uploaded yet**, pending user approval); the previously uploaded console test package was `9ae34fd7837671d9325b248c3954c83fc7943ca41c705e47b90c3d1a528cc489` (`.work/v1.19_test.pkg`; FTP readback matched). Changes from the earlier 1.19 test package are `assets/tessel-lwjgl2-compat.jar`/notices (pre-1.6 `TesselCanvas`), the launcher `eboot.bin` Scene2D frame-buffer state fix (`src/scene2d_ext.h`/`scene2d_dtor.cpp`) and confirmed-version list update, and the runtime bundle adding only `jdkpatch/desktop/sun/font/PlatformFontInfo.class` plus the pre-1.6-only `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop` flag (the patch preloads the JRE `libfreetype.so` before `OrbisFontManager`); `main` still holds released v1.18.

## Issue #5 / 1.18 (release, hardware-confirmed)

This release fixes issue #5 (Modrinth environment parsing for Sodium + Iris pinned installs, including keeping an existing Fabric API jar installed from the profile page) and applies the deferred launcher/notices/diagnostics/doc updates; no native PRX or staged asset changed. Staged 1.16 assets were reused for the 1.18 package:
- `assets/libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (unchanged release build).
- Release package: `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.18, SHA-256 `24d01b2d73d623c41740e1b46263740aaa4709eb4112e318c419814caef9b2c4` (uploaded to `/data/pkg/`; FTP readback matched; exact copy `.work/v1.18_release_new.pkg`); released as **v1.18**; see HANDOFF.md for details.

## Round 10 (1.17 release, hardware-confirmed)

Round 10 is a launcher theme, brand-icon, QR-code and bug-report change (single palette in `src/tessel_theme.h`); no native PRXs or staged assets changed. Staged 1.16 assets were reused for the 1.17 package:
- `assets/libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (unchanged release build).
- Release package: `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.17, SHA-256 `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543` (uploaded to `/data/pkg/`; FTP readback matched; exact copy `.work/v1.17_release_new.pkg`); released as **v1.17**; see HANDOFF.md for details.

## Round 9 (1.16 release, hardware-confirmed)

Round 9 adds profile-folder permissions, the Modrinth browser, optional Sodium + Iris install for supported OpenGL Fabric versions, D-pad Left = Shift quick-move/sneak, an opt-in IME chat-suggestion mode, and a rebuilt SDL3 shim with the Orbis musl large-realloc fix, Mesa NIR fixes and the GFX6/7 SMEM constant-load clamp. Staged assets/hashes are reused for the 1.16 release except the rebuilt SDL3 shim:
- `assets/libSDL3.so` old confirmed SHA-256 `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`
- `assets/libSDL3.so` keyboard-only Round 9 SHA-256 `2195e642868b13840d6506ffa494bee8ff4f7cd6612a7438deb15d0987a1be5f` (`native/src/sdl3_shim.c`: opt-in `ime_chat_confirm=1` keeps chat IME confirm open for suggestions, R3=Tab / D-pad Up-Down / R2=Enter; default off path unchanged; rebuild via `.work/link_sdl.sh`). Backup `.work/round9_libSDL3_keyboard.so`.
- `assets/libSDL3.so` previous Round 9 diagnostic test build SHA-256 `b3ef285b9faa47710ec6e084edebe50c64c8cd88582559b8a294ae5f439c1b16` (keyboard opt-in plus external Mesa `nir_serialize.c` phi-serialization repair only; backup `.work/round9_libSDL3_serializer_69e279.so`).
- `assets/libSDL3.so` previous Round 9 test-package SHA-256 `f0409ea41efe99946748d55922dc6ca0bdb23e2985bc4e97acf1d7a46be84f92` (keyboard opt-in + upstream Mesa NIR memory-corruption fixes + `nir_serialize.c` phi-serialization repair; patches `.work/opencode/r9_mesa_upstream_fixes.patch` and `.work/opencode/r9_mesa_nir_serialize_repair.patch`, relinked via `.work/link_sdl.sh`).
- `assets/libSDL3.so` shader-fix release-candidate SHA-256 `c9920a9d90f661d1dbf86767bbc3a9bc5d3cbe5c84bdf160a8786ccfb8c161dc` (`native/src/realloc_safe.c` safe large-chunk `realloc` + Mesa NIR fixes + serializer repair; backup `.work/round9_libSDL3_reallocfix.so`; package `.work/round9_1.16_reallocfix.pkg` SHA-256 `ec1c7d72f0d537a6ee787cfdffdbf9ef5aa89280123a9a46a0058b4c1bf8c08a`). User-confirmed on PS4: ComplementaryReimagined renders in-world and Options → Video Settings stays responsive.
- `assets/libSDL3.so` D-pad test-package SHA-256 `9ab973474c312f2f448d20717e084bcba5123f594085f9618a2f25ee7c66a614` (safe `realloc` + Mesa NIR fixes + D-pad Left = Shift quick-move in menus/inventory/chests and Circle or D-pad Left = Shift sneak in gameplay; backup `.work/round9_libSDL3_dpadshift.so`; package `.work/round9_1.16_dpadshift.pkg` SHA-256 `2882dad728a2d937eea66a5950dd7109a8c389a77f0420eb208f9ccf6a0650f0`).
- `assets/libSDL3.so` GFX6/7 SMEM-fix diagnostic verification build SHA-256 `42c5ad2330f03f4676bdc145ddaea50c7853d2f91ee4b1fd609b1dfabe4fd3e8` (package `.work/round9_1.16_fix_diag7b.pkg` SHA-256 `357378e151357bd83ecfa5151d8a509e5ea6a6de5c7ce542c372350f09d2ec1b`). User-confirmed on PS4: fixes the BSL/ComplementaryReimagined transparent/white rendering and CE-36329-3; temporary diagnostics removed for release.
- `assets/libSDL3.so` current Round 9 test-package clean release SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (safe `realloc` + Mesa NIR fixes + serializer repair + GFX6/7 `load_constant` OOB clamp in external `ac_nir_lower_mem_access_bit_sizes.c`; built from clean release Mesa archives with no diagnostic instrumentation; backup `.work/round9_libSDL3_smemfix.so`). User-confirmed on PS4 with the installed release package for BSL/ComplementaryReimagined rendering and normal Sodium + Iris play; shader rendering hardware-confirmed on 26.1 only.
No other confirmed native PRX changes. Release package: `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.16, SHA-256 `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce` (uploaded to `/data/pkg/`; FTP readback matched; exact copy `.work/v1.16_release_new.pkg`); released as v1.16. See HANDOFF.md for details.

## Round 8 (1.15 release, hardware-confirmed)

Round 8 implements Stage 1: numeric Minecraft `1.6.4`–`1.12.2` releases using
LWJGL `2.9.x`. `1.6.4`, `1.7.10` and `1.12.2` are hardware-confirmed on PS4
and added to `MC_CONFIRMED_VERSIONS`; other numeric releases in the range
remain **Experimental**. Existing confirmed PRXs/assets are unchanged;
`1.6.1`/`1.6.2`, alpha/beta and weekly snapshots/pre-releases stay **Not
supported yet**; pre-1.6 releases `1.0`–`1.5.2` use the owned `LegacyLaunch` +
`map_to_resources` support added later (selected releases confirmed in 1.19;
the rest remain Experimental). The crash report page gained a QR
code (replaced in 1.17 by the centered Report a bug QR overlay for the
prefilled GitHub issue URL).

- **New additive optional native set:** `/data/tessel/natives-lwjgl/2.9.x/`
  (probe assets `liblwjgl2.so`, `tessel-lwjgl2-compat.jar` in `assets/`).
  `src/natives_sync.cpp` maps `liblwjgl2.so` → `liblwjgl64.so` and
  `liblwjgl.so`, `tessel-lwjgl2-compat.jar` → `tessel-lwjgl2-compat.jar`, and
  reuses shared `libopenal.so`/`libjnidispatch.so`. Staged hashes:
  `liblwjgl2.so` =
  `0f40a33e202eceaba2f638b5f96c91e8e7819bea2446270a4929fa11bc0bf20d`,
  `tessel-lwjgl2-compat.jar` =
  `b7689893f98da1e5d4bed36cd70efb7ffd7bd26eab68741e67da6f864c0a1466`
  (rebuilt with `LegacyLaunch` for pre-1.6; existing classes byte-identical).
- **Owned Java platform layer (`java/`):** `org/lwjgl/opengl/TesselBridge.java`
  native declarations; `LinuxDisplay.java`/`LinuxContextImplementation.java`/
  `TesselPeerInfo.java` implement `DisplayImplementation`/`ContextImplementation`/
  `PeerInfo` over the bridge; `org/lwjgl/LinuxSysImplementation.java` (JNI 19,
  64-bit pointer); `org/tessel/compat/TesselToolkit.java`,
  `TesselClipboard.java`, `TesselGraphicsEnvironment.java` provide Orbis AWT
  clipboard/graphics providers (`-Djava.awt.headless=false`,
  `-Dorbis.awt.toolkit=...`, `-Dorbis.awt.graphicsenv=...`). Clipboard text
  syncs through SDL3 to support the menu IME prefill flow, with in-memory
  fallback.
- **Bridge PRX build:** external LWJGL source tag `lwjgl2.9.3` at
  `~/ps4/src/lwjgl2` (not vendored) patched generator emitted 157 GL C files,
  3 AL C files plus common/AL/ALC/EFX/tools/BufferUtils/GLContext support
  objects (including `CallbackUtil`, `NVPresentVideoUtil`, `NVVideoCaptureUtil`),
  linked with `native/src/lwjgl2_shim.c`/`lwjgl2_al.c`, current
  `orbis_contract.c`/`orbis_tls.c`/orbis-compat `crtlib.o`, TLS reloc patch and
  `create-fself` into `assets/liblwjgl2.so` (1 DTPMOD64 reloc patched). No
  official LWJGL jars are bundled; Minecraft downloads them from Mojang.
  Attribution is in `THIRD_PARTY_NOTICES.md`.
- **Launch behavior:** version JSON `mainClass`/`minecraftArguments` parsed and
  expanded (online `${auth_session}` = `token:<accessToken>:<uuid>`, offline
  `"0"`, `${user_properties}` `"{}"`, `${user_type}` `legacy`, `${version_type}`
  offline/release; unknown placeholders rejected). Official Mojang LWJGL 2
  jars are sealed (`Sealed: true`), so the launcher strips the seal into an
  unsealed derived classpath copy under `/data/tessel/tmp/lwjgl2-unsealed/`
  while leaving the official jars byte-identical and SHA-1 verified; this
  allows the compat jar to add classes in `org.lwjgl`/`org.lwjgl.opengl`.
  LWJGL2 JVM options prepend
  `<natives_dir>/tessel-lwjgl2-compat.jar` to the classpath, add
  `--add-opens=java.base/java.nio=ALL-UNNAMED`, preserve 768M default heap,
  `-Dos.name=FreeBSD`, native path props and add AWT provider properties;
  `--width 1920 --height 1080` appended if missing. `mc_options_apply_perf`
  selects OpenGL preference for LWJGL 2.
- **Virtual assets:** 1.6.4's `legacy` asset index has `"virtual": true`. Install
  parses it, copies index objects into
  `<root>/assets/virtual/legacy/<key>` with safe-key validation and atomic
  temp+rename, verifies the materialized tree by SHA-1/size, and launch passes
  that directory as `--assetsDir`/`${game_assets}` after existence check.
  1.7.10/1.12.2 use the regular `/data/tessel/assets` tree.
- **Known caveats:** JNA 4.4 expects native version `5.1.0` while the shared
  `libjnidispatch.so` reports `7.0.4`; Minecraft 1.12.2 catches the `Native`
  init error (OSHI CPU logging only) so it is a logged warning. PS4 checks of
  1.6.4, 1.7.10 and 1.12.2 passed; those three IDs are hardware-confirmed and
  the rest of the numeric range remains Experimental.
  LWJGL 2 `extal_UnloadLibrary()` now leaves the OpenAL PRX resident because
  unloading it while its audio mixer thread is running caused CE-34878-0 on
  shutdown; the launcher relaunch replaces the process.
- **Host checks:** `make test` includes new `tests/lwjgl2_compat_test.py`,
  expanded `mc_version_test`, `version_sweep_test`, `mc_launch_test`
  (including sealed-jar derived-copy coverage), `natives_sync_test` and
  `install_marker_test` virtual-asset coverage;
  `make check-version` checks `Makefile VERSION = 1.15`. The built/uploaded
  release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg` at 1.15 with
  SHA-256
  `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11`
  (FTP readback matched on `/data/pkg/`; exact copy at
  `.work/v1.15_release_new.pkg`); hardware-confirmed on PS4 for 1.6.4, 1.7.10
  and 1.12.2.

## Round 7 (1.14 release, hardware-confirmed)

Round 7 adds the guarded GLFW 3.4.1 shim/GLFWVulkan wrappers and a new optional
LWJGL 3.4.1 native set for Minecraft `26.1` (OpenGL) and `26.2` (Vulkan), both
hardware-confirmed on PS4 and added to `MC_CONFIRMED_VERSIONS` in the 1.14
release. Other `3.4.1`-family entries remain Experimental.
`26.3-snapshot-1`..3 are hardware-confirmed on the same GLFW 3.4.1/GLFWVulkan set
(`26.3-snapshot-4+` use Modern SDL).

- **`native/src/glfw_shim.c`**: `TESSEL_GLFW_341` implies
  `TESSEL_GLFW_EXTENDED` and reports version 3.4.1. Adds the seven LWJGL 3.4.1
  IME/preedit symbols/constants (`GLFW_IME = 0x33007`,
  `GLFW_MANAGE_PREEDIT_CANDIDATE = 0x50004`), per-window IME state and preedit
  rectangle storage. Real GLFWVulkan wrappers run behind the same guard and
  reuse the existing SDL3 Vulkan/headless-WSI bridge (no change to the
  confirmed SDL3/26.4.1 path). `libglfw322.so`/`libglfw340.so` behavior is
  unchanged.
- **New staged PRXs** (flat in `assets/`): `liblwjgl341.so`
  (`327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26`),
  `liblwjgl_opengl341.so`
  (`5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e`),
  `liblwjgl_stb341.so`
  (`a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa`) built
  from LWJGL tag 3.4.1 in `.work/lwjgl341/`, and `libglfw341.so`
  (`1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd`) built
  from `glfw_shim.c` with `-DTESSEL_GLFW_341`. `libopenal341.so`
  (`da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`) is built
  from the updated `openal_fake.c` with the LWJGL 3.4.1 ALC event/reopen and
  optional AL extension entry points plus `ALC_SOFT_system_events` advertised
  (needed for LWJGL to populate those pointers). It addresses the first 26.1
  PS4 launch crash in `SOFTSystemEvents.alcEventIsSupportedSOFT` and maps only
  to the 3.4.1 set's `libopenal.so`. Existing confirmed PRXs
  (`libSDL3.so`, `libvulkan.so.1`, shared `libopenal.so`, `liblwjgl.so`,
  `liblwjgl_vma.so`, `libshaderc.so`, `libspirv-cross.so`,
  GLFW 3.3.3/TinyFD/freetype/GL/JNA and all legacy sets) are reused
  byte-identical.
- **Launcher**: `MC_NATIVE_GLFW_341` maps the optional
  `/data/tessel/natives-lwjgl/3.4.1/` set (probes `liblwjgl341.so`,
  `liblwjgl_opengl341.so`, `liblwjgl_stb341.so`; maps the new PRXs plus
  existing tinyfd33/freetype/GL/JNA/Vulkan/VMA/shaderc/SPIRV-Cross and the
  3.4.1-only `libopenal341.so` as `libopenal.so`).
  26.2 is accepted by JSON `id` with `lwjgl-vulkan`; 26.3 snapshots and
  unidentified metadata stay refused. `mc_options_apply_perf` selects OpenGL
  for 26.1 and Vulkan for 26.2, and 26.2 launches add `--graphicsBackend
  vulkan` because 26.2's `OptionsForceDefaultGraphicsApiFix` resets
  `preferredGraphicsBackend` to `"default"` on launcher-created options files
  without a `version` field and DEFAULT tries OpenGL first. Java 25 launches
  add `--sun-misc-unsafe-memory-access=allow` (reserved in profile JVM args).
- **Tests**: `tests/native_glfw341_test.py` checks the guarded ABI/GLFWVulkan
  source wiring; plan/classification/native-sync/backend/notes/version-check
  host tests are extended, and the OpenAL host self-check covers the 3.4.1
  event/reopen entries. `make test` and `make check-version` pass at
  `Makefile VERSION = 1.14`. Hardware-confirmed on PS4 in the 1.14 release
  (26.1 OpenGL, 26.2 Vulkan; 26.4.1 regression passed).

Launcher-side platform note from Round 4: the world manager's free-space probe
lives in `src/disk_space.{cpp,h}` (not a native PRX). On PS4 it uses raw syscall
instructions (`fstatfs` 397, `getfsstat` 395, `statfs` 396 fallbacks) and parses
the documented 472-byte FreeBSD-9 statfs layout (`f_bsize` @16, `f_blocks` @32,
`f_bavail` @48, all 64-bit little-endian) because the OpenOrbis libc
statvfs/statfs wrappers do not translate the caller struct and `syscall()` is an
ENOSYS stub. Host builds use POSIX `statvfs`, and the pure parser is covered by
`tests/worlds_test.cpp`.

## File/stat ABI, temp and logging notes

- Launcher-side `src/fs_util.h` encodes the PS4 `struct stat` ABI facts: never
  read `st_size` (OpenOrbis layout reads `st_blocks`); measure regular files with
  seek/tell. `st_mode` carries 2-byte type/permission bits in offset 8 followed
  by 2-byte `st_nlink`, so mask with `tessel_stat_mode_bits()` (low 16 bits)
  before `S_ISREG`/mode checks.
- Atomic config/marker/stamp writes use `tessel_open_atomic_temp()`: unique
  `<final>.tmp.<pid>.<seq>` names, `O_CREAT|O_EXCL|O_NOFOLLOW`, pre-write
  `fchmod`, then caller `fsync`/`rename`/cleanup. Never reuse a fixed `.tmp`.
- Download partials use `.part` files with validated `Content-Range` resume;
  orphaned legacy `.tmp` and unique `.tmp.<pid>.<seq>` atomic temp files are
  swept from versions/assets/libraries on download/install start (`.part` files
  are kept; the sweep never reads PS4 `st_mtime`). `/data/tessel/tmp`,
  `tmp/jna`, `tmp/lwjgl` and `tmp/netty` are created/tightened to mode 0700.
- Legacy shim logging (including `lwjgl2.log`) is off unless
  `/data/tessel/diagnostics.cfg` enables `verbose_logs=1` via
  `src/tessel_diag.h`; launcher log writer uses `O_NOFOLLOW`+`fchmod` 0644.
  `jvm_native_debug` remains the explicit opt-in JVM trace file; `jvm_stderr.log` is always appended, and `crashlog_enable` is inactive (unbuilt `orbis_crashlog.c`).
- Host tests (`make test`) cover the shared diagnostics parser parity
  (`tests/native_diag_test.cpp`, `tests/diagnostics_test.cpp`), OpenAL host
  build including 3D panning/cone/API checks, installer fsync/marker/
  negative-cache/background SHA-1 verification fixtures, HTTP policy including
  Fabric allowlist, Fabric codec/profile parsing, optional Fabric API
  metadata/version/URL checks, per-profile RAM/JVM/rename/delete/tombstones,
  play stats and profile colors, settings backup allowlist/
  roundtrip/rollback (including `profile.color`), What's new notes/state and
  once-per-upgrade decisions, screenshots list/fit, resource pack
  listing/options toggle/backup, crash report redaction/load/marker, world
  `level.dat` parsing, v2 world backup hash manifests/`files.sha1`/restore
  verification, automatic safety backups before restore/delete, legacy v1
  warnings, PS4 statfs parser, background world manager progress/cancel/stop,
  real-metadata version compatibility sweep and GLFW native-plan
  classification/directories, Confirmed/Experimental/Not supported
  status labels and experimental warnings, background GitHub update
  checker/allowlist + README confirmed-list consistency, GLFW 3.3.2 freetype
  mapping, native-set sync/readiness, plan-aware OpenGL vs
  Vulkan options profile, auth refresh/backoff, relaunch decision table, async
  worker cancellation/generation, `fs_util.h` atomic temp/stat helpers,
  profile permissions, Modrinth codec/manifest/source and
  `tests/sodium_iris_test.cpp`/`tests/sodium_iris_source_test.py`,
  `tests/theme_contrast_test.cpp`, `tests/qr_code_test.cpp`,
  `tests/native_ime_trigger_test.py` (menu click/Touchpad IME trigger,
  D-pad Left = Shift and opt-in IME chat confirm source contracts),
  `tests/native_glfw341_test.py` (GLFW 3.4.1 IME/preedit/GLFWVulkan wiring),
  `tests/lwjgl2_compat_test.py` (LWJGL 2 compat sources/bridge contracts,
  optional official-jar compile probe), `tests/musl_libc_abi.py`
  (toolchain-gated) and `tests/version_check_test.py` +
  `tools/check_version.py` (CI parity).
