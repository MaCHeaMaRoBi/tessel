# tessel native PS4 stack

This directory holds the owned PS4/Orbis native shim sources that run alongside
the launcher and the official Minecraft Java client. The launcher package
(`eboot.bin`) is built by the root `Makefile`; the runtime PRXs are built/linked
on the host in `~/ps4/build-tessel` and deployed to `/data/tessel/natives/` on the
console as `.so` files (PRX containers).

Package builds from 1.05 onward expect the deployed PRXs to be staged under
`assets/` in the repo worktree (gitignored; flat names such as
`assets/libSDL3.so`, `assets/libvulkan.so.1`). `create-gp4` packs them and the
launcher's `natives_sync_bundle` copies them to `/data/tessel/natives/` on first
launch when the version stamp differs. New directories under `assets/` are not
auto-created by the OpenOrbis `create-gp4` CLI, so keep the staged PRX files flat
in `assets/`. For 1.09 (historical) the affected PRXs were rebuilt from the
fixed native sources and restaged here (SDL3, Vulkan, LWJGL modern + legacy set,
GL, OpenAL, and JNA). The round-3 native changes below required rebuilt/relinked
PRXs staged in `assets/` for the 1.10 release (PS4 hardware-confirmed). Round 4
makes no native PRX source changes; no PRX rebuild/relink or new asset hashes
are required for package version **1.11** (the host-tested Round 4 test
package; PS4 hardware confirmation pending), which reuses the staged 1.10
native set. No PRX binaries/assets are tracked in git.

## Source files

| File | Purpose |
| --- | --- |
| `src/sdl3_shim.c` | Real SDL3 core shim: window/display/EGL GL path, event queue, PS4 pad → SDL mouse/keyboard bridge, PS4 system IME keyboard dialog integration, clipboard, Vulkan loader bridge + `tessel_vk_cursor_state` hook |
| `src/sdl_stubs.c` | Generated link-only SDL3 stubs for the remaining LWJGL SDL symbol set (do not hand-edit; edit only if removing symbols implemented in `sdl3_shim.c`) |
| `src/vulkan_shim.c` | `libvulkan.so.1` loader entry point over Mesa RADV Orbis (`vk_icdGetInstanceProcAddr`): loader-style `vkEnumerateInstanceLayerProperties`, Mesa logging env, present/submit diagnostics |
| `src/lwjgl_glue.c` | POSIX dlopen/dlsym/dlclose over Orbis modules, LWJGL library-path override (handle/path registry), Orbis JDK PRX contract hooks |
| `src/glfw_shim.c` | GLFW 3.3 C ABI shim over the libSDL3 PRX, used by legacy LWJGL 3.2.2 clients (1.16.5-era) instead of modern SDL3 bindings; loaded as `libglfw.so` in the per-version legacy native directory |
| `src/tinyfd_shim.c` | Minimal TinyFileDialogs JNI stub for legacy LWJGL 3.2.2 clients |
| `src/dyncall_wx_orbis.c` | Orbis executable-memory allocator for legacy dyncall callbacks |
| `src/orbis_crashlog.c` | Opt-in diagnostic crash logger for the legacy native set (`/data/tessel/crashlog_enable`) |
| `src/openal_fake.c` | OpenAL 1.1 software mixer over 48 kHz stereo S16 `sceAudioOut`; round 3 adds mono spatial panning, cone attenuation, per-source/global distance models (`AL_EXT_source_distance_model`/`AL_EXT_LINEAR_DISTANCE`), scalar/vector getters, validated API error handling, audio-output pacing/fresh-source fixes and `ALC_SOFT_HRTF` binaural rendering |
| `src/jnidispatch.c` | Minimal JNA `jnidispatch` JNI entry points (JNA 7.0.4 ABI) |
| `src/ffi_orbis.c`, `src/ffi_stub.c` | libffi executable closure arena + link-time stubs |
| `src/gl_shim.c` | Minimal `libGL.so.1` proc-address shim forwarding to `SDL_GL_GetProcAddress`; exports `glXGetProcAddress`/`glXGetProcAddressARB` aliases for LWJGL 3.2.x |
| `src/orbis_contract.c` | Orbis JDK loader contract exports (`orbis_set_debug_log`, `orbis_configure_runtime_v2`, `orbis_run_initializers`); init-array constructor enables musl thread locks via named `__libc` `threads_minus_1` offset `0x0c` |
| `src/orbis_tls.c` | External 16 KiB per-thread TLS block for PRXs (loader supplies none); round 3 uses 128 slots recycled via an Orbis pthread key destructor + generation token, with offset bounds check |
| `src/tessel_diag.h` | Shared optional-log gate (`/data/tessel/diagnostics.cfg`); round 3 matches launcher parser semantics (`verbose_logs`/`enabled`, trimmed exact case-insensitive `1/on/true/yes`, last line wins, 255-byte `fgets` chunking within 511-byte read window); included by the SDL3, Vulkan, GL, GLFW, LWJGL glue, OpenAL, tinyfd and dyncall shims |
| `src/profiles/default_offline.json` | Local offline profile defaults |
| `patch_tls_relocs.py` | Patches `R_X86_64_DTPMOD64` relocations to `NONE` and rejects unsupported TLS relocations before `create-fself` (atomic rewrite) |

External host trees used by the build (not vendored here): OpenOrbis toolchain
`~/ps4/OpenOrbis/PS4Toolchain`, orbis-compat `~/ps4/src/orbis-compat`, Mesa PS4
`~/ps4/src/mesa-ps4` (`build-orbis/`), LWJGL source `~/ps4/src/lwjgl3`, and host
build directory `~/ps4/build-tessel`.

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

Compile `src/sdl3_shim.c` (and `src/sdl_stubs.c`, normally `-O0` to match the
existing object) with clang for the Orbis target and include dirs:

- `~/ps4/build-tessel/sdl/inc` (host SDL3 3.4.22 headers)
- `~/ps4/src/mesa-ps4/include` (EGL headers)
- `<repo>/orbis-compat/include` (orbis_log.h etc.)
- `-isystem $TC/include`

The link (see host `/tmp/opencode/link_sdl.sh`; recreate if missing) combines:

- `sdl/sdl3_shim.o.new`, `sdl/sdl_stubs.o`, `core/orbis_tls.o.new`,
  `core/orbis_contract.o`, `$ORBISCOMPAT/build/crt/crtlib.o`
- Mesa static archives: `libaddrlib.a`, `libamd_common.a`, `libEGL.a`,
  `libzink.a`, `libdri.a`, `libgallium-26.3.0-devel.a`, `libswdri.a`,
  `libzinkwinsys.a`, `libGLESv1_CM.a`, `libGLESv2.a`, `libglapi.a`,
  `libmesa_sse41.a`, `libz.a`, `liborbis-compat.a`
- `--whole-archive libvulkan_radeon.a --no-whole-archive`
- `-L$TC/lib -lc -lc++ -lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut
  -lScePad -lSceUserService -lSceImeDialog -lSceIme -lSceCommonDialog
  -lSceSysmodule -lSceSystemService`

Upload `libSDL3.new.prx` to `/data/tessel/natives/libSDL3.so`. `libSDL3` must be
rebuilt whenever `sdl3_shim.c`/`sdl_stubs.c` changes; the deployed `.so` is loaded
by LWJGL and by `libGL.so.1`'s `eglGetProcAddress` shim.

### `libvulkan.so.1`

Link `vulkan_shim.o` + `orbis_tls.o.new` + `orbis_contract.o` + compat
`crtlib.o` + Mesa `libaddrlib.a`/`libamd_common.a`/`libz.a`/`liborbis-compat.a` +
`--whole-archive libvulkan_radeon.a --no-whole-archive` + Sce libs (`-lc -lc++
-lc++abi -lkernel -lSceNet -lSceGnmDriver -lSceVideoOut -lScePad
-lSceUserService`), patch TLS relocs and `create-fself`. Upload
`libvulkan.prx` to `/data/tessel/natives/libvulkan.so.1`. See host
`/tmp/opencode/vkbuild/link_vulkan.sh` for the current recipe.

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
(hardware-confirmed in 1.09); other LWJGL versions are outside the verified
scope.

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
  once per PRX; changes apply on next launch). Legacy log files, `crash.log` and
  `jvm_stderr.log` use mode 0644; `crash.log` remains opt-in via
  `/data/tessel/crashlog_enable`, and `jvm-native.log` remains opt-in via
  `/data/tessel/jvm_native_debug`. The affected PRXs were rebuilt/relinked and
  are bundled in `assets/` for the 1.09 release (historical). Round 3 extends
  the shared parser to full launcher parity (see above).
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
  with `clflush` + `sfence`. The GL fallback in `sdl3_shim.c` draws the same
  vector shape as precomputed 1px spans. The scan-out memory is cached ONION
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

## Round 4 (1.11 test package; host-tested, no native PRX changes)

Round 4 adds no changes under `native/src` and requires no rebuilt or relinked
PRXs. The existing 1.10 staged PRX set remains applicable for the 1.11 test
package (launcher-side changes only: crash report viewer, world manager/
backups, resource pack manager, profile play stats/settings backup, optional
Fabric API installer and the version compatibility sweep). The 1.11 package is
**host-tested only and pending PS4 hardware confirmation**; do not claim
hardware success until the user confirms on console. There are no new native
PRX hashes for Round 4.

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
- Legacy shim logging is off unless `/data/tessel/diagnostics.cfg` enables
  `verbose_logs=1` via `src/tessel_diag.h`; launcher log writer uses
  `O_NOFOLLOW`+`fchmod` 0644. `jvm_native_debug`/`crashlog_enable` remain
  explicit opt-in files.
- Host tests (`make test`) cover the shared diagnostics parser parity
  (`tests/native_diag_test.cpp`, `tests/diagnostics_test.cpp`), OpenAL host
  build including 3D panning/cone/API checks, installer fsync/marker/
  negative-cache/background SHA-1 verification fixtures, HTTP policy including
  Fabric allowlist, Fabric codec/profile parsing, optional Fabric API
  metadata/version/URL checks, per-profile RAM/JVM/rename/delete/tombstones and
  play stats, settings backup allowlist/roundtrip/rollback, screenshots
  list/fit, resource pack listing/options toggle/backup, crash report
  redaction/load/marker, world `level.dat` parsing, world listing/backup/
  restore/delete and PS4 statfs parser, background world manager progress/
  cancel/stop, real-metadata version compatibility sweep, auth
  refresh/backoff, relaunch decision table, async worker cancellation/
  generation, `fs_util.h` atomic temp/stat helpers, `tests/musl_libc_abi.py`
  (toolchain-gated) and `tests/version_check_test.py` +
  `tools/check_version.py` (CI parity).
