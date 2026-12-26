# tessel handoff

Native PS4 (Orbis) launcher and runtime stack for Minecraft: Java Edition (26.4.1),
PS4 Slim FW 9.00, GoldHEN 2.4b18.14. Own C/C++/C shim code only; no unlicensed
code/binaries, no DRM or ownership bypasses, no kernel work; game files only from
Mojang official servers.

`main` holds the released, hardware-confirmed **v1.17** package (Round 10;
`round10` was fast-forward merged into `main`, tagged `v1.17`, released and
deleted; SHA-256 `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543`;
uploaded to `/data/pkg/` with matching FTP readback; exact copy preserved at
`.work/v1.17_release_new.pkg`). The current launcher/package version is **1.17**
— the Round 10 dark-green theme, brand-icon, QR-code and bug-report release; the
theme palette lives in the single theme file `src/tessel_theme.h`, sampled from
`assets/icon0.png` and the Tessel brand kit. **v1.16** is the previous
released/hardware-confirmed package (Round 9; SHA-256
`e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce`; exact copy
preserved at `.work/v1.16_release_new.pkg`; hardware-confirmed on PS4 with
BSL/ComplementaryReimagined shader rendering on Minecraft **26.1 only**).
**v1.15** is the previous released/hardware-confirmed package (Round 8;
SHA-256 `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11`;
exact copy preserved at `.work/v1.15_release_new.pkg`).
**v1.14** is the previous released/hardware-confirmed package (Round 7;
SHA-256 `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`).
**v1.13** is the previous released/
hardware-confirmed package (Round 6; SHA-256
`7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`).
**v1.12** is the previous released/
hardware-confirmed package (Round 5; SHA-256
`4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`); the
previous releases **v1.11** (Round 4; SHA-256
`906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26`), **v1.10**
(`round3` merged/deleted) and **v1.09** remain available for rollback.

Round 2 (relaunch, non-blocking workers, auth refresh, HTTP hardening, PS4
file/stat ABI helpers, fsync/negative caching, legacy log gating and the 1.16.5
JVM shutdown-hook relaunch) is merged into `main` and released as **v1.09**,
hardware-confirmed on PS4. Round 3 (Fabric profiles, per-profile RAM/JVM/
rename/delete + screenshot viewer, background SHA-1 install integrity, native
TLS/contract/diagnostics parity, OpenAL 3D/API/HRTF and audio fixes, CI/version
tooling) is merged into `main` at **1.10**, hardware-confirmed on PS4 and
released as **v1.10**; `make test` (including `tools/check_version.py` for
1.10) passed. Round 4 (crash report viewer, background world manager/backups,
resource pack manager, profile play stats/settings backup, optional Fabric API
installer, version compatibility sweep) is merged into `main` at **1.11**,
hardware-confirmed on PS4 and released as **v1.11** with `make test` and
`make check-version` passing; it had no native PRX changes. Round 5 is merged
into `main` at **1.12**, hardware-confirmed on PS4 and released as **v1.12**
with `make test` and `make check-version` passing; it has 17 new staged GLFW/
TinyFD PRXs, a rebuilt shared high-priority `libopenal.so`, and launcher/world/
polish changes. Round 6 was fast-forward merged into `main` at launcher/package
version **1.13**, hardware-confirmed on PS4 and released as **v1.13**
(`round6` deleted; rebuilt `libSDL3.so` and GLFW shim PRXs for the menu
text-field IME trigger, other 1.12 staged assets reused unchanged). Round 7 is
fast-forward merged into `main` at launcher/package version **1.14**,
hardware-confirmed on PS4 and released as **v1.14** (`round7` deleted; 26.1
and 26.2 newly confirmed with the GLFW 3.4.1 native set). Round 8 is
fast-forward merged into `main` at launcher/package version **1.15**,
hardware-confirmed on PS4 and released as **v1.15** (`round8` deleted; 1.6.4,
1.7.10 and 1.12.2 newly confirmed with the additive LWJGL 2.9.x set).

## Round 10 (1.17 release, hardware-confirmed)

Round 10 is merged into `main` as the released **v1.17** (tag `v1.17`; `round10` deleted). It is a launcher theme, brand-icon, QR-code and bug-report release. The palette lives in the single theme file `src/tessel_theme.h`, sampled from `assets/icon0.png` and the Tessel brand kit (Lime `#C6FF3D`, Mint `#14E0B0`, Teal `#0AA37F`, Ink `#101A16`, Carbon `#080D0B`, Mist `#F2FFF6`):

- **Palette:** backdrop `#0B1511` -> `#060B08`; panel `#101C16`; panel highlight `#172922`; card fill `#0C1712`; borders `#254234` / `#1E3A2C`; selected row `#25543A` -> `#1D4130` with lime `#C6FF3D` border; text `#F2FFF6`; soft text `#D8EADF`; dim `#A9C4B5`; muted `#86A393`; accent/solid `#0A6655` with `#14E0B0`; progress track `#1A3328`.
- **Backdrop arcs:** the thin rim highlight now uses the soft ribbon's radius with a 100 px inward offset (`draw_arc(..., offset, ...)`) instead of its own smaller circle, so it stays visibly inside the wider ribbon all the way across the curve rather than drifting out of it on the left.
- **Semantic states:** success `#14E0B0` (mint/teal, distinct from lime accent) on `#0E2A22`; warning `#FFD166` on `#2B2410`; error `#FF7A86` on `#2A151A`. Selected-row variants use `#5CF2D0` / `#FFE08A` / `#FFB3BA`.
- **Contrast:** `tests/theme_contrast_test.cpp` passes; every text/background pair is >=4.5:1 (minimum `error_selected` on selected row `5.15:1`; `muted` on panel highlight `5.57:1`; `muted` on panel `6.40:1`; `error` on panel `6.99:1`; `success` on panel `10.27:1`; `warning` on panel `12.14:1`; `text` on panel `17.01:1`; text on error box `13.73:1`, success box `12.20:1`, warning box `12.30:1`). All graphical UI pairs >=3:1; 8 saved profile color indexes remain valid and distinct on green panels (blue `#5FB4FF`, teal `#2DE2C4`, green `#7CFF8A`, amber `#FFD166`, orange `#FF9F5A`, pink `#FF7AB8`, purple `#C59BFF`, gray `#C0D6C9`).
- **Preview:** host preview PNGs rendered to `.work/round10_preview_main_menu.png`, `.work/round10_preview_settings.png`, `.work/round10_preview_settings_bug.png`, `.work/round10_preview_settings_bug_qr.png`, `.work/round10_preview_versions.png`, `.work/round10_preview_error.png`, `.work/round10_preview_ms_login.png`, `.work/round10_preview_crash_qr.png` and `.work/round10_preview_crash_qr_modal.png` (not committed).
- **App icon brand mark:** the placeholder gradient `ps` tile in the top-left header was replaced with the app icon 5x5 tile mark (dark `#22311A` -> `#080D0B` rounded tile, column 0 lime `#C6FF3D`, column 1 rows 1-3 green `#6DF076`, center teal `#14E0B0`, unlit tile outlines `#4B631F`); the loading lockup uses the same mark. The icon is drawn from the palette and geometry, so no image asset or package layout file changed.
- **Crash QR modal:** `qr_code.cpp` now supports QR versions 1-32 (level L, up to 1800 bytes; zbar-validated) so the crash QR encodes the exact `crash_build_issue_url()` prefilled GitHub issue URL (title + redacted crash/log summary), instead of the bare issues page. `g_crash_issue_url` is refreshed whenever the crash view loads. Pressing **Cross → Report a bug** on the crash viewer now opens a full-screen centered QR overlay (up to 840 px; 819 px at 7 px modules for the 1096-byte test URL, 745 px for 1800 bytes) with title/subtitle and a Cross/Circle close hint; Cross and Circle close the overlay and D-pad scroll is suppressed while it is open. The inline left card is back to a compact 190 px action card plus 122 px navigation panel (no duplicated small QR), and the crash page's Cross no longer launches the browser directly. Settings → Report a bug now also opens the same centered QR overlay using `g_bug_report_url` (`crash_build_issue_url(NULL, TESSEL_VERSION, ...)`: Tessel version + generic bug template, no crash logs) and updates its info page copy to `Cross Show bug report QR code`. `LauncherUI::draw_dynamic` repaints the full static backdrop for two frames after any report QR overlay closes so no modal pixels remain in either Scene2D frame buffer (host close-repaint simulation matches the normal crash page byte-for-byte). `zbarimg` decodes both the crash modal preview and the Settings bug QR preview to their exact URLs.
- **Microsoft sign-in QR:** the Accounts `AUTH_WAITING` screen now splits into a left column (600 px address/code cards) and a right 360 px card showing a 330 px QR code (up to 334 px) encoding `AuthStatus.verify_uri` with the existing owned QR encoder; the caption says `Scan with your phone` / `Then enter the code`. The large device code remains on the left; QR generation is guarded when `verify_uri` is empty. `zbarimg` decodes the host preview to `https://www.microsoft.com/link`.
- **Privacy tests:** `tests/qr_code_test.cpp` asserts the Microsoft sign-in QR path uses only public `AuthStatus.verify_uri` (no user code, message, account/token fields or paths in the QR payload); `tests/crash_report_test.cpp` asserts the prefilled issue URL redacts access/refresh/Minecraft tokens, client ID, email, IP, username, profile id, account/settings paths and full personal paths while keeping the version/error summary.
- **Unchanged:** no other page layout, controls, IME, `ATTRIBUTE = 2`, Vulkan/native PRX, `assets/` image, or `/data/tessel` path changes. No native PRX or staged asset changed from 1.16 (all 45 staged `assets/` files matched the package and console `/data/tessel/natives*`; `MC_CONFIRMED_VERSIONS` remains the 20 previously confirmed IDs).
- **Verification:** `make test` and `make check-version` pass for 1.17 (including QR privacy, crash issue redaction and theme contrast tests). **Release package:** `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.17 (51 extracted files plus `PARAM_SFO`/`ICON0_PNG`; APP_VER 1.17, VERSION 1.17, ATTRIBUTE 2), uploaded to `/data/pkg/` and FTP readback matched SHA-256 `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543` (exact copy `.work/v1.17_release_new.pkg`; fresh rebuild extracted contents identical to the console-tested package; outer hash differs only from PKG metadata; GitHub release asset re-download matched). **Released** as **v1.17** on `main` (tag `v1.17`; `round10` merged and deleted).

## Round 9 (1.16 release, hardware-confirmed)

Round 9 is merged into `main` as the released **v1.16** (tag `v1.16`; `round9` deleted). `MC_CONFIRMED_VERSIONS` stays at the 20 IDs confirmed in v1.15 (including 1.6.4, 1.7.10 and 1.12.2); no new version IDs were added. Sodium + Iris shader rendering is hardware-confirmed on Minecraft **26.1** only; all other shader versions remain **Experimental**.

- **Profile folder permissions:** `src/profile_perms.{cpp,h}` enforces `0777` profile game folders/subfolders (`mods`, `resourcepacks`, `shaderpacks`, `saves`, `screenshots`, `config`, `logs`) and `0666` launcher-created files with lexical containment, component-wise `tessel_lstat_mode` checks, `O_NOFOLLOW` fds/fchmod and no raw `stat`/`st_size`/`lstat()`. Applied to profile launch dirs, Fabric/Fabric API, Modrinth installs/manifest, resource-pack `options.txt`/`.bak`, world restore (restore `777/666`; backups remain `755/644`) and `http_get_mode`; one-time startup migration stamp `/data/tessel/.tessel_profile_perms_version`; `umask(0)` scoped around Minecraft `Main.main`. Account/settings/config/tmp/natives/libraries/versions untouched.
- **Modrinth browser:** `src/sha512.*`, `src/modrinth_codec.*`, `src/modrinth_manifest.*`, `src/modrinth.*`; separate `api.modrinth.com`/`cdn.modrinth.com` HTTPS allowlist; descriptive User-Agent `MaCHeaMaRoBi/tessel/<version> (Tessel PS4 launcher)`; rate-limit/Retry-After handling; Mods filtered by MC version + Fabric + client support, Shaders by MC version + `iris` loader (Fabric profile required), Resource packs by MC version; required dependencies only; SHA-512 (+SHA-1/size when supplied) verified before atomic rename; manifest `<game_dir>/.tessel-modrinth.json`; Remove only deletes manifest-owned unchanged regular files; background AsyncJob with progress/cancel. UI: Profiles → profile → Browse Modrinth.
- **Optional Sodium + Iris:** Fabric profiles on supported OpenGL versions `26.1`, `26.1.1`, `26.1.2`, `1.21.11`, `1.20.4`, `1.20.1` get one-tap pinned Fabric API + Sodium + Iris install through the Modrinth installer, creating `mods/` and `shaderpacks/` with 0777 and warning about performance/RAM (1024 MB suggested; 512/768 MB too low; 1280+ MB OOM risk). `26.2`/`26.3`/`26.4.1` are explicitly **not supported for shaders** (Vulkan backend); versions without official Sodium/Iris builds are refused. Shader rendering is hardware-confirmed on **26.1 only** (release notes recommend 1536 MB RAM for shader packs, light packs first, and a long first load). No confirmed GL/Vulkan PRXs changed.
- **Opt-in IME chat confirm mode:** `controls.cfg` key `ime_chat_confirm=0` default off; Controls UI entry; settings backup roundtrip; old configs default off. With it off the confirmed path is unchanged (text input + synthetic Return, Cross/Circle/R2/Touchpad unchanged). When on and chat/command chat context is detected, IME confirm pushes text input without synthetic Return so chat stays open and Minecraft suggestions render; while active R3=Tab, D-pad Up/Down=arrows, R2=Enter; state clears on Enter/Escape/StopTextInput/relative-mouse restore/120s timeout/SDL_Quit. Menu text fields remain unchanged.
- **D-pad Left = Shift (`native/src/sdl3_shim.c`):** In cursor/inventory/chest mode (`!g_relative_mouse`), holding D-pad Left sets `SDL_SCANCODE_LSHIFT` (hold with Cross to quick-move items); D-pad Left no longer moves the cursor left (the left stick still does), while D-pad Up/Down/Right still move. In gameplay (`g_relative_mouse`), Circle or D-pad Left sets Shift (`circle || left`) through a combined edge handler so releasing one while holding the other keeps sneak active. Menu/cursor mappings otherwise unchanged. Source assertions added to `tests/native_ime_trigger_test.py`; README, What's New and native README updated.
  - **libSDL3.so rebuild/revert hashes:** old confirmed `assets/libSDL3.so` SHA-256 `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`; new released `assets/libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (shader fixes changed the new hash from the earlier keyboard-only build below); intermediate keyboard-only Round 9 `2195e642868b13840d6506ffa494bee8ff4f7cd6612a7438deb15d0987a1be5f`; earlier Mesa diagnostic test builds `b3ef285b9faa47710ec6e084edebe50c64c8cd88582559b8a294ae5f439c1b16` (serializer repair only) and `f0409ea41efe99946748d55922dc6ca0bdb23e2985bc4e97acf1d7a46be84f92` (upstream Mesa NIR fixes + serializer repair); shader-fix release candidate `c9920a9d90f661d1dbf86767bbc3a9bc5d3cbe5c84bdf160a8786ccfb8c161dc` (safe large-chunk `realloc` + Mesa NIR fixes + serializer repair; `.work/round9_libSDL3_reallocfix.so`, package `.work/round9_1.16_reallocfix.pkg` SHA-256 `ec1c7d72f0d537a6ee787cfdffdbf9ef5aa89280123a9a46a0058b4c1bf8c08a`, user-confirmed on PS4 for ComplementaryReimagined rendering and Options → Video Settings stability); diagnostic SMEM-fix verification build `42c5ad2330f03f4676bdc145ddaea50c7853d2f91ee4b1fd609b1dfabe4fd3e8` (package `.work/round9_1.16_fix_diag7b.pkg` SHA-256 `357378e151357bd83ecfa5151d8a509e5ea6a6de5c7ce542c372350f09d2ec1b`, user-confirmed on PS4: BSL/ComplementaryReimagined world loads and renders normally; carried temporary diagnostics); prior D-pad test-package PRX `9ab973474c312f2f448d20717e084bcba5123f594085f9618a2f25ee7c66a614` (safe `realloc` + Mesa NIR fixes + D-pad Left = Shift; package `.work/round9_1.16_dpadshift.pkg` SHA-256 `2882dad728a2d937eea66a5950dd7109a8c389a77f0420eb208f9ccf6a0650f0`); current Round 9 test-package clean release `assets/libSDL3.so` SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (safe `realloc` + Mesa NIR fixes + serializer repair + GFX6/7 SMEM constant-load OOB clamp; built from clean release Mesa archives with no diagnostic instrumentation; `.work/round9_libSDL3_smemfix.so`; package `.work/round9_1.16_smemfix.pkg` SHA-256 `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce`). No other confirmed PRX was modified. Backups: `.work/libSDL3_1.15_confirmed.so` (old confirmed), `.work/round9_libSDL3_keyboard.so` (keyboard-only), `.work/round9_libSDL3_serializer_69e279.so` (b3ef build), `.work/round9_libSDL3_nirfix.so` (f0409 build), `.work/round9_libSDL3_reallocfix.so` (c992 build), `.work/round9_libSDL3_dpadshift.so` (9ab9 build), `.work/round9_libSDL3_smemfix.so` (a4ae clean release build).
- **Docs/OptiFine:** README FAQ explains OptiFine is closed-source/not redistributable and recommends Sodium + Iris; `THIRD_PARTY_NOTICES.md`/`LEGAL.md` cover Modrinth, Sodium, Iris and OptiFine names/services. No OptiFine implementation.
- **Shader-link crash fix (`25e071a`, post-test-package):** On Fabric 26.1, applying `ComplementaryReimagined_r5.10.1.zip` with the profile at `-Xmx1536M` and a stale `/data/tessel/runtime_env.cfg` (`ORBIS_ARENA_MIB=1536`, `ORBIS_MEM_CENSUS=1`, `ORBIS_DUMP_SHADERS=1`) froze and crashed to CE-34878-0. `hs_err_103.log` shows SIGSEGV in `nir_deref_path_init+0xe` after `ralloc_size(64)` returned NULL in `nir_get_deref_path`; Mesa log shows direct-pool exhaustion (3841 MiB committed, 7 MiB free). Fixes: Sodium + Iris RAM advice now recommends **1024 MB** and flags `>1024 MB` as OOM risk; migration `chmod_file_nofollow` opens regular files `O_WRONLY` first (with `O_RDONLY` fallback) because Orbis rejected fchmod on a read-only fd for `servers.dat`/`servers.dat_old` at `0600`. On the console, `/data/tessel/runtime_env.cfg` was renamed to `runtime_env.cfg.disabled` (local copy `.work/opencode/r9_hang2_runtime_env.cfg`); the user must also set the Fabric 26.1 profile Memory to **1024 MB** before retesting shader application.
- **Native Mesa NIR serializer repair (user-approved, post-test-package):** After the 1024 MB heap migration and runtime_env fixes, the Fabric 26.1 + ComplementaryReimagined shader crash persisted: `hs_err_110/116/122/131/137` showed heap corruption in `malloc` and then a deterministic NULL dereference in `nir_serialize` (`write_fixup_phis` -> `write_lookup_object` -> `_mesa_hash_table_search` returning NULL for a phi source) during `glLinkProgram` / `st_finalize_program` / `zink_create_cached_shader_state` / `util_live_shader_cache_get`. Disabling glthread, `GALLIUM_THREAD`, Zink async compile (`ZINK_DEBUG=nobgc,noopt`) and the Mesa disk cache isolated it to NIR serialization; direct memory was not exhausted (`ORBIS_MEM_CENSUS=1` showed ~1.4 GiB direct free). With user approval, patched external Mesa `src/compiler/nir/nir_serialize.c` (patch saved as `.work/opencode/r9_mesa_nir_serialize_repair.patch`, external tree not committed): `write_fixup_phis` detects missing phi source/pred objects and writes a missing-object marker plus `mesa_loge` diagnostics; `read_fixup_phis` repairs a missing source with a synthesized `nir_undef_instr` in the function entry block and drops a source with a missing predecessor. Rebuilt `libnir`/`libgallium-26.3.0-devel.a` (`ninja -C ~/ps4/src/mesa-ps4/build-orbis src/gallium/targets/dri/libgallium-26.3.0-devel.a`), relinked `libSDL3.new.prx` via `.work/link_sdl.sh`, staged `assets/libSDL3.so` SHA-256 `b3ef285b9faa47710ec6e084edebe50c64c8cd88582559b8a294ae5f439c1b16`. Console `/data/tessel/runtime_env.cfg` remains at the diagnostic test settings (`mesa_glthread=false`, `GALLIUM_THREAD=0`, `ZINK_DEBUG=nobgc,noopt`, `MESA_SHADER_CACHE_DISABLE=true`, `MESA_DISK_CACHE_*` false, `ORBIS_MEM_CENSUS=1`); check `mesa.log` for `missing phi object`/`repaired missing phi source` markers and retest with defaults after hardware confirmation. Pending PS4 confirmation.
- **Upstream Mesa NIR memory-corruption fixes (user-approved native Mesa fix, pre-PS4-test):** The 1.16 Mesa snapshot was from ~mid-Aug 2026. The persistent Fabric 26.1 + ComplementaryReimagined crash (heap corruption in `malloc` and corrupted NIR lists, including `nir_serialize` missing-phi `hs_err_137` and `nir_recompute_io_bases` NULL block-list `hs_err_143`) was traced to post-snapshot upstream fixes. Applied to external Mesa (`~/ps4/src/mesa-ps4`; patch saved as `.work/opencode/r9_mesa_upstream_fixes.patch`, external tree not committed): `nir_opt_copy_prop_vars.c` stale `value` union/`is_ssa` memory corruption + alias invalidation + temporary deref paths (`17e0d46b`, `8159fedf`, `f55dc332`); `nir_opt_varyings.c` use-list corruption when shrinking varying arrays (`84b0eb6b`, `nir_src_rewrite`); `nir_lower_continue_constructs.c`/`nir_control_flow.c/.h`/`nir.c` SSA/phi/continue fixes (`471d48f8`, `d1f184ac`, `4bc7286d`, `55f62fa8`, `69e0bf9e`, `e775390f`); `nir_sweep.c` sweep impl blocks (`c1a88db9`); `util/ralloc.c` `gc_slab` alignment (`9b320954`); `nir_lower_io_vars_to_temporaries.c` clear temp data (`5a82a05e`); `nir.h` strict-aliasing pointer calculation (`ff3d3e16`); `zink_program.c` clear generated TCS NIR pointer after free (`702ccf77`); `zink_descriptors.c`/`zink_screen.c`/`zink_types.h` screen ralloc lock (`02ecc672`). The earlier custom `nir_serialize.c` repair (`.work/opencode/r9_mesa_nir_serialize_repair.patch`) remains in place for diagnostics/defense. Rebuilt `libgallium-26.3.0-devel.a` (`ninja -C ~/ps4/src/mesa-ps4/build-orbis src/gallium/targets/dri/libgallium-26.3.0-devel.a`) and relinked `libSDL3.new.prx` via `.work/link_sdl.sh` to `assets/libSDL3.so` SHA-256 `f0409ea41efe99946748d55922dc6ca0bdb23e2985bc4e97acf1d7a46be84f92`. Console `/data/tessel/runtime_env.cfg` still has diagnostic flags; retest defaults after shader compile succeeds. Pending PS4 confirmation.
- **Shader crash root cause + safe `realloc` (`native/src/realloc_safe.c`):** After the Mesa NIR fixes, the Fabric 26.1 + ComplementaryReimagined shader compiled and rendered, but opening Options → Video Settings could still crash/OOM. Disassembly of OpenOrbis musl `realloc` (`libSDL3.dbg.elf` at `0x1241700`) showed the mmap-backed shrink path: after the `mremap` stub returns `ENOSYS`, its fallback at `~0x1241a23` calls `malloc` then copies the **old usable size** instead of `min(old, new)`, overflowing the new chunk. Mesa's NIR blob grows to 256 KiB then trims to ~131 KiB (`blob_finish_get_buffer`), causing the heap overflow. Fix: `native/src/realloc_safe.c` linked with `-Wl,--wrap=realloc` (recipe `.work/link_sdl.sh`) routes chunks with `malloc_usable_size >= 192 KiB` through `malloc` + bounded `memcpy(min(old,new))` + `free`; smaller heap chunks keep musl's normal in-place `realloc`. Also refreshed `~/ps4/build-ps4mc/core/orbis_contract.o` from current source (thread locks enabled) and restored the default runtime environment (remote `/data/tessel/runtime_env.cfg` renamed `.diag_bak` / removed from active use). User-confirmed on PS4 with package `ec1c7d72...`/PRX `c9920a9d...` that ComplementaryReimagined renders and Options → Video Settings stays responsive. Included in current package `2882dad7...`/PRX `9ab97347...` (with D-pad Left = Shift).
- **GFX6/7 SMEM constant-load OOB fix (Mesa `ac_nir_lower_mem_access_bit_sizes.c`):** The BSL/ComplementaryReimagined fragment shader `0x9000d7100` dynamically indexes `denseFogColor[isEyeInWater - 2]`; with `isEyeInWater = 0` this became a constant-data SMEM load (`s_buffer_load_dwordx4`) at byte offset `-24` (`0xffffffe8`). GFX6/7 SMEM ignores out-of-bounds offsets, so the access wrapped to an unmapped address and caused the VM fault/CE-36329-3. `ac_nir_fixup_mem_access_gfx6()` already clamped `load_ssbo`/`load_ubo`/`load_buffer_amd` descriptor offsets using the descriptor size, but skipped `nir_intrinsic_load_constant`. Added `fixup_smem_robust_oob_constant_gfx6()` to clamp the load offset with `nir_umin(offs, MIN2(base + range, shader->constant_data_size))` before the load; console shader disassembly shows `s_min_u32` clamps before both constant-buffer loads and the world runs. The temporary diagnostic instrumentation used to isolate this was removed; release Mesa archives and `libSDL3.so` were rebuilt clean from the restored release source (upstream NIR fixes + serializer repair + safe `realloc` + this clamp), with no `tessel_*` diagnostic symbols/strings. User confirmed the diagnostic package (`357378e1...`/`42c5ad23...`) and then the installed clean release package (`e385323b...`/`a4ae513e...`) on PS4: BSL/ComplementaryReimagined renders correctly with no CE-36329-3, Fabric 26.1 with Sodium 0.8.7 + Iris 1.10.9 played normally and exited cleanly (launcher log confirmed natives sync version 1.16; diagnostic `runtime_env.cfg` absent and leftover diagnostic dumps/logs removed from the console). Shader rendering is hardware-confirmed on **26.1 only**; other shader versions remain Experimental.
- **Verification:** `make test` and `make check-version` pass for 1.16 (including SHA-512, Modrinth codec/manifest/source, Sodium + Iris policy/source, profile permissions, keyboard/IME and D-pad Shift source/config tests, What's New). **Release package:** `IV0000-TESS00001_00-TESSEL0000000000.pkg` built at version 1.16 (1.16 release, 51 extracted files plus `PARAM_SFO`/`ICON0_PNG`; APP_VER 1.16, VERSION 1.16, ATTRIBUTE 2), uploaded to `/data/pkg/` and FTP readback matched SHA-256 `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce` (exact copy `.work/v1.16_release_new.pkg`; fresh rebuild extracted contents identical to the console-tested package; outer hash differs only from PKG metadata); console `/data/tessel/natives/libSDL3.so` synced to clean release SHA-256 `a4ae513e4862113a603a83c8bb52b26402a8b765a6a92f4d92035283c8756324` (FTP readback matched). Earlier Round 9 packages preserved: `.work/round9_1.16_test.pkg` (`4d1c5758...`), `.work/round9_1.16_reallocfix.pkg` (`ec1c7d72...`), `.work/round9_1.16_dpadshift.pkg` (`2882dad7...`), diagnostic verification `.work/round9_1.16_fix_diag7b.pkg` (`357378e1...`). Diagnostic `/data/tessel/runtime_env.cfg` and its backups plus run logs/dumps were removed so the console runs release defaults; leftover diagnostic dumps/logs were also cleaned after the release test run. **Released** as **v1.16** on `main` (tag `v1.16`; `round9` merged and deleted). `MC_CONFIRMED_VERSIONS` remains the 20 previously confirmed IDs; BSL/ComplementaryReimagined shader rendering is hardware-confirmed on **26.1 only** and all other shader versions remain Experimental.

### Shaders troubleshooting

Shader packs on PS4 are heavy: test with light packs first, expect a long first
load, and use Minecraft/Fabric 26.1 for the hardware-confirmed Sodium + Iris
path (release notes recommend 1536 MB RAM for shader packs; the launcher profile
RAM warning suggests 1024 MB and flags >1024 MB as OOM risk). Remove or rename
any old `/data/tessel/runtime_env.cfg` debug override before relaunching. Vulkan
versions (26.2, 26.3, 26.4.1) do not support shaders; OptiFine is not supported.

- **Symptom: Fabric 26.1 + BSL/ComplementaryReimagined crash, CE-36329-3, or transparent/white rendering.** The GFX6/7 SMEM path ignored out-of-bounds offsets; BSL's dynamically indexed `denseFogColor[isEyeInWater - 2]` loaded `load_constant` at byte offset `-24`, wrapped to an unmapped address and faulted. Fixed in Mesa `ac_nir_lower_mem_access_bit_sizes.c` by clamping `nir_intrinsic_load_constant` offsets against `shader->constant_data_size` (added `fixup_smem_robust_oob_constant_gfx6`).
- **Symptom: shader-link crash/CE-34878-0 at profile 1536 MB with stale `runtime_env.cfg`, or heap/NIR corruption during `glLinkProgram`.** Upstream Mesa NIR memory-corruption fixes were applied (copy-prop vars, varyings, continue/control flow, sweep, ralloc, zink, etc.), the custom `nir_serialize.c` missing-phi repair was kept, and migration `chmod_file_nofollow` falls back to `O_WRONLY` for read-only profile files; profile RAM guidance was lowered to 1024 MB in the launcher.
- **Symptom: crash/OOM when opening Options → Video Settings after a shader compiles.** Orbis musl `realloc()` copied the old usable size on the mmap-backed shrink path, overflowing when Mesa trimmed its NIR blob; fixed by `native/src/realloc_safe.c` (`-Wl,--wrap=realloc`) routing chunks ≥192 KiB through bounded `malloc` + `memcpy(min(old,new))` + `free`.
- **Confirmed hardware scope:** Fabric 26.1 + Sodium 0.8.7 + Iris 1.10.9 with BSL/ComplementaryReimagined rendered normally and exited cleanly on the clean release package; 26.1 only. Every other shader version remains Experimental.

## Round 8 (1.15 release, hardware-confirmed)

Round 8 implements Stage 1 only: Minecraft `1.6.4`–`1.12.2` numeric releases
with LWJGL `2.9.x` (official Mojang-downloaded `lwjgl.jar`/`lwjgl_util.jar`
unchanged). Hardware-confirmed on PS4: `1.6.4`, `1.7.10`, `1.12.2` (added to
`MC_CONFIRMED_VERSIONS`, now 20 IDs); other numeric releases in the range map
as **Experimental** until individually tested. `1.6.1`/`1.6.2`, `1.5.2` and
earlier, alpha/beta/weekly snapshots and pre-releases stay **Not supported
yet**. Stage 2 (Java 25 launchwrapper/headless AWT/legacy auth for older
loaders) and Stage 3 are NO-GO/deferred; `26.3-snapshot-1`–`3` remain refused
as planned. The crash report viewer now also renders an owned QR code for the
GitHub issues page.

- **New optional native set:** `/data/tessel/natives-lwjgl/2.9.x/` maps staged
  `assets/liblwjgl2.so` → `liblwjgl64.so` and `liblwjgl.so`,
  `assets/tessel-lwjgl2-compat.jar` → `tessel-lwjgl2-compat.jar`, plus shared
  `libopenal.so` and `libjnidispatch.so`. New PRX SHA-256
  `0f40a33e202eceaba2f638b5f96c91e8e7819bea2446270a4929fa11bc0bf20d`
  (`600K`); compat jar SHA-256
  `9b5278ef5b5ab71721cfd8b7d6030165f2b6975e5d54ee1ac18b22609ad63a4f`.
  Existing confirmed PRXs/assets are untouched.
- **Owned Java platform layer:** `java/org/lwjgl/opengl/` overrides
  `LinuxDisplay`, `LinuxContextImplementation`, `TesselPeerInfo`,
  `TesselBridge`; `java/org/lwjgl/LinuxSysImplementation.java`; AWT providers
  `java/org/tessel/compat/TesselToolkit.java`, `TesselClipboard.java`,
  `TesselGraphicsEnvironment.java`. Launches pass `--add-opens=java.base/java.nio=ALL-UNNAMED`,
  `--sun-misc-unsafe-memory-access=allow`, `-Djava.awt.headless=false`,
  `-Dorbis.awt.toolkit=org.tessel.compat.TesselToolkit` and
  `-Dorbis.awt.graphicsenv=org.tessel.compat.TesselGraphicsEnvironment`;
  clipboard syncs through SDL3 for the IME prefill flow.
- **Owned native bridge:** `native/src/lwjgl2_shim.c` drives the confirmed
  `/data/tessel/natives/libSDL3.so` (EGL/Mesa zink fixed-function GL, input,
  IME, clipboard) and exposes JNI; `native/src/lwjgl2_al.c` loads shared
  `/data/tessel/natives-lwjgl/2.9.x/libopenal.so` via Orbis module loader with
  contract hooks. Upstream LWJGL2 generated GL/AL JNI wrappers (BSD-3, attribution
  in `THIRD_PARTY_NOTICES.md`) are compiled into `liblwjgl2.so` from external
  `~/ps4/src/lwjgl2`; no upstream source or official LWJGL jars are vendored.
- **Launcher support:** metadata-driven `mainClass`/`minecraftArguments`
  expansion (online `${auth_session}` = `token:<accessToken>:<uuid>`, offline
  `"0"`, `${user_properties}` `"{}"`, `${user_type}` `legacy`, `${version_type}`
  offline/release; unknown placeholders rejected without leaking tokens);
  official Mojang LWJGL 2 jars have `Sealed: true`, so the launcher strips the
  seal into a derived classpath copy under `/data/tessel/tmp/lwjgl2-unsealed/`
  (official jars stay byte-identical and SHA-1 verified; the compat jar can
  then extend `org.lwjgl`/`org.lwjgl.opengl`);
  LWJGL2 JVM options prepend compat jar to classpath and pass AWT provider
  properties; `--width 1920 --height 1080` appended when absent.
- **Virtual assets (1.6.4 `legacy` index `"virtual":true`):** install
  materializes index keys under `/data/tessel/assets/virtual/legacy/<key>`
  (atomic copies, safe-key validation), verification covers the materialized
  tree, and launches select that directory as `--assetsDir`/`${game_assets}`
  after an existence check. 1.7.10/1.12.2 use `/data/tessel/assets`.
  `virtual_copy_asset()` copies with a heap buffer instead of a 64 KiB stack
  array: the install worker's PS4 thread stack overflowed on the first 1.6.4
  virtual-asset copy (CE-34878-0).
- **Known caveats from audit:** JNA 4.4 expects native version `5.1.0` while
  existing `libjnidispatch.so` reports `7.0.4`; Minecraft 1.12.2 catches the
  resulting `Native` init error (OSHI CPU logging only) so it is a known logged
  warning; legacy asset virtual tree adds ~1120 copies on 1.6.4 install.
- **Verification:** `make test` and `make check-version` pass for 1.15. PS4
  hardware tests confirm Minecraft 1.6.4, 1.7.10 and 1.12.2 (input, menu IME,
  chat, Exit Game relaunch, 1.6.4 install/virtual assets). `virtual_copy_asset`
  uses a heap buffer; the install worker's small PS4 stack overflowed on the
  first 1.6.4 virtual-asset copy. `native/src/orbis_crashlog.c` is not linked
  into this launcher/LWJGL 2 set (JVM null checks also raise SIGSEGV); the
  shipped crash fixes are the AWT `SunGraphics2D` construction, big-endian
  LWJGL 2 event encoding, held Ctrl for the menu IME probe, and leaving the
  OpenAL PRX resident until relaunch.
- **Release package:** `IV0000-TESS00001_00-TESSEL0000000000.pkg` built at
  version 1.15 (241 MB, 51 files) and uploaded to `/data/pkg/`; FTP readback
  matched SHA-256
  `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11`
  (exact copy at `.work/v1.15_release_new.pkg`, readback at
  `.work/v1.15_release_readback.pkg`). Compared with the tested package
  (`433433ac…`, `.work/round8_1.15_test.pkg`) it differs only in `eboot.bin`
  (confirmed-list/release-notes update); all 50 other packaged files are
  byte-identical. All packaged asset files match staged `assets/`, including
  `liblwjgl2.so` (`0f40a33e…`) and `tessel-lwjgl2-compat.jar` (`9b5278ef…`).

## 1.14 issue fixes (unreleased branch `fix-issues`)

- **Multiplayer SRV resolution (issue #1):** the PS4 JDK's JNDI DNS provider
  reads nameservers from `/etc/resolv.conf`, which is unavailable on console,
  so SRV records such as `_minecraft._tcp.blocksmc.com` failed and Minecraft
  fell back to the domain's web A record. The launcher now writes the console's
  configured primary/secondary DNS servers (`sceNetCtlGetInfo`) to
  `/data/tessel/dns.conf`; a project-owned
  `java/sun/net/dns/ResolverConfigurationImpl.java` patch in
  `/data/tessel/jdkpatch/base` is loaded with
  `--patch-module=java.base=/data/tessel/jdkpatch/base`. No download host or
  allowlist change is involved. A rebuilt `assets/jre-runtime.bundle` stages
  both JDK patch classes.
- **26.4.1 Vulkan out-of-memory report (issue #2):** `VK_ERROR_OUT_OF_DEVICE_MEMORY`
  at `VulkanDescriptorPool` creation was reported on PS4 Fat FW 13.52 /
  GoldHEN 2.4b19.3. Reproduced on the test PS4 after removing the stale
  `-Xmx768M` from `/data/tessel/jvm_extra.txt` (GC init showed `Heap Max
  Capacity: 1G`): at ~250 frames `mesa.log` reported `orbis-drm: out of 32-bit
  VA for 262144 bytes (used 287 of 207 MiB in 106 ranges)` because the 1024M
  heap shifts the Vulkan arena so only 207 MiB of the 32-bit window remains,
  then the game crashed in `VulkanDescriptorPool`/`GuiRenderer`. Reverted the
  default profile heap to hardware-validated **768M** (`PROFILE_RAM_DEFAULT`);
  the 1024M regression is documented in `src/mc_launch.cpp`.

## Tessel repository / deployment status

Repository, package metadata, UI text, logs and runtime paths now use **Tessel**
(`TITLE=TESSEL`, `TITLE_ID=TESS00001`,
`CONTENT_ID=IV0000-TESS00001_00-TESSEL0000000000`, data root `/data/tessel`,
`tessel_vk_cursor_state`). The public repo is
`https://github.com/MaCHeaMaRoBi/tessel` with fresh single-commit history; the
old ps4mc repo remains private as remote `legacy`.

The `/data/tessel` migration and package **1.06** deployment details remain as
previously recorded: the old `/data/ps4mc` path no longer exists, `/data/tessel/jvm_extra.txt`
points `--patch-module` at `/data/tessel/jdkpatch`, and a partial fresh 26.4.1
install created during the transition was preserved at `/data/tessel_new_backup`
(its 26.4.1 client jar was moved into `/data/tessel/versions/26.4.1`). Packages
1.06 and 1.07 were built/published; 1.08 and the 1.09 release included the
rebuilt native PRXs staged locally under `assets/` for the package.

Version-compat (merged into `main`, package/launcher version 1.07): the launcher
reads the version JSON's `org.lwjgl:lwjgl` version and, for LWJGL 3.2.2 clients
such as 1.16.5, selects `/data/tessel/natives-lwjgl/3.2.2/` instead of the
modern native set. `natives_sync` installs the bundled legacy PRXs there
(`liblwjgl322.so`, `liblwjgl_opengl322.so`, `liblwjgl_stb322.so`, `liblwjgl_tinyfd322.so`,
`libglfw322.so` staged from the legacy LWJGL 3.2.2 build and the owned
`native/src/glfw_shim.c` GLFW-over-SDL3 shim). `libGL.so.1` also exports
`glXGetProcAddress`/`glXGetProcAddressARB` for LWJGL 3.2.x GL loading. 1.16.5
menu/world have been tested on console with direct native uploads; the rebuilt
legacy PRXs are bundled in 1.08 and the native legacy set is hardware-confirmed,
while other LWJGL versions and LWJGL 2-era versions are outside the verified scope.

New in 1.08: rebuilt and re-bundled native PRXs from the audited `native/src`
fixes; hardware-confirmed:

- SDL3 `libSDL3.so`: diagnostic logging gating, IME/input/Vulkan bridge
  hardening, stub cleanup.
- GL `libGL.so.1`: proc-address shim plus verbose GL tracing gated off by
  default.
- OpenAL `libopenal.so`: parameter validation, resampling and queue/locking/close
  safety.
- LWJGL `liblwjgl.so` and legacy `liblwjgl322.so` (plus relinked legacy set):
  Orbis dlopen/path/dlclose registry hardening, executable libffi closure
  allocator/free-list reuse, and `ffi_stub` version fix.
- Vulkan `libvulkan.so.1`: loader shim and diagnostic gating.
- JNA `libjnidispatch.so`: `errno`-backed last-error handling and ABI assertions.
- Legacy GLFW path: 1.16.5 chat/command keys open the SDL IME, and
  Triangle/Options screen transitions keep their pad edges latched until release
  so menus do not repeatedly toggle while the button is held.

Shared `orbis_contract.c` atomic initializer/thread-lock state and `orbis_tls.c`
zeroed TLS blocks were rebuilt into the affected PRXs (including the legacy
GLFW/OpenGL/STB/TinyFD relinks). The affected PRXs are staged in `assets/`
(gitignored) and the 1.08 version stamp makes `natives_sync` copy them into
`/data/tessel/natives/` and `/data/tessel/natives-lwjgl/3.2.2/`.

## Round 2 hardening (released in 1.09, hardware-confirmed)

Implemented, host-tested, built and released as **v1.09**; merged into `main`.
Release package: `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` (SHA-256
`abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba`). It bundles
the rebuilt native PRXs in `assets/`. 1.16.5's `Minecraft.stop()` calls
`System.exit(0)`, so 1.09 includes the JVM shutdown-hook relaunch path below in
addition to the fresh-process relaunch used by 26.4.1/26.3.

- **Fresh-process relaunch**: `src/relaunch.{cpp,h}` replaces the sleep/exit
  path. After `jvm_run` returns (success or failure), calls
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` up to 3 attempts; a
  successful return waits 100 ms then falls through to clean `"exit"` (up to 5
  attempts) and finally `_exit(0)`. Avoids rebuilding Scene2D/FT in-process and
  shortens the post-main JVM watchdog window. Host cases in
  `tests/relaunch_test.cpp` cover retry caps, zero-return fallback and
  force-exit transitions.
- **JVM `System.exit` shutdown-hook relaunch**:
  `jvm_runner.cpp` defines the tiny Java `tessel.ExitHook` class via JNI
  (`java/tessel/ExitHook.java` -> embedded bytes `src/tessel_exit_hook_class.h`,
  checked by `tests/exit_hook_class_test.py`), registers its native `run` as a
  shutdown hook via `Runtime.addShutdownHook` before invoking `Main.main`, and
  logs `jvm: shutdown-hook relaunch installed`. When Minecraft calls
  `System.exit(0)` (1.16.5), `Shutdown.exit` blocks in `runHooks` and the hook
  waits 200 ms then calls `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)`
  (3 attempts) from the hook thread, replacing the image before `halt(0)`.
  Expands to `app: JVM exit requested; relaunching launcher via /app0/eboot.bin`.
  If all attempts return nonzero the hook returns and the JVM halts (home-menu
  fallback). Host JNI DefineClass/RegisterNatives/shutdown-hook behavior is
  covered by `tests/exit_hook_class_test.py` and the launcher build.
- **Async workers**: `src/async_job.{cpp,h}` is a single-worker joinable job
  with atomic generation/cancel, non-blocking `poll()`, cooperative
  `sleep_ms()` and `stop()` cancel+join. `main.cpp` uses it for manifest load,
  network test, client download, install (moved from frame ticks to a worker
  with snapshot progress), installed-version check, device-code sign-in and
  token refresh. `stop_all_background_jobs()` cancels/joins all workers before
  launch/teardown; stale generations/UI snapshots are discarded.
  `tests/async_job_test.cpp` covers run/reap, cancel/stale publication and
  stop/restart.
- **Auth refresh**: `src/auth_refresh.{cpp,h}` provides pure monotonic
  deadlines/margins, wall-expiry conversion, exponential backoff (1–60 s, max 5
  attempts), `slow_down` (+5 s, min 2 s poll), failure classification and
  wipe policy. `auth.cpp` refreshes saved Microsoft refresh tokens on a worker
  through OAuth → Xbox Live → XSTS → Minecraft, persists `ms_expires_at` /
  `ms_expires_in`, preserves the account on transient failure, and on
  `invalid_grant` wipes memory and unlinks `account.json`. `account.json` is
  written via a unique `O_EXCL|O_NOFOLLOW` 0600 temp + pre-write `fchmod` +
  `fsync` + rename + parent-dir fsync. Device-code polling uses monotonic
  timing too. `tests/auth_refresh_test.cpp` covers margins, deadlines,
  saturation, backoff, `slow_down`, pending/fatal/invalid_grant and wipe policy.
- **HTTP policy/resume**: `src/http_policy.{cpp,h}` enforces exact HTTPS Mojang
  allowlist hosts (`piston-meta.mojang.com`, `piston-data.mojang.com`,
  `launchermeta.mojang.com`, `launcher.mojang.com`,
  `libraries.minecraft.net`, `resources.download.minecraft.net`; port 443,
  no userinfo/IP literals/trailing-dot lookalikes), no auto redirects, header
  validation, libSceHttp timeouts (resolve 5 s, connect 10 s, send 15 s,
  receive 30 s), 256 MiB download / 4 MiB JSON caps and a recursive mutex around
  non-reentrant libSceHttp state. `http.cpp` streams downloads to `.part`,
  validates 206 `Content-Range`/length/total, appends resume, restarts on 416,
  and keeps partials only for resumable failures. Orphaned legacy `.tmp` and
  unique `.tmp.<pid>.<seq>` atomic temp files are swept from versions/assets/
  libraries on download/install start; `.part` files are kept for resume and
  the sweep never reads PS4 `st_mtime` (ABI-unsafe). `tests/http_policy_test.cpp` covers URL
  allowlist edge cases, ranges, resume decisions, limits, partial retention and
  temp policy.
- **PS4 stat ABI / atomic temp / fsync / cache**: `src/fs_util.h` provides
  seek/tell `tessel_file_size`, low-16-bit `tessel_stat_mode[_bits]` (PS4
  kernel mode word can include `st_nlink` in high bits), `tessel_lstat_mode`
  (OpenOrbis `lstat()` forwards to a stub `fstatat()` returning `ENOSYS`, so
  non-following classification uses `open(O_NOFOLLOW|O_NONBLOCK)` for symlink
  detection plus `stat()`), and
  `tessel_open_atomic_temp` (unique `.tmp.<pid>.<seq>`, `O_CREAT|O_EXCL|
  O_NOFOLLOW`, pre-write `fchmod`). It is used for account/offline/settings/
  controls/diagnostics/profiles/natives/runtime/marker writes; `mc_install`
  marker write fsyncs temp then best-effort fsyncs parent dir; failed legacy
  migration checks are cached per session by root+version (cleared on marker
  write/remove). Runtime tmp dirs `tmp`, `tmp/jna`, `tmp/lwjgl`, `tmp/netty`
  are created/tightened to 0700. `tests/fs_util_test.cpp` covers size/mode
  masking, non-regular files, unique temp names, umask-independent modes,
  pre-created-path collision (`O_EXCL`), invalid args and cleanup;
  `install_marker_test.cpp` covers fsync path indirectly via marker/mode/odd-ID/
  negative cache; `runtime_sync_test.cpp` covers 0700 dirs and executable/data
  modes; `tests/auth_codec_test.cpp` and `mc_version_test.cpp` cover XSTS/XErr
  and odd-ID fixtures.
- **Legacy log gating**: `native/src/tessel_diag.h` centralizes the
  `diagnostics.cfg` parser/gate; SDL3, Vulkan, GL, GLFW, LWJGL glue, OpenAL,
  tinyfd and dyncall shims use it (off by default, 512-byte read once per PRX).
  Legacy logs and `crash.log`/`jvm_stderr.log` use mode 0644; `jvm_native_debug`
  and `crashlog_enable` remain opt-in. The affected native PRXs are
  rebuilt/relinked and bundled in `assets/` for the 1.09 release.
  `tests/native_diag_test.cpp` checks parser semantics and
  `tests/diagnostics_test.cpp` checks launcher config parsing/atomic saves.
  Note: launcher parser also accepts `enabled=` aliases and last-line-wins while
  the native parser only checks `verbose_logs` and latches any truthy prefix;
  the launcher writes only `verbose_logs=0/1`, so normal files agree, but
  hand-edited multi-line/alias files can differ (known gap, not changed here).

New in 1.07 (released as v1.07): loading screen
during JVM/Minecraft startup (`src/loading_screen.{cpp,h}`,
`tessel_copy_active_framebuffer` in `src/text_render.cpp`, shown after pressing
Play / Play Offline), the merged version-compat
LWJGL 3.2.2 legacy support above, `-Dminecraft.launcher.version=1.07`, and the
`.tessel-installed` completion marker with legacy-layout size-check migration
(a version only counts as installed after all required files verify and the
marker is written atomically).

New in 1.06: package also bundles the Orbis OpenJDK 25 runtime + jdkpatch as
`assets/jre-runtime.bundle` (generated with `tools/make_runtime_bundle.py` from
the deployed runtime/jdkpatch; staged locally, gitignored). `src/runtime_sync.cpp`
extracts it to `/data/tessel/jre/25` and `/data/tessel/jdkpatch` on first launch
or version change, and creates `/data/tessel/jvm_extra.txt` if missing. Pressing
Play / Play Offline with an uninstalled active version now auto-downloads
`client.jar`, runs the normal verified install job, then launches automatically;
finishing any install also makes that version's profile active. Fresh install
`.pkg` -> launch -> press Play Offline downloads MC 26.4.1 from Mojang and starts
it without manual runtime/PRX setup (online Play still requires account/sign-in).

New in 1.05: the package now bundles the owned native PRX shims (`assets/lib*.so*`)
and the launcher copies/updates them into `/data/tessel/natives/` on first launch
or package-version change via `src/natives_sync.cpp` (stamp
`.tessel_natives_version`), so installing the `.pkg` gives the same native stack
without separate PRX uploads; the Versions page hides snapshot entries by default.
Build note: deployed PRXs are staged locally under `assets/` (gitignored) before
`make` packages them.

New in 1.04: Settings -> Report a bug opens the GitHub new-issue page in the PS4
web browser; editing existing Minecraft text fields now opens the PS4 IME
prefilled with the current field text (captured via synthetic Ctrl+A/C copy into
the shim clipboard) so backspace/editing works and confirming replaces the old
selection; empty fields stay empty. Vulkan WSI now calls `sceGnmSubmitDone()`
once per present by default (after the GPU-idle wait; `ORBIS_SUBMIT_DONE=0` is a
debug opt-out) because the PS4 driver expects it from a GPU-using app and without
it closing from the PS button could end in CE-34878-0.

New in 1.03: left-stick scrolling sampled once per UI frame (no queued double
moves/random skips), chat IME confirm with R2 now also sends Enter so Minecraft
sends the message and closes its chat box, and Settings -> Diagnostic logging
(`/data/tessel/diagnostics.cfg`) toggles verbose `vk_shim.log`/`mesa.log`/`sdl.log`
off by default (libvulkan/libSDL3 read the cfg at startup; Mesa uses `MESA_LOG=null`
and `/dev/null` when disabled). Also includes profiles, Controls, offline rename,
clean cursor and all 1.02 features: clean exit via
`sceSystemServiceLoadExec("exit", NULL)` after the game returns instead of
idling/JVM `System.exit(-8)`, controller mapping aligned with the PS4 console
layout (see README), Settings -> Controls persisted in `/data/tessel/controls.cfg`,
faster time-based D-pad hold repeat, 26.4.1 target, launcher Profiles page
(`/data/tessel/launch_profiles.cfg`) selecting the version used by Play / Play
Offline, version-aware classpath selection from each version JSON, Accounts ->
Rename offline account using the PS4 system IME dialog, and a smooth anti-aliased
software cursor (white arrow, dark outline, soft shadow).
Profiles are auto-added for installed versions under `/data/tessel/versions/`;
non-default profiles use separate `/data/tessel/games/<name>` folders. Launching
older versions such as 1.16.5 still depends on Orbis JDK 25 and the PS4 native PRX
stack being compatible with that client (the first legacy 3.2.2 native set is
merged on `main`; 1.16.5 menu/world tested via direct native uploads, native
fixes and bundled 1.08 legacy set hardware-confirmed).

## Round 3 (released in 1.10, hardware-confirmed)

Implemented on branch `round3`, fast-forward merged into `main`, and released as
**v1.10** at launcher/package version **1.10**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` (also at
`/data/pkg/`) and bundles the rebuilt round-3 native PRXs from `assets/`. It is
hardware-confirmed on PS4, including the audio/launcher fixes found during
testing. The package hash can differ between rebuilds of the same source
because of PKG container metadata; the released file is the hardware-tested
build.

- **Fabric profile install**: `src/fabric_codec.{cpp,h}` (host-testable) parses
  Fabric Meta `/v2/versions/loader/<mc>` (stable loader preference), loader
  profile JSON, Maven coordinate paths and `.sha1` sidecars, and validates every
  library URL against the strict Fabric/Mojang HTTPS allowlist
  (`meta.fabricmc.net`, `maven.fabricmc.net` + existing Mojang hosts, no
  redirects/ports/userinfo). `src/fabric.{cpp,h}` runs the install on an
  `AsyncJob` worker: fetches loader list + profile JSON, downloads libraries
  with SHA-1/size verification (using the Maven `.sha1` sidecar when profile
  JSON omits hash/size), stores metadata/libs under
  `/data/tessel/fabric/<mc>/<loader>/`, creates `<profile_game_dir>/mods`, and
  `main.cpp` upserts/selects the `Fabric <mc>` profile (loader=`fabric`,
  `fabric_loader=<version>`). Auto-installs the vanilla base version first if
  missing; Play on a Fabric profile auto-completes missing Fabric files; launch
  uses Fabric profile `mainClass` + jvm args over the vanilla classpath. No
  loader/mods are bundled and no mods are downloaded; mods are user-supplied in
  the profile `mods/` folder. Host tests: `tests/fabric_codec_test.cpp`,
  `tests/http_policy_test.cpp` (Fabric allowlist), `tests/profiles_test.cpp`,
  `tests/mc_launch_test.cpp`.
- **Per-profile settings, rename/delete, screenshot viewer**:
  `src/profiles.{cpp,h}`/`src/profile_jvm.h` add per-profile `ram_mb` (512–1536,
  default 768; 1024 in 1.14 fresh installs OOM'd and was reverted; UI cycles presets 512/768/1024/1280/1536) and validated extra
  `jvm_args` (<=8 tokens, <=63 chars, reserved heap/classpath/library/OS/module
  flags rejected), persisted as `ram=<name>|<mb>` / `jvm_args=<name>|<args>` in
  `/data/tessel/launch_profiles.cfg` (old 2/4-field lines remain compatible).
  `mc_launch_spec` substitutes `-Xmx<ram>M` and inserts extra options before
  required options. Profiles UI detail page supports set-active, RAM, JVM args
  via PS4 IME, rename (validated; safely moves the game folder, refuses to merge
  into an existing folder), delete (confirm; removes config only, keeps
  worlds/saves/mods/screenshots, cannot delete last profile, writes `noauto=`
  tombstone so installed-version sync does not re-add until explicit upsert),
  and Screenshots. `src/screenshots.{cpp,h}` lists up to 64 regular `*.png`
  files under `<game_dir>/screenshots` (timestamp filenames descending, ignores
  symlinks/non-files, never uses `st_mtime`), validates direct child names and
  bounds (4096 px side, 3840x2160 pixels, 32 MiB), and aspect-fits preview;
  `src/screenshot_image.{cpp,h}` decodes PNG on a worker for the list preview
  and fullscreen Cross view (D-pad/stick switches). Host tests:
  `tests/profiles_test.cpp`, `tests/mc_launch_test.cpp`,
  `tests/screenshots_test.cpp`.
- **Background SHA-1 install integrity**: `src/mc_install.{cpp,h}` streams every
  managed file (libraries, asset index, assets, log config, client.jar) through
  SHA-1 + exact size. Markers (`.tessel-installed`) are written only after a
  full pass; `mc_install_verify_start` runs full re-verification of marker-valid
  active profiles on an `AsyncJob` worker at launcher start (fail removes marker
  only if no marker epoch/install superseded it, clears session migration cache
  so next Play repairs), and verifies/marks missing-marker legacy layouts only
  on pass; corrupt markers are reported, never trusted/repaired. UI fast path
  `mc_install_version_installed` checks marker only; download retry replaces a
  corrupt `.part`/destination once on SHA-1 mismatch. Host tests:
  `tests/install_marker_test.cpp` covers marker format/corrupt/odd IDs, legacy
  migration, SHA-1 tamper per file kind, background pass/tamper/cancel/epoch
  safety/stop, profiles fast path and download retry.
- **Native TLS/contract/diagnostics parity**: `native/src/orbis_tls.c` expands to
  128 TLS slots (16 KiB blocks), observes thread exit via an Orbis pthread key
  destructor with a generation token (late destructor cannot free a reused
  slot), tolerates key-create/set failure (slot lasts thread lifetime), and
  clamps offsets >= 16 KiB to 0. `native/src/orbis_contract.c` enables musl
  thread locks from an init-array constructor using named constant
  `TESSEL_MUSL_LIBC_THREADS_MINUS_1_OFFSET = 0x0c`; `tests/musl_libc_abi.py`
  verifies OpenOrbis `libc.a` `__libc` size 0x70 and `__lock`'s PC32 relocation
  target 0x0c (skips cleanly without toolchain/host binutils). `tessel_diag.h`
  now matches launcher `diagnostics_load` within the 511-byte read window:
  `verbose_logs`/`enabled` keys, trimmed key/value, exact case-insensitive
  `1/on/true/yes`, last recognized line wins, 255-byte `fgets` chunking.
  `tests/native_diag_test.cpp` + `tests/diagnostics_test.cpp` cover parity and
  launcher-saved files. Rebuilt PRXs are staged in `assets/` and bundled in the
  1.10 release; hardware-confirmed on PS4.
- **OpenAL 3D/API fixes**: `native/src/openal_fake.c` adds stereo panning for
  mono spatialized sources (center unity; `AL_NONE`/relative/stereo unchanged),
  cone attenuation (`AL_DIRECTION`, `AL_CONE_INNER_ANGLE`, `AL_CONE_OUTER_ANGLE`,
  `AL_CONE_OUTER_GAIN`), per-source/global distance models
  (`AL_EXT_source_distance_model`, `AL_EXT_LINEAR_DISTANCE`,
  `alDistanceModel`/`alSourcei(AL_DISTANCE_MODEL)`), scalar/vector setters and
  getters (`alSourcefv`, `alGetSource3i`, listener position/3f),
  `alSpeedOfSound`, and stricter validation/error codes; `alGetListener*`
  round-trips. OpenAL host self-check (`-DOPENAL_HOST_TEST`) covers resampling,
  queue/processed/unqueue, deferred delete, linear/inverse attenuation, panning,
  listener rotation/relative sources, stereo bypass, cone, HRTF, API getters and
  error sticky-first. The 1.10 mixer also fixes `sceAudioOutOutput` success-return
  pacing (removing periodic 256-frame silent gaps/music clicks), initializes
  fresh sources as `AL_INITIAL` so the first block/disk sound is not dropped,
  and adds `ALC_SOFT_HRTF` binaural rendering (ITD, head-shadow ILD/low-pass,
  front/back/elevation cue) for Minecraft's **Directional Audio** option. PS4
  audio hardware-confirmed.
- **CI/version tooling**: `.github/workflows/host-tests.yml` runs on push, pull
  request and manual dispatch with read-only `contents` permission, concurrency
  cancel, `ubuntu-latest`, 15-minute timeout, ensures clang/clang++ then runs
  `make test` and `python3 tools/check_version.py` (call `make check-version`
  locally). `tools/check_version.py` checks Makefile `VERSION` against
  `src/mc_launch.cpp`/`src/launcher_ui.h` fallbacks, `tests/mc_launch_test.cpp`
  expectation, and explicit current-version markers in `README.md`,
  `HANDOFF.md`, `native/README.md`; historical 1.08/1.09 notes are ignored.
  `tests/version_check_test.py` covers valid tree, per-site mutation failures,
  malformed/missing files and workflow text/schema sanity.

## Round 4 (released in 1.11, hardware-confirmed)

Merged into `main` at launcher/package version **1.11**. All Round 4 features
are covered by `make test` and `make check-version`, hardware-confirmed on PS4
and released as **v1.11**. The release package is
`IV0000-TESS00001_00-TESSEL0000000000.pkg` with SHA-256
`906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26` (also uploaded
to `/data/pkg/`). Round 4 makes **no native PRX source changes**, so no PRX
rebuild/relink is required; the staged 1.10 native PRX set is reused unchanged.
The package version bump changes the native-sync stamp, so the staged `assets/`
PRXs (and runtime bundle) must still be present when the 1.11 package is built.
Package hashes can differ between rebuilds of the same source because of PKG
container metadata; the released file is the hardware-tested build (a fresh
build from the same commit was extracted and verified byte-identical to the
released package across all 27 files).

- **Redacted crash report viewer**: `src/crash_report.{cpp,h}` (host-testable)
  reads only the selected profile's `<game_dir>/logs/latest.log` and newest
  direct regular `crash-reports/*.txt` file (timestamp/lexical descending; no
  `st_mtime`; symlinks/non-regular entries rejected). It bounds input/output
  (256 KiB latest-log tail, 512 KiB report, 240 lines at 200 chars,
  17 visible lines), strips ANSI/control/tab characters, and redacts
  token/secret/account-pattern values plus literal active profile name/ID; it
  never reads `account.json`, `settings.cfg`, `launcher.log` or `java.log`.
  `src/main.cpp` maintains an atomic 0644 launch marker at
  `/data/tessel/last_launch.cfg` (`CRASH_LAUNCH_STARTED`/`FAILED`, profile,
  version, game dir, previous crash filename, redacted error; no secrets/account
  data). The marker survives the fresh-process relaunch, is consumed on the next
  launcher start, and is cleared after a clean Minecraft return. **Settings →
  Crash report** shows the summary (D-pad/stick scroll, Cross opens GitHub bug
  report, Circle back); it auto-opens after a launch failure or when the previous
  launch left crash evidence. Crash-evidence scanning ignores known benign
  1.16.5 LWJGL 3.2.2/JDK 25 warning lines and INFO/WARN log lines carrying
  handled exception text (such as Realms notification auth failures, OSHI/JNA
  hardware-info warnings, offline auth 401 warnings and the FreeBSD narrator
  warning blocks), so a normal shutdown-hook relaunch does not trigger a false
  crash page. Host tests:
  `tests/crash_report_test.cpp`.
- **Background world manager and backups**: `src/world_level.{cpp,h}` provides
  a bounded gzip-NBT parser for `level.dat` (`LevelName` and `LastPlayed`, 1 MiB
  input / 256 KiB output caps, no symlink following).
  `src/worlds.{cpp,h}` lists direct child world directories under
  `<game_dir>/saves` (up to 64, newest first, seek-based sizes, corrupt metadata
  falls back to folder name), validates traversal/symlink cases, and implements
  timestamped backup/restore/delete: backups live under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/{world,manifest.txt}` with
  URL-encoded manifest values (world folder, profile, display name, created
  timestamp, size); same-second collisions get a numeric suffix; backup/create
  restore use staging folders and clean them on failure/cancel; restore
  verifies the manifest matches the world, refuses symlink world paths and
  restores the old folder on failure; delete recursively removes a world
  without following symlinks and never touches backups. A 64 MiB reserve is
  added to the required free space. `src/disk_space.{cpp,h}` implements the
  raw PS4 free-space probe (`fstatfs` 397, `getfsstat` 395, `statfs` 396
  syscall instructions and pure 472-byte FreeBSD-9 statfs parser: `f_bsize`
  @16, `f_blocks` @32, `f_bavail` @48) because OpenOrbis libc
  statvfs/statfs/`syscall()` are unusable; host tests use POSIX `statvfs`.
  Unknown free space warns but still permits an ENOSPC-safe staged copy.
  `src/world_manager.{cpp,h}` runs scans/backup/restore/delete on one background
  `AsyncJob` with mutex-protected progress/result snapshots, cooperative cancel
  and `world_manager_stop()` before launch/teardown; PS4 worker stacks are
  ~64 KiB, so backup copy buffers and large result lists are heap-allocated
  (a 64 KiB stack copy buffer crashed CE-34878-0 on the first copied file);
  `main.cpp` adds
  **Profiles → profile → Worlds** with world detail/options, backup list,
  restore confirmation and delete confirmation. Host tests:
  `tests/world_level_test.cpp`, `tests/worlds_test.cpp`,
  `tests/world_manager_test.cpp`.
- **Resource pack manager**: `src/resource_packs.{cpp,h}` (host-testable) lists
  local direct children of `<game_dir>/resourcepacks` (up to 64 folders with a
  regular `pack.mcmeta` or regular lowercase `*.zip`; symlinks, non-regular
  entries, dot files and uppercase `.ZIP` skipped; sorted). Enabled flags come
  from the effective (last) `resourcePacks:` line in the profile's
  `options.txt` (canonical `file/<name>` and legacy bare ids). Toggling a pack
  validates direct-child names, preserves unknown/duplicate lines, line endings
  (LF/CRLF) and final-newline state byte-for-byte, rewrites only the last
  `resourcePacks:` line, refuses malformed JSON, oversized (>4 MiB) or symlinked
  `options.txt`, creates a missing file on enable with a `["vanilla"]` baseline,
  and atomically copies the previous file to `options.txt.bak` before an actual
  change (no-op toggles do not rewrite/rotate the backup). Never downloads or
  bundles packs and never touches reserved built-in ids such as `vanilla`.
  **Profiles → profile → Resource packs** toggles packs with Cross; changes apply
  next launch. Host tests: `tests/resource_packs_test.cpp`.
- **Profile play stats and allowlisted settings backup**: profiles now carry
  `last_played` (Unix UTC seconds, 0 = never) and `play_count` (saturating at
  1,000,000,000 / year-9999 timestamp); `profiles_record_launch()` increments
  the counter when handing off to the JVM after all fallible profile/account/
  install checks, and `launch_profiles.cfg` persists
  `play_count=<name>|<n>` / `last_played=<name>|<seconds>`; profile detail shows
  last played and play count. `src/settings_backup.{cpp,h}` defines a single
  allowlisted file `/data/tessel/settings_backup.cfg` (`tessel_settings=1`,
  64 KiB text / 512-byte line caps, atomic 0644 write) containing only controls,
  diagnostics and launch profiles (RAM, JVM args, Fabric fields, play stats,
  tombstones). It never serializes account data, tokens, `client_id`/
  `settings.cfg`, the offline profile or arbitrary runtime files; unknown keys
  are ignored on decode/not re-exported, malformed/duplicate/missing-header
  files are rejected. **Settings → Back up settings → Export/Import settings**
  validates before applying; import requires **Import and overwrite settings?**
  confirmation and rewrites `controls.cfg`/`diagnostics.cfg`/
  `launch_profiles.cfg` via their atomic savers, rolling back earlier files if
  a later save fails. Game folders, worlds, screenshots, mods and account files
  are not touched. Host tests: `tests/profiles_test.cpp` (play stats),
  `tests/settings_backup_test.cpp`.
- **Optional Fabric API installer**: `src/fabric_codec.{cpp,h}` adds Fabric API
  version validation/picking (highest numeric version with exact `+<mc>`
  suffix), Maven URLs/filename rules and `.sha1` sidecar parsing, all restricted
  to the official `maven.fabricmc.net`/existing Fabric HTTPS allowlist.
  `src/fabric_api.{cpp,h}` runs on an `AsyncJob`: fetches
  `https://maven.fabricmc.net/net/fabricmc/fabric-api/fabric-api/maven-metadata.xml`,
  downloads the jar and `.jar.sha1` sidecar from `maven.fabricmc.net` only,
  verifies SHA-1 and size caps, uses `.part` + atomic rename and fsyncs the
  parent directory into `<profile_game_dir>/mods/fabric-api-<version>.jar`.
  It requires a Fabric profile and confirmation (**Profiles → Fabric profile →
  Install Fabric API**), refuses conflicting other `fabric-api-*.jar` files,
  accepts an existing target only when its SHA-1 matches (otherwise reports
  without overwriting/deleting), and never downloads/deletes other user mods.
  Host tests: `tests/fabric_api_test.cpp`, with existing
  `tests/fabric_codec_test.cpp` and `tests/http_policy_test.cpp` covering the
  shared parser and allowlist paths.
- **Version compatibility sweep and validation fixes**: `src/mc_version.{cpp,h}`
  adds conservative `version_native_plan()`/`mc_native_plan_name()`;
  `main.cpp` selects `/data/tessel/natives-lwjgl/3.2.2` for exact LWJGL 3.2.2
  clients and logs the classification/fallback for other LWJGL families instead
  of silently pretending the modern SDL3 set is compatible.
  `profiles_valid_version()` now matches real manifest IDs (spaces and `+`
  allowed, leading/trailing spaces and `..` rejected) and Fabric loader values
  use `fabric_loader_version_valid()`. `tests/version_sweep_test.cpp` exercises
  real unmodified Mojang metadata fixtures in `tests/fixtures/version_sweep/`
  (a 57-entry manifest excerpt including 12 real space-containing IDs plus 21
  version JSONs from `rd-132211` to `26.4.1`, raw-bytes SHA-1 verified against
  the manifest, metadata only/no game jars/no network). Findings: `26.3`/`26.4`
  (LWJGL 3.4.x with `lwjgl-sdl`) classify as modern SDL3 natives; exact LWJGL
  `3.2.2` (`1.14.4`/`1.16.5` era) classifies as legacy 3.2.2; GLFW-based LWJGL 3
  (`1.13.2`/`1.14`/`1.14 Pre-Release 1`, `1.19.4`–`1.21.4`, `25w43a`,
  `26.1`/`26.2`) and LWJGL 2 (`1.7.10`/`1.12.2` and older) are explicitly
  unsupported categories (logged main-set fallback). Duplicate base-artifact
  counts and Linux native-artifact
  counts across releases are pinned. Verified scope at 1.11 remained 26.x
  modern SDL3 (hardware-confirmed 26.4.1/26.3) and the 1.16.5-era LWJGL 3.2.2
  legacy set (hardware-confirmed 1.16.5); other versions were outside verified
  scope. Round 5 below supersedes the main-set fallback with explicit refusal
  and adds hardware-confirmed GLFW sets (tested versions 1.13.2, 1.14.2,
  1.20.1, 1.20.4, 1.21.11), with exact supported/unsupported lists.
- **Tests/CI**: all new host tests are wired into the serial `Makefile` `test:`
  recipe (`crash_report_test.cpp`, `world_level_test.cpp`, `worlds_test.cpp`,
  `world_manager_test.cpp`, `resource_packs_test.cpp`,
  `settings_backup_test.cpp`, `fabric_api_test.cpp`,
  `version_sweep_test.cpp`; `profiles_test.cpp` extended for play stats and
  real-ID validation). `.github/workflows/host-tests.yml` is unchanged and
  still runs `make test` + `python3 tools/check_version.py`; no new CI
  dependencies were added. `make test` now runs all host test files (27 C++
  tests, 3 Python self-checks and `tests/musl_libc_abi.py`), the
  `OPENAL_HOST_TEST` self-check and `tools/check_version.py`.

## Round 5 (released in 1.12, hardware-confirmed)

Merged into `main` (commits `05d92fa`, `6554a84`, `12507f3`, `b6f99ef`,
`a9c3bce`, `385ff56`, `a337ae0`, `7ab80fc`, `4a288d8` and supporting
docs/tests/version-bump commits; `round5` was fast-forward merged and deleted)
at launcher/package version **1.12**. All Round 5 work is covered by
`make test` and `make check-version`, hardware-confirmed on PS4 and released as
**v1.12**. The release package is `IV0000-TESS00001_00-TESSEL0000000000.pkg`
with SHA-256 `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`
(also uploaded to `/data/pkg/`). Package hashes can differ between rebuilds of
the same source because of PKG container metadata; the released file is the
hardware-tested build (a fresh build from the same commit was extracted and
verified byte-identical to the released package across all 44 files).

- **GLFW native sets and version gating**: `src/mc_version.{cpp,h}`
  adds `McNativeClassification` / `version_native_classify()` (exact allowed
  Linux x86_64 `org.lwjgl:lwjgl` family + `lwjgl-glfw`/`lwjgl-sdl` windowing
  module), `mc_native_plan_supported()`, labels/set IDs, `mc_native_plan_dir()`
  and `mc_native_unsupported_status()`. Hardware-confirmed mappings stay
  unchanged: 26.4.1/26.3 modern LWJGL 3.4.x + `lwjgl-sdl` →
  `/data/tessel/natives`; exact LWJGL 3.2.2 (1.16.5/1.14.3–1.18.2 era) →
  `/data/tessel/natives-lwjgl/3.2.2`. New **hardware-confirmed** mappings
  (tested versions: 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11): LWJGL 3.1.6
  (1.13–1.13.2; tested 1.13.2) → `/data/tessel/natives-lwjgl/3.1.6`; 3.2.1
  (1.14–1.14.2; tested 1.14.2) → `3.2.1`; 3.3.1 (1.19–1.20.1; tested 1.20.1)
  → `3.3.1`; 3.3.2 (1.20.2–1.20.4; tested 1.20.4) → `3.3.2`; 3.3.3
  (1.20.5–1.21.11 and matching snapshots; tested 1.21.11) → `3.3.3`.
  `26.3-snapshot-4`
  (`3.4.1` + `lwjgl-sdl`) remains modern SDL. Unsupported: LWJGL 2 (1.12.2 and
  earlier), alpha/beta/early legacy metadata, old LWJGL 3.1.2 snapshots, LWJGL
  3.3.6 outlier (`25w43a`), LWJGL 3.4.1 GLFW (`26.1`, `26.2`,
  `26.3-snapshot-1`..`3`) and unknown/ambiguous families. `main.cpp` verifies
  the classified native set is present (`natives_set_ready`) and refuses
  Play/Play Offline, auto-install, Fabric-install checks and Versions installs
  with `Minecraft <id> is not supported yet (...)` or `... native files are
  missing - reinstall package`; planned refusals do not write launch markers,
  open the crash report, or increment `play_count`. `mc_download.cpp` refuses
  unsupported/missing-native versions after caching version JSON and before
  downloading `client.jar` (returns `MC_DOWNLOAD_UNSUPPORTED`/
  `MC_DOWNLOAD_MISSING_NATIVES`). Version-aware classpath construction omits
  LWJGL per-platform `*-natives-*.jar` entries so LWJGL 3.3+ loads the PS4 PRX
  from `org.lwjgl.librarypath` instead of extracting a Linux ELF into
  `/data/tessel/tmp/lwjgl` (found by 1.20.1 testing). `mc_launch.cpp` applies
  `preferredGraphicsBackend:"opengl"` for GLFW plans and keeps
  `"vulkan"` for modern SDL/legacy 3.2.2. `natives_sync.cpp` maps each set to
  its destination directory; GLFW sets are additive optional (skipped
  if their unique probe assets are absent; partial staging fails loudly) while
  modern/legacy remain required. When the native version stamp already matches,
  optional GLFW sets are content-verified (SHA-1) and repaired if a
  rebuilt package ships a same-version PRX hotfix; small shared PRXs
  (`libopenal.so`, `libGL.so.1`, `libjnidispatch.so`, `libfreetype.so`) are
  content-verified for required sets too (large modern/legacy PRXs remain
  stamp-skipped). Tests: `mc_version_test.cpp` (classification,
  directories, status text, ambiguous rules), `version_sweep_test.cpp`
  (fixtures extended with real unmodified `1.20.4` and `26.3-snapshot-1` JSONs
  — now 57 manifest entries, 23 version JSONs — plus edge cases),
  `mc_launch_test.cpp` (plan-aware backend), `natives_sync_test.cpp`
  (per-set sync/readiness/optional/partial/error paths).
- **What's new and profile colors**: `src/whats_new.{cpp,h}` adds compiled
  Round 5 notes (ASCII, `{VERSION}` substituted at runtime from `TESSEL_VERSION`;
  no hard-coded note version), bounded view/scroll helpers, numeric version
  parsing/comparison (`1.11` ↔ `1.12`), atomic 0644
  `/data/tessel/whats_new.cfg` (`last_seen_version=<version>`, max 256 bytes,
  regular/no-follow, symlink rejected, last valid line wins), prior-install
  detection from existing launcher state markers (`launch_profiles.cfg`,
  `controls.cfg`, `diagnostics.cfg`, `.tessel_runtime_version`,
  `natives/.tessel_natives_version`, `whats_new.cfg`) and show/seed/NONE
  decision table: upgrades/prior installs show once, fresh installs and
  downgrades seed silently. `main.cpp` auto-opens it after initialization unless
  the crash report opened first (then seen marker is left unwritten and shown on
  the next normal start); **Settings → What's new** reopens it; D-pad/stick
  scrolls, Cross/Circle closes. `whats_new.cfg` is intentionally excluded from
  settings backup. Profiles gain 8 accent colors (`PROFILE_COLOR_COUNT`:
  Blue default, Teal, Green, Amber, Orange, Pink, Purple, Gray) via
  `profiles_color_*`/`profiles_set_color`; **Profiles → profile → Profile
  color** cycles and persists non-default `color=<name>|<token>` lines in
  `launch_profiles.cfg` (old configs default Blue; rename/upsert preserve
  color). `settings_backup.cpp` allowlists `profile.color=<name>|<token>`
  (non-default only; malformed/unknown/invalid/duplicate profile errors
  rejected; old backups default Blue). UI adds colored dots in profile lists
  and detail headers and fixes the Settings panel dispatch bug (some selections
  showed the wrong panel). Tests: `whats_new_test.cpp`,
  `profiles_test.cpp` (palette/persistence/backward compatibility/rename/remove/
  invalid), `settings_backup_test.cpp` (`profile.color` allowlist/roundtrip/
  rejection).
- **World backup integrity and safety backups**: `src/worlds.{cpp,h}` upgrades
  backups to manifest v2 under
  `/data/tessel/backups/<YYYYMMDD-HHMMSS>[-NN]/{world,manifest.txt,files.sha1}`.
  `manifest.txt` records `version=2`, encoded world/display/profile, created
  timestamp, exact `bytes`/`files`, `tree_sha1` (SHA-1 of the sidecar bytes) and
  `origin=manual|safety-restore|safety-delete`. `files.sha1` has header
  `tessel-world-files=1` and sorted canonical URL-encoded relative paths with
  lines `<sha1> <size> <path>`, per-file SHA-1 and exact size (bounds: 65,536
  files, 16 MiB sidecar, 4 KiB manifest/line, 1024-byte raw relative path as
  defined in `worlds.h`); manifest counts/tree hash must match the sidecar.
  Restore validates sidecar/manifest structure, rejects
  tampered/missing/truncated/symlinked/traversal entries or mismatched world
  before touching the saved world, stages a copy with streaming SHA-1/size
  verification (`compare_manifest_entries`), creates an automatic hashed safety
  backup of an existing target world (`origin=safety-restore`), then swaps the
  folder and restores the old folder on swap failure. Delete first creates an
  automatic hashed safety backup (`origin=safety-delete`); if safety backup
  fails or is cancelled, delete/restore aborts and the world remains intact.
  Restoring into a missing world creates no safety backup. Legacy v1 backups
  (no hashes) remain listed as legacy and restorable unverified with warning
  (`*legacy_unverified_out`; UI/status notes); v2 backups require structural
  sidecar validity to be listed/restored. `world_manager` passes profile and
  backup root, reports stages via `WorldJobStatus.stage` and progress messages
  (measure/copy/verify/safety/swap/delete), and keeps buffers/recursion
  heap-safe for PS4 ~64 KiB worker stacks. UI shows integrity status, safety
  origin, stage titles, and safety backup IDs/warnings in completion/cancel
  messages; backups and safety backups are never deleted by restore/delete
  cleanup. Tests: `worlds_test.cpp` and `world_manager_test.cpp` cover v2
  manifest/sidecar/hash/tamper/symlink/traversal/missing-sidecar, legacy v1
  warning, safety backup creation/failure/low-space/cancel, restore missing
  target, delete safety ordering, suffix collisions and manager stages/messages.
- **Native shim additions (guarded)**: `native/src/glfw_shim.c` adds
  `TESSEL_GLFW_EXTENDED` API surface for GLFW 3.3+/3.4 (`glfwInitAllocator`,
  `glfwInitVulkanLoader`, `glfwGetCocoaWindow`, title storage/query,
  `GLFW_NO_API` handling, version 3.4.0) used only for
  `assets/libglfw340.so`; `native/src/tinyfd_shim.c` adds `TESSEL_TINYFD_33`
  global getter/setter JNI entries used only for
  `assets/liblwjgl_tinyfd33.so`. `native/src/lwjgl316_threadlocal.c` is an
  owned replacement for LWJGL 3.1.6's JVMTI-dependent ThreadLocalUtil JNI
  methods, compiled only into `assets/liblwjgl316.so`; PS4 testing of 1.13.2
  found `jvmti` NULL on the Orbis JDK (SIGSEGV during GL capability setup) and
  the replacement copies the JNI function table using GetVersion-derived
  sizing like LWJGL 3.2.1+ instead of touching JVMTI. Legacy `libglfw322.so`
  and `liblwjgl_tinyfd322.so` are untouched. 17 new PRXs are staged flat in
  `assets/` (hashes below); existing 1.10/1.11 PRX hashes remain unchanged
  except the rebuilt shared `libopenal.so` (hash below).
  `THIRD_PARTY_NOTICES.md` records LWJGL 3.1.6/3.2.1/3.3.1–3.3.3, dyncall and
  GLFW 3.3/3.4 ABI notices plus the owned ThreadLocalUtil replacement.
- **PS4 testing fixes in the 1.12 release**:
  - `src/crash_report.cpp` now skips timestamped handled multiline warning
    blocks whose stack continuation lines previously looked like crash
    evidence (JNA/OSHI hardware-info warnings, offline auth 401 `Failed to
    verify authentication` / `Failed to fetch user properties`, Realms
    connection warnings, `Failed retrieving storage space for ...`, the
    FreeBSD narrator warning and LWJGL version warnings), so normal exits on
    1.20.1/1.20.4/1.21.11 no longer open a false crash page. Real uncaught
    crashes after those blocks are still detected; regression fixtures in
    `tests/crash_report_test.cpp` cover the 1.20.1/1.20.4/1.21.11 logs.
  - `native/src/openal_fake.c` runs the software mixer thread at
    `ORBIS_KERNEL_PRIO_FIFO_HIGHEST` so the 512-frame/48 kHz `sceAudioOut`
    pacing is not starved during heavy render/GC frames (fixing audio
    distortion/crackle when FPS drops on all versions). `assets/libopenal.so`
    was rebuilt from the same Orbis recipe
    (SHA-256 `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877`)
    and is staged; this shared PRX change is hardware-confirmed on PS4.
- **Tests/CI/docs**: `Makefile` `test:` includes `whats_new_test.cpp` and all
  Round 5 extensions; `.github/workflows/host-tests.yml` remains unchanged
  (`make test` + `python3 tools/check_version.py`); version bumped atomically
  to **1.12** across Makefile, fallbacks, `tests/mc_launch_test.cpp`, docs and
  `tests/version_check_test.py`. README/HANDOFF/native README document the
  1.12 release status, exact confirmed/unsupported version list and the staged
  PRX hashes. All Round 5 behavior is hardware-confirmed on PS4 in the 1.12
  release.

## Round 6 (released in 1.13, hardware-confirmed)

Round 6 is merged into `main` at launcher/package version **1.13**,
hardware-confirmed on PS4 and released as **v1.13** (release package SHA-256
`7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`). It rebuilt
`assets/libSDL3.so` for the menu text-field click probe and
`assets/libglfw322.so`/`assets/libglfw340.so` for the modern I-beam cursor
click trigger (`native/src/glfw_shim.c`); the other 1.12 staged GLFW/TinyFD/
modern/legacy PRXs, rebuilt shared `libopenal.so`, other assets and runtime
bundle are reused byte-identical. `main` now holds released/hardware-confirmed
**v1.13**.

Commits on the branch (plus this docs/test-package version-bump commit):

- `a934992` `native-sync: include freetype in GLFW 3.3.2 native set`: maps the
  existing `libfreetype.so` into `natives-lwjgl/3.3.2/` too (previously only
  3.3.3 had it), fixing missing freetype for LWJGL `3.3.2` snapshots such as
  `24w03a`..`24w14potato`; host test updated in `tests/natives_sync_test.cpp`.
- `055eebf` `launcher: label versions Confirmed, Experimental or Not supported`:
  single authoritative `MC_CONFIRMED_VERSIONS` in `src/mc_version.cpp` (`26.4.1`,
  `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`, `1.21.11`),
  manifest-only status estimate for entries without cached version JSON,
  `Confirmed`/`Experimental`/`Not supported yet` labels in the Versions list and
  detail, and one-line experimental launch warning in the Play panel/profile
  detail/loading screen/launch log+status; tests in `mc_version_test.cpp` and
  `version_sweep_test.cpp`.
- `e9ca335` `launcher: add background GitHub release update checker`:
  `src/update_checker.{cpp,h}`, `tests/update_checker_test.cpp`, dedicated
  `api.github.com` update allowlist in `http_policy` + tests, **Settings → Check
  for updates** and **Settings → Quiet startup check** (saved atomically as
  `quiet_check=0/1` in `/data/tessel/update_check.cfg`, excluded from settings
  backup), quiet startup check default on and silent offline, manual check
  notices with release URL, no download/install, no tokens/account data, TLS
  verification on, background via `AsyncJob`, Makefile object/test wiring.
- `d0cea06` `native: open PS4 IME from Touchpad in menus` + `7551a2f`
  `native: auto-open IME when clicking menu text fields` + `b2fc650`
  `native: open menu IME immediately after click probe` + `db17c05`
  `native: open IME on I-beam text-field click` + `a28a945`
  `native: fix I-beam cursor token encoding`: `sdl3_shim.c` handles legacy
  GLFW clients by scheduling a Ctrl+A/C probe on the menu/cursor Cross press
  (+30 ms) and reusing probe-captured text as IME prefill when an EditBox
  consumes the clipboard path. For modern GLFW clients (`26.1-snapshot-7`,
  which requests the standard I-beam cursor for editable EditBoxes via
  `glfwCreateStandardCursor`/`glfwSetCursor`), `glfw_shim.c` keeps shape-aware
  cursor tokens and opens the IME with `SDL_StartTextInput` immediately after
  Minecraft's synchronous click/focus callback when a Cross click is over an
  I-beam field in cursor mode. (The first I-beam build accidentally masked the
  token's upper shape bits so `ibeam` stayed 0; fixed with full-width
  `0x100000 + shape` tokens.) Clicking Add Server's address or a Create World
  name field therefore opens the PS4 IME automatically; Touchpad press remains
  a manual fallback (`[sdl] menu touchpad -> StartTextInput`), and in-world
  Touchpad/chat triggers are unchanged. `tests/native_ime_trigger_test.py`
  checks the source wiring and `tests/whats_new_test.cpp` asserts the notes
  mention Touchpad. Rebuilt `assets/libSDL3.so` (SHA-256
  `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`),
  `assets/libglfw322.so` (`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`)
  and `assets/libglfw340.so` (`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`)
  using existing Orbis recipes and staged them flat. `libSDL3.so` can be
  updated by direct FTP; `libglfw340.so` is part of the content-verified
  optional GLFW sets, so the updated 1.13 package must be reinstalled for the
  launcher to sync it into `/data/tessel/natives-lwjgl/3.3.x/libglfw.so`
  (direct FTP alone would be replaced by the old package asset on next launch).

Behavior details:

- **Update checker**: HTTPS GET only to
  `https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest`; response
  capped at 64 KiB, redirects disabled, TLS verification left on; parses
  `tag_name` and validates `html_url` as
  `https://github.com/MaCHeaMaRoBi/tessel/releases/tag/<tag>`; numeric version
  compare supports `major.minor[.patch]`. No account/tokens are sent and nothing
  is downloaded or installed. Quiet startup results: available update shows a
  one-line status notice with URL; up-to-date logs only; failures/cancellation
  are silent in the UI. Manual checks show checking/available/up-to-date/failed/
  cancelled and the release URL in the Settings page. The checker is stopped in
  `stop_all_background_jobs()` before launch/teardown.
- **Snapshots in Versions**: `Versions` hides snapshot entries by default
  (`filter_versions_for_ui` uses `mc_version_visible_for_ui`); **Square** on the
  Versions page toggles Show/Hide snapshots so snapshot entries such as
  `24w03a`/`24w14potato` can be selected, labeled Confirmed/Experimental as
  applicable with the launch warning for Experimental versions. Input queue
  tracks Square release/press edges (no behavior change elsewhere).
- **Version status**: `MC_CONFIRMED_VERSIONS` now has 15 hardware-confirmed IDs
  (`26.4.1`, `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`,
  `1.21.11`, `24w03a`, `1.20.5`, `1.18.2`, `1.19.4`, `1.14 Pre-Release 3`,
  `1.14.3-pre1`, `26.1-snapshot-7`); only those IDs are `Confirmed`. Other IDs
  mapping to a supported native family are `Experimental` with the warning
  `Experimental: Minecraft <id> is not hardware-confirmed on PS4.`;
  unsupported/unknown families are `Not supported yet`. Manifest-only
  estimation is conservative; cached version JSON classification remains
  authoritative on launch/install. Labels are informational and do not change
  native-set selection or existing refusal behavior.
- **Same-version native content verification**: `src/natives_sync.cpp` now
  verifies every mapped native file by size + SHA-1 on a same-version sync too
  (required modern/legacy sets and optional GLFW sets), instead of trusting the
  version stamp. Reinstalling the same-version 1.13 package therefore refreshes
  stale installed copies such as `/data/tessel/natives-lwjgl/3.2.2/libglfw.so`,
  and `tests/natives_sync_test.cpp` covers same-size content mismatches for
  modern, legacy 3.2.2 (including `libglfw.so`), and optional sets.
- **Fresh-profile options fix (1.18.2 hardware testing)**: missing
  `options.txt` previously made `mc_options_apply_perf()` return without
  creating the file, so the first launch used Minecraft defaults (12/12 chunks,
  Fancy, 120 FPS). 1.18.2 took 346,985 ms to prepare spawn and logged repeated
  `Can't keep up!` (up to 15.6 s / 312 ticks behind). The launcher now creates
  `/data/tessel/games/<profile>/options.txt` with `renderDistance:6`,
  `simulationDistance:5`, `maxFps:60`, Fancy visuals kept and plan-aware
  graphics backend when missing; `tests/mc_launch_test.cpp` covers it.
- **Default profile RAM changed to 1024M**: `PROFILE_RAM_DEFAULT` is now 1024
  MB (UI presets remain 512/768/1024/1280/1536). Existing profiles without an
  explicit `ram=` line use 1024 MB on next launch; profiles with an explicit
  `ram=` keep it. This increases direct-memory use by ~256 MB and needs PS4
  stability/OOM revalidation (not yet hardware-confirmed). **Reverted to 768M
  after fresh-console 1.14 OOM reports (issue #2).**
- **Menu IME for GLFW versions (PS4 testing)**: 1.14 Pre-Release 3,
  1.14.3-pre1 and 26.1-snapshot-7 log checks confirmed launches were clean, but
  menu text fields (Add Server, Create World name) did not open the PS4 IME.
  Legacy Minecraft GLFW clients have no `StartTextInput` call; only in-game
  chat/command keys triggered the shim. The first Touchpad-only fallback was
  not discoverable (26.1-snapshot-7 log had no menu touchpad trigger).
  `sdl3_shim.c` probes Ctrl+A/C 30 ms after a menu Cross press
  (`[sdl] menu click probe -> StartTextInput`), while `glfw_shim.c` detects
  modern GLFW I-beam cursor requests and opens the IME directly on the I-beam
  click (`[glfw] I-beam field click -> SDL_StartTextInput`). Touchpad remains
  a manual fallback; field prefill/confirm/Return behavior is preserved.
  In-world Touchpad stays `Tab`; no layout mapping changes. Rebuilt
  `assets/libSDL3.so` (SHA-256
  `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`),
  `assets/libglfw322.so` (`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`)
  and `assets/libglfw340.so` (`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`);
  other PRXs unchanged.
- **Prefilled redacted crash-report issue**: `src/crash_report.{cpp,h}` adds
  `crash_build_issue_url()`; **Settings → Crash report → Cross** opens a
  bounded `<= 1800`-byte GitHub new-issue URL with `title`/`body` prefilled
  from the viewer's redacted launch error, crash summary/log lines and
  Tessel/Minecraft versions; **Settings → Report a bug** opens the generic
  Tessel-version template. Fields are re-redacted and scrubbed of emails,
  IPv4 addresses and absolute paths; profile names/IDs, game dirs and log
  paths are omitted; title cap 110 bytes, 30 lines max/170 bytes each,
  UTF-8-safe percent-encoding; `launcher.log` logs only the base URL and
  length. Idea inspired by AliLauncher's CrashReport flow (MIT); independent
  code, no AliLauncher code copied. `tests/crash_report_test.cpp`
  (`test_issue_url`) covers caps/encoding/scrubbing/generic/UTF-8/small-buffer
  cases; `tests/whats_new_test.cpp` asserts the Round 6 note.
- **GLFW 3.3.2 freetype**: `GLFW_332_FILES` now includes
  `libfreetype.so` (shared, `verify_content=true`), using the existing staged
  1.12 `assets/libfreetype.so` (SHA-256
  `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061`);
  no PRX rebuild. `natives_set_ready()` requires it in the 3.3.2 set.

### 26.1/26.2 feasibility audit (Area 1 result)

- **Decision: no-go for Round 6; deferred to staged future work.**
- `26.1`/`26.2` require LWJGL `3.4.1` with the **GLFW** backend, which needs
  mandatory GLFW 3.4.1 IME/preedit ABI support and `GLFWVulkan` wrappers that
  the current GLFW shim/PRX set does not implement. Not a cheap mapping:
  estimated as a multi-step future round requiring GLFW 3.4.1 shim/PRX work
  (IME/preedit callbacks, GLFWVulkan/loader wrappers), new staged native PRXs
  and a `26.1` runtime audit (FFM/unsafe compatibility risk on the Orbis OpenJDK).
  Both stay `Not supported yet` (including `26.1-snapshot-8+`, `26w14a`,
  `26.2` and `26.3-snapshot-1`..`3`).
- `26.3` modern snapshots that add `lwjgl-tinyfd`/`lwjgl-spng` modules were
  flagged as native-set gaps (no staged modules for them). Do not claim them as
  supported/confirmed; they classify as `Experimental` (modern SDL family) with
  this known caveat — recommend not testing them as supported or flagging any
  failure. `26.4.1`/`26.3` remain the confirmed modern SDL3 set.

### Round 6 host tests and recommended PS4 checks

Host verification (run on `round6`):

- `make test`: green, including `tests/update_checker_test.cpp`,
  `tests/http_policy_test.cpp` (dedicated update allowlist/release URL),
  `tests/mc_version_test.cpp` + `tests/version_sweep_test.cpp` (confirmed list,
  status labels, manifest estimates, experimental warnings),
  `tests/natives_sync_test.cpp` (same-version content verification for modern,
  legacy 3.2.2 `libglfw.so`, optional sets and 3.3.2 freetype mapping),
  `tests/whats_new_test.cpp`
  (Round 6 test-package notes), `tests/crash_report_test.cpp`
  (`test_issue_url`: bounded prefilled redacted GitHub issue URL),
  `tests/native_ime_trigger_test.py` (menu click/Touchpad IME trigger and
  in-world Touchpad/chat triggers), and `tests/version_check_test.py` (new
  check that README's hardware-confirmed list matches
  `MC_CONFIRMED_VERSIONS`).
- `make check-version`: green (`Makefile VERSION = 1.13`; version fallbacks,
  test expectation, README/HANDOFF/native README markers and confirmed-list
  consistency all pass). `.github/workflows/host-tests.yml` unchanged.

Recommended PS4 test order for the 1.13 test package (hardware confirmation):

1. Menu IME on `26.1-snapshot-7`, `1.14 Pre-Release 3` / `1.14.3-pre1` (and
   other GLFW versions): **reinstall the updated 1.13 package** (required to
   update the content-verified optional `libglfw340.so`/`libglfw322.so` sets),
   then click Add Server Server Name/Address or Create World name (no Touchpad
   needed), confirm the PS4 system keyboard opens automatically with R2/Cross,
   and verify the edited text replaces the field while in-world Touchpad still
   toggles player list (`Tab`) and D-pad right still opens chat/IME. Check
   `glfw.log` for `[glfw] I-beam field click -> SDL_StartTextInput`, `sdl.log`
   for `[sdl] menu click probe -> StartTextInput` (older clients), and a clean
   IME result. Touchpad with a focused field is an optional fallback
   (`[sdl] menu touchpad -> StartTextInput`).
2. `24w03a` or `24w14potato` (LWJGL `3.3.2`): verify `libfreetype.so` is synced
   into `/data/tessel/natives-lwjgl/3.3.2/`, the Experimental warning shows, and
   the game starts/renders text without missing-freetype errors.
3. `1.20.5` / `1.20.6` (LWJGL `3.3.3`): freetype/family regression check; both
   are Experimental (not confirmed).
4. `1.18.2` (legacy `3.2.2`): legacy set regression check on the latest package
   with the fresh-profile `options.txt` fix and 1024 MB RAM default; verify
   spawn speed and no OOM.
5. `1.19.4` (LWJGL `3.3.1`): retest on the latest package with the
   fresh-profile options fix and 1024 MB RAM; verify speed/no OOM.
6. `1.14 Pre-Release 3` (LWJGL `3.1.6`): Experimental boundary check plus menu
   text-field click/Touchpad IME regression.
7. `1.14.3-pre1` boundary: `pre1` maps to `3.2.1`, `1.14.3-pre2`/`1.14.3` maps
   to legacy `3.2.2`; verify status/warning, launch mapping and menu
   click/Touchpad IME.
8. `26.1-snapshot-7` (LWJGL `3.3.3`): Experimental warning/launch check; do not
   test `26.1`/`26.2` releases as supported (must stay `Not supported yet`).
9. Note the `26.3` snapshot `lwjgl-tinyfd`/`lwjgl-spng` module gap above; do not
   record those snapshots as confirmed without staged modules.

UI/update-checker hardware checks (no network/tokens in logs):

- Versions page: labels under each entry match the 15-ID confirmed list and
  Experimental/Not supported classifications; version detail status line; Square
  toggles snapshots so `24w03a`/`24w14potato` etc. are reachable.
- Profile detail/Play panel/loading screen/log: one-line
  `Experimental: Minecraft <id> is not hardware-confirmed on PS4.` warning for
  Experimental versions only; confirmed versions have no warning.
- Settings → Check for updates: manual online check returns up-to-date or
  available + release URL; offline/failure shows the manual failure notice;
  repeated checks do not block UI; launch/teardown stops the worker cleanly.
- Settings → Quiet startup check: toggle persists `quiet_check=0/1` in
  `/data/tessel/update_check.cfg` (atomic 0644), default on, offline startup
  check stays silent; available update shows notice with URL.
- `26.1`/`26.2` remain refused with `Not supported yet`; profile play count/
  crash report/launch marker are not touched by a refusal.

## Round 7 (1.14 release, hardware-confirmed)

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

## Working state (releases through v1.17 hardware-confirmed)

- v1.17 is the latest released/hardware-confirmed package (Round 10 merged into
  `main`; `round10` deleted), SHA-256
  `be1c6385e36958b03aa49f8eb5525dfad8604c876441f9827df4d18f9649f543`
  (uploaded to `/data/pkg/`; exact copy at `.work/v1.17_release_new.pkg`);
  dark-green theme palette in the single file `src/tessel_theme.h`, QR codes
  for report-a-bug/settings bug reports and Microsoft device sign-in, no native
  PRX changes. Sodium + Iris shader rendering remains hardware-confirmed on
  26.1 only.
- v1.16 is the previous released/hardware-confirmed package (Round 9 merged into
  `main`; `round9` deleted), SHA-256
  `e385323bbe1d609b24ce7d4d62323081057d3df21533a204cfc0ccba3d97f5ce`
  (uploaded to `/data/pkg/`; exact copy at `.work/v1.16_release_new.pkg`);
  Sodium + Iris shader rendering hardware-confirmed on 26.1 only.
- v1.15 is the previous released/hardware-confirmed package (Round 8;
  `round8` deleted), SHA-256
  `b7a2daec1a27f9b5f23dfe46d9593e37a3cde4ffb1813eed6f172c7de9c41b11`
  (uploaded to `/data/pkg/`; exact copy at `.work/v1.15_release_new.pkg`).
- v1.14 is the previous released/hardware-confirmed package (Round 7), SHA-256
  `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`
  (uploaded to `/data/pkg/`; exact copy at `.work/v1.14_release_new.pkg`).
- v1.13 is the previous released/hardware-confirmed package (Round 6), SHA-256
  `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`.
- v1.12 (Round 5; SHA-256
  `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`) remains
  available for rollback.
- v1.11 (Round 4; SHA-256
  `906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26`) and
  v1.10/v1.09 remain available for rollback.
- Launcher UI (OpenOrbis Scene2D + FreeType, `src/launcher_ui.h` with
  `src/main.cpp` integration), controller navigation, logging, network test,
  version list, SHA-1/size-verified download/install of Minecraft 26.4 (67
  libraries, 5,404 assets, `client.jar`; current version target 26.4.1).
- Orbis OpenJDK 25 runtime at `/data/tessel/jre/25/`; `src/jvm_runner.cpp` loads
  `lib/server/libjvm.prx` and invokes `net.minecraft.client.main.Main` with JVM
  options/game args built by `src/mc_launch.cpp`.
- Full Play Offline and Play launch path works on hardware with the native PS4 PRX
  stack. `-Dos.name=FreeBSD` is required for LWJGL platform detection; the Orbis
  JDK's `jdk.net.ExtendedSocketOptions` checks for `"Orbis"`, so multiplayer/LAN
  discovery requires a minimal `jdk.net.BsdSocketOptions` patch class loaded via
  `--patch-module=jdk.net=/data/tessel/jdkpatch` in `/data/tessel/jvm_extra.txt`.
- Rebuilt 1.08 native PRX fixes are hardware-confirmed: SDL3, GL, OpenAL, LWJGL
  (modern + legacy 3.2.2), Vulkan, and JNA. The v1.08 package bundles these
  rebuilt binaries in `assets/` and syncs them on first launch/version change.
- Native RenderPearl Vulkan is working via RADV/Orbis (`libvulkan.so.1` PRX), VMA
  PRX and Mesa `wsi_orbis` zero-copy scan-out. In-world runs at the 60 FPS cap with
  Fancy visual toggles preserved; CPU load is roughly 1–1.5 cores in world vs 4–5
  on the old GL/zink path. `options.txt` profile keeps render distance 6,
  simulation distance 5, maxFps 60, Vsync, AO/clouds/leaves/fog/shadows/mipmaps.
- Software cursor visible in menus/world via `tessel_vk_cursor_state` exported from
  `libvulkan`'s WSI; cursor drawing into the scan-out image flushes touched cache
  lines (`clflush`/`sfence`) to prevent striped cursor rows.
- Default **PS4 IME on-screen keyboard** works in Minecraft text fields. Package
  `param.sfo` `ATTRIBUTE = 2` (`enter_button_cross`) makes the common dialog use
  **Cross = Enter/select, Circle = Back/cancel, R2 = confirm**. The user confirmed
  the keyboard works; the launcher's rebuilt package is uploaded to `/data/pkg/`.
- Redesigned launcher UI built and packaged in 1.09 (`make test`, PS4 build).
  Launcher text uses the owned alpha-blended FreeType renderer
  (`src/text_render.cpp`) instead of the stock `Scene2D::DrawText`, which ignored
  the background and rendered signed-char coverage values, producing
  dark/broken antialiased glyph edges.

## Active / known issues

- **26.3 OOM/VA crashes resolved on hardware (fixes committed in `89d1949`; shipped in 1.09)**:
  - Original new-world OOM: direct-memory exhaustion (`0x80020023`) because
    the JVM heap/class-space reservations fall back to full direct mappings.
    `src/mc_launch.cpp` originally passed `-Xmx768M` (now default `-Xmx1024M`),
    `-XX:CompressedClassSpaceSize=64m`, `-XX:ReservedCodeCacheSize=128m`,
    `-XX:MetaspaceSize=192m`. `-Xmx768M` + small class space left direct
    headroom; the 128m code cache leaves the process's ~448 MiB flexible
    mapping budget for metaspace growth and thread stacks. Hardware-confirmed
    with 26.3: new world loaded, crafting table placed, ~14 minutes in world
    and clean quit, no `hs_err_*`/crash report and no `0x80020023` failures.
  - `libvulkan` VA crash: at 1024 MiB arena, `orbis_query_memory()` reported
    the same 896 MiB RADV window as VRAM, visible VRAM and GTT; RADV sums
    visible+GTT on FUSION so VMA saw ~1792 MiB, filled the arena with blocks and
    starved RADV's 256 KiB shader arenas (`out of 32-bit VA for 262144
    bytes`). Fixed in external Mesa `ac_orbis_drm.c` to split the pool between
    VRAM/visible and GTT (sum = pool), added the pool-report and richer
    VA-failure logs, and gated a direct/flexible mapping census behind
    `ORBIS_MEM_CENSUS=1`. Rebuilt `libvulkan.prx`, staged it as
    `assets/libvulkan.so.1`, and uploaded it to
    `/data/tessel/natives/libvulkan.so.1` (SHA-256
    `be64a98e4076a31b09f554d7def7bbcf8c1d6025df6329ebde3ba007905e3d40`).
  - Direct-memory census on the stable run showed 4117/4608 MiB mapped and only
    ~18 MiB direct free at steady state. Largest mappings: 1024 MiB `libvulkan`
    arena, a second 1024 MiB arena split as 128 + 895 MiB (the embedded RADV
    copy inside `libSDL3.so`, initialized when Minecraft tried OpenGL first),
    and the 774 MiB Java heap. `options.txt` had
    `preferredGraphicsBackend:"opengl"` (the game also forces OpenGL after an
    unclean startup). Adding `preferredGraphicsBackend:"vulkan"` to
    `PERF_OPTIONS` in `src/mc_launch.cpp` avoids the OpenGL/SDL embedded-RADV
    arena and leaves ~1 GiB more direct headroom; the console
    `26.3/options.txt` was patched to `"vulkan"` manually. This option change is
    included and hardware-confirmed in 1.09.
  - On-console `/data/tessel/jvm_extra.txt` still carries the same optimised
    JVM flags; after the 1.09 package syncs it can be trimmed to just the
    `--patch-module` line.
- **Loading screen**: implemented for Play / Play Offline (`src/launcher_ui.h`
  `draw_loading`, `src/loading_screen.{cpp,h}`, `tessel_copy_active_framebuffer`
  in `src/text_render.cpp`): paints "tessel / Starting Minecraft..." into
  Scene2D, copies the 1080p frame into a single 8 MiB GARLIC scan-out buffer,
  destroys Scene2D to release its memory/video-out before the JVM, then releases
  the loading buffer from a watcher thread when `libSDL3.so` appears in the
  process module list (Minecraft display init). Included and hardware-confirmed
  in 1.09.
- **Exit button return-to-launcher (resolved in 1.09)**:
  TitleScreen Exit calls `Minecraft.stop()`; on 26.4.1/26.3 `Main.main`
  returns to `jvm_runner.cpp`, and `tessel_return_to_launcher_or_exit(jrc)`
  reloads a fresh Tessel process via
  `sceSystemServiceLoadExec("/app0/eboot.bin", NULL)` (3 attempts), then falls
  back to clean `"exit"` (5 attempts) and `_exit(0)`. 1.16.5 calls
  `System.exit(0)` inside `Minecraft.stop()`, so 1.09 also installs the JVM
  shutdown-hook relaunch above. The JVM's `ClientShutdownWatchdog` `System.exit(-8)`
  after ~15 s also requests relaunch through the same hook.
- **Launcher UI**: Round 4 added the Crash report, Worlds/backups, Resource
  packs, Install Fabric API and Back up settings pages; Round 5 adds the What's
  new page, profile colors, world hash/safety status/progress and unsupported-
  version refusal messages. All Round 5 UI behavior is hardware-confirmed on
  PS4 in the 1.12 release; layout/readability can still be refined in future
  releases.
- **Controller mapping**: Java Minecraft has no native gamepad API; current mapping
  is a shim translation (see README). User expressed unhappiness with controls;
  can be tuned (e.g. D-pad hotbar, sensitivity, menu navigation) if requested.
- **Sign-in**: online Play needs an Entra public client ID approved at
  <https://aka.ms/mce-reviewappid> if Minecraft Services returns 403
  `Invalid app registration`. Automatic token refresh is included and
  hardware-confirmed in 1.09.
- **Diagnostic logging**: verbose `sdl.log`, `mesa.log`, `vk_shim.log` and
  `gl.log` output is gated by `/data/tessel/diagnostics.cfg` (off by default).
  The 1.09 gate covers legacy `glfw.log`/`dlopen.log`/`openal.log`/`jit.log`
  with log modes 0644 and rebuilt PRXs bundled in `assets/`. The round-3
  parser parity gap (`enabled=` alias, last-line-wins, truthy prefix) is fixed
  in source and covered by `tests/native_diag_test.cpp`; rebuilt 1.10 PRXs are
  staged/bundled and hardware-confirmed on PS4.
- **1.13 release (Round 6; hardware-confirmed)**: Round 6 adds the background
  GitHub release update checker + `update_check.cfg`, version
  Confirmed/Experimental/Not supported labels with experimental launch warnings
  (single 15-ID `MC_CONFIRMED_VERSIONS` list), snapshot toggle, GLFW 3.3.2
  `libfreetype.so` mapping fix, same-version native content verification for
  all sets, menu text-field IME trigger, console performance options/1024 MB
  RAM defaults, prefilled crash-report issue URL and the user-friendly README.
  `26.1`/`26.2` releases stay Not supported yet after the GLFW 3.4.1 audit;
  `26.3` snapshots with unstaged `lwjgl-tinyfd`/`lwjgl-spng` stay a known
  Experimental caveat. Released as **v1.13** with package SHA-256
  `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`.
- **1.12 release (hardware-confirmed; historical)**: version 1.12 is bumped
  consistently in the Makefile/tests/docs and `make test` + `make check-version`
  pass on `main`. Includes What's new + `/data/tessel/whats_new.cfg`, profile
  colors + `profile.color=` backup, world backup v2 hashes/`files.sha1` +
  automatic safety backups + legacy v1 warning, explicit refusal for
  unsupported versions (LWJGL 2, alpha/beta/old 3.1.2, 3.3.6 `25w43a`, 3.4.1
  GLFW `26.1`/`26.2`/`26.3-snapshot-1`..`3`, unknown/ambiguous), and
  hardware-confirmed GLFW sets for 1.13.2 (3.1.6), 1.14.2 (3.2.1), 1.20.1
  (3.3.1), 1.20.4 (3.3.2) and 1.21.11 (3.3.3). 17 new PRXs plus the rebuilt
  high-priority shared `libopenal.so` are staged in `assets/` (hashes below);
  other existing 1.10/1.11 PRX hashes are unchanged. Hardware testing found and
  fixed: 1.13.2 SIGSEGV in stock 3.1.6 JVMTI-dependent ThreadLocalUtil
  (`a9c3bce`), 1.20.1 false crash page from handled OSHI/JNA/auth/narrator
  warning blocks (`a337ae0`), 1.20.4/1.21.11 false crash/error pages from
  handled user-properties/storage-space/Realms warning blocks (`7ab80fc`),
  1.20.1 LWJGL load failure from `*-natives-*.jar` Linux ELF extraction
  (`385ff56`), audio distortion when FPS drops via highest-priority OpenAL
  mixer thread (`4a288d8`), and same-version stale PRX updates via content
  verification (`5bda292`, `4a288d8`). Released as **v1.12** with package
  SHA-256
  `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`.
- **1.11 release (hardware-confirmed; historical)**: version 1.11 is bumped consistently in
  the Makefile/tests/docs and `make test` + `make check-version` pass on `main`.
  Features are the redacted crash report viewer + `/data/tessel/last_launch.cfg`,
  background world manager with backups under `/data/tessel/backups/` and raw
  PS4 free-space probe, per-profile resource pack manager with `options.txt.bak`,
  profile `last_played`/`play_count` + allowlisted
  `/data/tessel/settings_backup.cfg`, optional official Fabric API installer,
  and the real-metadata version compatibility sweep/profile validation fixes.
  Released as **v1.11** with package SHA-256
  `906d58ac6a5ed283c5151a8fa0dec948da809a32cb0d261b73cedba01fb0dc26`. Hardware
  testing found and fixed: stale glyph cache blanking launcher text on relaunch
  (`fb6b884`), OpenOrbis `lstat()` stub hiding worlds and other file checks
  (`8ec4851`), benign 1.16.5 LWJGL/Realms log noise opening a false crash page
  (`19aa882`), and a 64 KiB worker-stack copy buffer crashing world backup with
  `CE-34878-0` (`ce5dad6`). No native PRX changes.
- **1.10 release (hardware-confirmed; historical)**: version 1.10 in Makefile/tests/docs;
  released as **v1.10** with package SHA-256
  `1c7a013dab73ffc0dd580fcf0d63df5cb748091c4329966a82feaa84e37877b6` (also at
  `/data/pkg/`); bundles the rebuilt round-3 PRXs (TLS/contract/diagnostics +
  OpenAL 3D/HRTF/audio fixes and the rest of the rebuild set) in `assets/`.
  Hardware-confirmed on PS4: Fabric install/launch, per-profile RAM/JVM options,
  rename/delete/tombstone/game-folder moves, screenshot list/preview/fullscreen,
  background SHA-1 pass/tamper repair/legacy migration, diagnostics parity,
  OpenAL panning/cone/3D/HRTF, and the hardware-testing audio/launcher fixes
  (output pacing, first-source state, Fabric install-check stack use). Package
  hashes can differ between rebuilds of the same source because of PKG container
  metadata; the released file is the hardware-tested build.
- **1.09 release package (historical)**: version 1.09, SHA-256
  `abd3bf2916b6a82387f9bae8dccda4f2a9f515c7302d100255c065d9a4a034ba`, at
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg` and attached to GitHub
  release `v1.09`. It bundles the rebuilt/restaged native PRXs (SDL3, Vulkan,
  GL, modern/legacy LWJGL, OpenAL, GLFW, tinyfd), the Orbis OpenJDK runtime and
  the 1.16.5 shutdown-hook relaunch. Verified on console: all `/data/tessel/natives/`
  and `/data/tessel/natives-lwjgl/3.2.2/` files match the staged `assets/`
  hashes.
- The external `~/ps4/src/mesa-ps4` tree has local orbis/Wsi patches (including
  `src/vulkan/wsi/wsi_orbis.c`, `src/amd/common/ac_orbis_drm.c`, `src/util/xmlconfig.c`,
  etc.) separate from this repo; keep them in sync when relinking PRXs.

## Environment

- Repo: `~/Desktop/ps4mc2`.
- Host native build directory: `~/ps4/build-tessel` (objects/ELFs/PRXs; `sdl/`,
  `core/`, `sdl/inc/` host SDL3 headers).
- Toolchain: `~/ps4/OpenOrbis/PS4Toolchain`; orbis-compat:
  `~/ps4/src/orbis-compat` (prebuilt `build/`); Mesa PS4:
  `~/ps4/src/mesa-ps4` with `build-orbis/`; LWJGL 3.4.3 source:
  `~/ps4/src/lwjgl3`; OpenOrbis kit link script:
  `~/ps4/src/opk/cmake/orbis-tls.ld`.
- Local analysis extracts are in `.local/opencode` (gitignored); scratch work is
  in `.work` (gitignored; use this instead of `/tmp`).
- PS4 FTP: `<PS4_IP>:2121`, anonymous. Root is `/`; package dir
  `/data/pkg/IV0000-TESS00001_00-TESSEL0000000000.pkg`; runtime data
  `/data/tessel/`. Use `curl --ftp-create-dirs -T file ftp://...`. Do not change
  host network settings (`nmcli`) for this.
- Console install: Debug Settings → Game → Package Installer → source
  `hdd:/data/pkg/`, then launch TESSEL from home screen.
- Logs via FTP: `/data/tessel/launcher.log`, `sdl.log`, `mesa.log`, `java.log`,
  `vk_shim.log`, `dlopen.log`, `jvm-native.log`, `gc.log`,
  `game/logs/latest.log`. Modern and (after PRX rebuild) legacy native logs are
  gated off by default via `diagnostics.cfg`; log files use mode 0644. Runtime
  temp dirs under `/data/tessel/tmp*` are mode 0700; download partials use
  `.part` (validated resume; orphaned `.tmp` swept, `.part` kept).
- Bundled `assets/` native PRXs (staged locally, gitignored; the package
  syncs them to `/data/tessel/natives/`, the legacy directory and the
  GLFW directories on first launch or version change). **1.10
  release staged hashes (historical hardware-confirmed; these are the PRXs
  deployed on the console and bundled in the 1.10 package; Round 4/1.11 made no
  native PRX changes and the 1.12 release keeps all of these binaries
  byte-identical except the rebuilt shared `libopenal.so` listed under Round 5
  below):**
  - `assets/libSDL3.so` = `bec8ff9c06c288a8a610c90c45d2872f0b217ee991aae785cb66edfe9702323a`
  - `assets/libvulkan.so.1` = `3400c9445d874dcf4102c9e55b23c8fb5d9f98e8fa10d9e6819b78f977626682`
  - `assets/liblwjgl.so` = `ebbf8e247b71ed0d7dbcd9bcc54d776c2fd3549ad682ff0593b5e5cebc7f1900`
  - `assets/libopenal.so` = `e81a622e05c433991b721df270dc67107790d2ccc4ccafb05dda1d78ab1cd0cf` (historical 1.10/1.11; replaced in the 1.12 release by the rebuilt high-priority mixer below)
  - `assets/libGL.so.1` = `d5f4e59dc37f35ebd395a4842d6d87abbbf2f403cd899c5ddff471b69e53a00b`
  - `assets/libjnidispatch.so` = `27fd67ebdf31a3592d92736d30974578adc0e1bd79b78d40181994b97e65ce14`
  - `assets/libshaderc.so` = `1a3c40584e0c2012ade989d5ade85145574aeea36a854bdc05ab6d63d9ec3b9e`
  - legacy: `liblwjgl322.so` = `925bba84b2f43a8c54bcf60b38000293705f2907448e244289e680681425fe1f`,
    `libglfw322.so` = `cabcafa100c0f3f51a11ee98fbc1a046c5bb875029f11d9a9480d2da75eef008`,
    `liblwjgl_opengl322.so` = `aaab2a1f725df16ae83cf8e5af09062cf234bcc370ed5e57020841e44052eda3`,
    `liblwjgl_stb322.so` = `826173606092e1260b1365f91b5d53a33000694432f4727a00b5544530043bb1`,
    `liblwjgl_tinyfd322.so` = `47c9a9a0a5ef0a4cd6d35c90828db9987ba57f0b039ec96fa6fde44c3a9fb1bb`
  - unchanged in 1.12 (same staged files/hashes as 1.10/1.11):
    `assets/liblwjgl_opengl.so` = `81c08dcfa2ae668a76ef8a1f8a5b569597c4e98be0067582c84c607640025f13`,
    `assets/liblwjgl_stb.so` = `318a9103221b065acdc4c175fbf109033da57c1c9739aecef37b00db056e1428`,
    `assets/liblwjgl_vma.so` = `acf76acf8305db40f5f2ad049ef15c030f800189211692d6a8af011a4cb19998`,
    `assets/libfreetype.so` = `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061`,
    `assets/libspirv-cross.so` = `390d2321ca5eceeb28a0bf96fa7920c0fd7f70deb544656b33bb3bc2b73c3329`;
    the legacy 3.2.2 set and all other 1.10/1.11 assets above are unchanged
  - `/data/tessel/jdkpatch/jdk/net/BsdSocketOptions.class` = `583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`
  - `/data/tessel/jvm_extra.txt` contains `--patch-module=jdk.net=/data/tessel/jdkpatch`
  - **1.12 release staged hashes (Round 5 GLFW/TinyFD PRXs and rebuilt
    `libopenal.so`; hardware-confirmed on PS4; existing 1.10/1.11 PRXs above
    remain unchanged except rebuilt `libopenal.so`). Round 6 (released in 1.13)
    rebuilds `assets/libSDL3.so`, `assets/libglfw322.so` and
    `assets/libglfw340.so` for the menu text-field IME trigger and reuses these
    other staged files and hashes unchanged:**
    - `assets/libopenal.so` = `ce311979c548c59123eaa523f1922ab752ae46eef33b6105d523a13c7921c877`
    - `assets/liblwjgl316.so` = `a251dba53283121232386d6cfd465d4b7e9f96d6fb8c3ac43bbf03fb4149efed`
    - `assets/liblwjgl_opengl316.so` = `73eb3f7e53842875c00bf687c19d64a09ca085bf926d64386873a160efc4f7b8`
    - `assets/liblwjgl_stb316.so` = `817db9a6316a8a3c30c6e142dbea30766e756c497de39bd63168b558b38ce002`
    - `assets/liblwjgl321.so` = `830e90b489695fcdc5dc34c153859dcbc0a20dc00a429a70aa0c4c172e65824f`
    - `assets/liblwjgl_opengl321.so` = `d565d6e8c8e6d21aa626d35e1eb487dd7e4861e4f6c91f86ebe69c243775ca45`
    - `assets/liblwjgl_stb321.so` = `255f79a2406770dfdce78a134291a0d0f2380b65a7d20113e3992c8f5f154474`
    - `assets/liblwjgl331.so` = `702509d23060a891c20bab2cdde85641f5b31a5b4b3e3dbaf280b2ca86b1f98d`
    - `assets/liblwjgl_opengl331.so` = `aa53efe3c8594047a33348aaaa90264d542296a610de6439943e4ee751574978`
    - `assets/liblwjgl_stb331.so` = `40a4dacdbc8236987fdda7495eba3f1a35ee083796cb22dea678575f4ae6d227`
    - `assets/liblwjgl332.so` = `135142d7e7fcabfa8edc2778fb7c6afb167b3f99c7efc7bb3656529992d1ed53`
    - `assets/liblwjgl_opengl332.so` = `4029ffccbdd6b51635e96d12d864a6a9413ecc9c99ed200d1ac9f0477beac2d4`
    - `assets/liblwjgl_stb332.so` = `438d69de78b02a63b62d8201cdcd81d159024465354396df112f9fc75225b314`
    - `assets/liblwjgl333.so` = `6d4bbe74f2810fc16b723c6e064b22b160240875e993d463ecbdb0062d9f55ea`
    - `assets/liblwjgl_opengl333.so` = `85484fb07f6b87ba424d4ffe91b42e10929d7fb1d5df690cca836d6a23ae58f2`
    - `assets/liblwjgl_stb333.so` = `d5423fcfb86d4bb25dbb05f3fab7ddcb209fef8da49df123e45b32f2cd860fb1`
    - `assets/libglfw340.so` = `f8d09f667cd13086a64953dbc7bb4d25d52d86a124de7b2e582f298835c14601`
    - `assets/liblwjgl_tinyfd33.so` = `00e53a5fc99c93f260d13c1cdb65342eed0a9ac8c9d5a94c4580ce7fc2d716e2`
    - **Round 6 (released in 1.13; hardware-confirmed) rebuilt PRXs:**
      - `assets/libSDL3.so` = `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97` (replaces 1.12 `bec8ff...`)
      - `assets/libglfw322.so` = `0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06` (replaces 1.12 `cabcaf...`)
      - `assets/libglfw340.so` = `6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3` (replaces 1.12 `f8d09f...`)
    - **Round 7 (released in 1.14; hardware-confirmed) new staged PRXs:**
      - `assets/liblwjgl341.so` = `327d937e82c6be45fd6bd7109d679363cf75740a4478258b3cd40d03f53def26`
      - `assets/liblwjgl_opengl341.so` = `5b4acb5253aa5ed405d557ce4a5709cacb4b18916cb58ae7cf40efc0e9c2954e`
      - `assets/liblwjgl_stb341.so` = `a1e1151b3014fa09ff212e09cfa2bb36c51d350ff40d506eee7095abbfaf55fa`
      - `assets/libglfw341.so` = `1c0ed9ac7e939d670b8ca827f0f08f2a4dfd36352c98cd713b3a9a3eeccaf4bd`
      - `assets/libopenal341.so` = `da6153ec9a6353308358c72bffa1b25bb77db319294222f1b07cb2ef36765425`
      all other hashes above unchanged.

## Key technical facts

- Orbis PRX link recipe: link with `--script orbis-tls.ld`, `-Bsymbolic`,
  `--eh-frame-hdr`, `--no-rosegment`, `--allow-multiple-definition`; patch
  `R_X86_64_DTPMOD64` to `NONE` with `native/patch_tls_relocs.py` (which also
  rejects unsupported TLS relocations and rewrites atomically);
  `create-fself -in=x.elf -out=x.oelf --lib=x.prx` (remove stale outputs first;
  export `OO_PS4_TOOLCHAIN`).
- `native/src/orbis_tls.c` gives each thread a 16 KiB zeroed block for PRX TLS,
  128 recyclable slots keyed by Orbis thread id with pthread-key destructor +
  generation token (late destructors cannot free reused slots; fallback if key
  setup fails). Increase `TLS_BLOCK_SIZE` if Mesa PT_TLS exceeds it.
- `native/src/orbis_contract.c` enables musl locking in an init-array
  constructor by writing `__libc + 0x0c` (`threads_minus_1`); the named offset
  is checked against OpenOrbis `libc.a` by `tests/musl_libc_abi.py`.
- `libSDL3` build: compile `sdl3_shim.c` with
  `clang --target=x86_64-pc-freebsd12-elf --sysroot=$TC -fPIC -funwind-tables -O2`
  and include dirs `~/ps4/build-tessel/sdl/inc`, `~/ps4/src/mesa-ps4/include`,
  repo `orbis-compat/include`, `-isystem $TC/include`; `sdl_stubs.c` uses the same
  flags (-O0 matching existing object). Link script `.work/link_sdl.sh`
  (also copied logic in `native/README.md`) combines shim/stubs, `orbis_tls.o.new`,
  `orbis_contract.o`, compat `crtlib.o`, Mesa archives, `--whole-archive
  libvulkan_radeon.a`, and libs `-lc -lc++ -lc++abi -lkernel -lSceNet
  -lSceGnmDriver -lSceVideoOut -lScePad -lSceUserService -lSceImeDialog -lSceIme
  -lSceCommonDialog -lSceSysmodule -lSceSystemService`.
- `libvulkan` build: `.work/vkbuild/link_vulkan.sh` links
  `vkbuild/vulkan_shim.o`, `orbis_tls.o.new`, `orbis_contract.o`, `crtlib.o`, Mesa
  addrlib/amd_common/zlib/orbis-compat + `--whole-archive libvulkan_radeon.a`
  + Sce libs. `vulkan_shim.c` provides loader-style
  `vkEnumerateInstanceLayerProperties` (0 layers, `VK_SUCCESS`), enables Mesa logs,
  and wraps present/submit diagnostics.
- `libSDL3` shim reuses the already-loaded `libvulkan.so.1` module (found via
  `sceKernelGetModuleList`), resolves `vkGetInstanceProcAddr` and
  `tessel_vk_cursor_state`, and creates a headless surface via
  `vkCreateHeadlessSurfaceEXT`. LWJGL loads `libSDL3.so` etc. from
  `-Dorg.lwjgl.librarypath=/data/tessel/natives`.
- `wsi_orbis.c` (`~/ps4/src/mesa-ps4/src/vulkan/wsi/`): software cursor drawing
  into linear scanout image; `tessel_vk_cursor_state(x,y,visible)` exported from
  `libvulkan`; `orbis_draw_software_cursor` rasterises the anti-aliased
  white/outline/shadow arrow and `clflush`/`sfence`s its bounding box. The GL
  fallback in `native/src/sdl3_shim.c` matches the same vector shape with
  precomputed spans. If adding any CPU-drawn overlay to the scanout image,
  must flush cache lines before flip. `ac_orbis_drm.c` splits flattened DCB streams
  at packet boundaries into multiple 256-byte-aligned entries under Sony's
  `0x3ffffc` byte limit; staging slots 32 MiB × 4, private slice 128 MiB.
- `liblwjgl` dlopen glue: `native/src/lwjgl_glue.c` overrides
  `SharedLibraryUtil.getLibraryPath` with a handle/path registry and refcounted
  dlopen/dlclose, avoiding Orbis libc `dl_iterate_phdr(NULL auxv)` crashes.
- Orbis JDK child PRX contract: `orbis_set_debug_log`,
  `orbis_configure_runtime_v2`, `orbis_run_initializers` (from
  `native/src/orbis_contract.c`), plus `JNI_OnLoad` where applicable.
- SDL3 ABI matches host SDL3 3.4.22 headers in `~/ps4/build-tessel/sdl/inc`;
  `sdl_stubs.c` covers the full LWJGL SDL symbol set. OpenAL/FreeType/shaderc/
  spirv-cross/JNA PRXs are built in `~/ps4/build-tessel` using repo-local sources in
  `native/src` and host artifacts.
- JNA: `jnidispatch.c` returns JNA version `"7.0.4"`; `sizeof` table (ptr 8, long 8,
  wchar 4, size_t 8, bool 1, long double 16); `getLastError` etc.
- PS4 IME: `sceImeDialogInit` with `ORBIS_TYPE_BASIC_LATIN`,
  `ORBIS_BUTTON_LABEL_DEFAULT`, UTF-16 (`uint16_t` buffer cast to `wchar_t*`),
  centered at (960,540) `ORBIS_H_CENTER`/`ORBIS_V_CENTER`; `sceCommonDialogInitialize`,
  sysmodules `ORBIS_SYSMODULE_LIBIME`/`IME_DIALOG`; polled each frame from
  `SDL_PollEvent`/`SDL_PumpEvents`; waits for neutral controller before opening,
  hides software cursor while IME/pending; emits `SDL_EVENT_TEXT_INPUT` on
  `ORBIS_DIALOG_OK` and cancels cleanly on Circle. `SDL_StartTextInput` /
  `StopTextInput` / `TextInputActive` / `ScreenKeyboardShown` /
  `StartTextInputWithProperties` are implemented in `sdl3_shim.c` (removed from
  `sdl_stubs.c`). **Package `param.sfo ATTRIBUTE=2` is required for Cross=Enter
  in the common dialog; `0` fell back to Circle=Enter on this console despite
  `ENTER_BUTTON_ASSIGN=1`.** The system IME intercepts pad input (`0x80000000`
  Intercepted bit in `OrbisPadData.buttons`; normal button bits are masked while
  dialog is up).
- Round-6 host-testable seams: `src/mc_version.{cpp,h}`
  (`MC_CONFIRMED_VERSIONS`, manifest-only status estimate/labels and
  experimental warning), `src/update_checker.{cpp,h}` (GitHub latest-release
  JSON/URL/version parsing, allowlist request shape, `AsyncJob` worker states,
  `/data/tessel/update_check.cfg` load/save/cycle), `src/http_policy.{cpp,h}`
  (dedicated `api.github.com` release API allowlist + `github.com` release page
  URL validation), `src/natives_sync.cpp` (GLFW 3.3.2 freetype mapping) and
  `src/whats_new.cpp` (Round 6 test-package notes). `make test` adds
  `tests/update_checker_test.cpp`, extends `http_policy_test.cpp`,
  `mc_version_test.cpp`, `version_sweep_test.cpp`, `natives_sync_test.cpp` and
  `whats_new_test.cpp`, and `tools/check_version.py`/
  `tests/version_check_test.py` check the README hardware-confirmed list
  against `MC_CONFIRMED_VERSIONS`.
- Round-5 host-testable seams: `src/whats_new.{cpp,h}` (compiled notes with
  runtime version substitution, version compare/decision table, atomic
  `/data/tessel/whats_new.cfg` marker, prior-install detection),
  `src/mc_version.{cpp,h}` (`version_native_classify()`, plan support/labels/
  directories, unsupported status text), `src/natives_sync.{cpp,h}`
  (`natives_set_ready()`, additive GLFW set sync), `src/profiles.{cpp,h}`
  (profile color palette/validators/persistence), `src/settings_backup.cpp`
  (`profile.color`), `src/worlds.{cpp,h}` (v2 manifest/`files.sha1`/tree hash/
  verify/safety backups/legacy warning), `src/world_manager.cpp` (stages/
  safety messages), and `src/mc_launch.cpp` (plan-aware
  `preferredGraphicsBackend`). `make test` adds `tests/whats_new_test.cpp` and
  extends `tests/mc_version_test.cpp`, `tests/version_sweep_test.cpp`,
  `tests/natives_sync_test.cpp`, `tests/mc_launch_test.cpp`,
  `tests/profiles_test.cpp`, `tests/settings_backup_test.cpp`,
  `tests/worlds_test.cpp` and `tests/world_manager_test.cpp`; metadata fixtures
  now include unmodified `1.20.4.json` and `26.3-snapshot-1.json` (57 manifest
  entries, 23 version JSONs).
- Round-4 host-testable seams: `src/crash_report.{cpp,h}` (bounded log/crash
  reader, redaction, `/data/tessel/last_launch.cfg` marker),
  `src/world_level.{cpp,h}` (bounded gzip-NBT `level.dat` parser),
  `src/worlds.{cpp,h}` (listing/backup manifest/create/restore/delete helpers),
  `src/world_manager.{cpp,h}` (one background worker + snapshots),
  `src/disk_space.{cpp,h}` (pure 472-byte PS4 statfs parser/host query),
  `src/resource_packs.{cpp,h}` (pack list + line-preserving `options.txt`
  toggle/backup), `src/settings_backup.{cpp,h}` (allowlisted backup
  encode/decode/apply), `src/fabric_api.{cpp,h}` + `src/fabric_codec.{cpp,h}`
  (official Fabric API version/URL/sidecar validation),
  `src/mc_version.{cpp,h}` (`version_native_plan()`), and the real-metadata
  fixtures under `tests/fixtures/version_sweep/`. `make test` compiles/runs
  `tests/crash_report_test.cpp`, `tests/world_level_test.cpp`,
  `tests/worlds_test.cpp`, `tests/world_manager_test.cpp`,
  `tests/resource_packs_test.cpp`, `tests/settings_backup_test.cpp`,
  `tests/fabric_api_test.cpp`, `tests/version_sweep_test.cpp` and the extended
  `tests/profiles_test.cpp`, in addition to the existing suite.
- Round-3 host-testable seams: `src/fabric_codec.{cpp,h}` (Fabric
  profile/loader/Maven/sidecar parsing + official-host validation),
  `src/profile_jvm.h` (per-profile RAM/JVM-arg validation),
  `src/profiles.{cpp,h}` (Fabric fields, RAM/JVM persistence, rename/delete/
  tombstones, game-dir moves), `src/screenshots.{cpp,h}` (list/path/dims/fit),
  `src/mc_install.{cpp,h}` (full SHA-1 verification/background worker/marker
  epoch), `native/src/tessel_diag.h` (launcher-parity parser),
  `native/src/openal_fake.c` (`OPENAL_HOST_TEST` 3D/API self-check),
  `tests/musl_libc_abi.py` (toolchain `__libc`/`__lock` ABI), and
  `tools/check_version.py` (version consistency). `make test` compiles/runs
  these plus `tests/fabric_codec_test.cpp`, `tests/screenshots_test.cpp`,
  `tests/profiles_test.cpp`, `tests/install_marker_test.cpp`,
  `tests/native_diag_test.cpp`, `tests/http_policy_test.cpp`,
  `tests/mc_launch_test.cpp`, `tests/musl_libc_abi.py`,
  `tests/version_check_test.py` and `tools/check_version.py`, plus the
  existing suite.
- Round-2 host-testable seams: `src/async_job.{cpp,h}` (single worker,
  generation/cancel, poll/join), `src/relaunch.{cpp,h}` (fresh-process decision
  table), `src/auth_refresh.{cpp,h}` (monotonic deadlines/backoff/classify/wipe),
  `src/http_policy.{cpp,h}` (Mojang HTTPS allowlist, ranges/resume/limits/temp
  policy), `src/fs_util.h` (seek-based size, low-16-bit stat mode, unique atomic
  temp), `native/src/tessel_diag.h` (shared verbose-log parser). `make test`
  compiles/runs these plus `tests/fs_util_test.cpp`, `async_job_test.cpp`,
  `relaunch_test.cpp`, `auth_refresh_test.cpp`, `http_policy_test.cpp`,
  `native_diag_test.cpp`, `install_marker_test.cpp` and the existing suite.
- PS4 file ABI (from OpenOrbis/PS4 investigation): do not use `st_size` (reads
  `st_blocks`); mask `st_mode` low 16 bits before `S_ISREG`/permissions (high
  bits can contain `st_nlink`); do not call OpenOrbis `lstat()` (stubbed
  `fstatat()` returns `ENOSYS`)—use `tessel_lstat_mode`. Use `fs_util.h`; sizes
  via seek/tell. Atomic
  writes use unique `.tmp.<pid>.<seq>` temp names with `O_EXCL|O_NOFOLLOW`,
  pre-write `fchmod`, fsync where persistence matters, then rename.
- HTTP details: exact host allowlist above plus official Fabric hosts
  (`meta.fabricmc.net`, `maven.fabricmc.net`) for Fabric metadata/libraries via
  `http_url_fabric_allowed`/`http_url_download_allowed`; automatic redirects
  disabled, TLS
  verification stays on system default, timeouts via typed libSceHttp calls
  (OpenOrbis headers declare recv/redirect as void stubs), requests serialized
  by a recursive mutex; `.part` resume validates 206 range/total/length and
  restarts on 416; incomplete resumable `.part` files are retained and
  orphaned `.tmp`/`.tmp.<pid>.<seq>` files are swept (`.part` is never swept,
  no `st_mtime` reliance). Auth uses the same worker/HTTP serialization and 0600 atomic account
  writes; `invalid_grant` unlinks `account.json`, transient failures preserve
  it. Log files use mode 0644; `diagnostics.cfg` off by default gates both
  modern and legacy native logs (legacy needs rebuilt PRXs).
- `mc_launch.cpp`: JVM opts include `-Dos.name=FreeBSD`, default `-Xmx768M` (hardware-validated; 1024M in 1.14 fresh installs OOM'd and was reverted),
  `CompressedClassSpaceSize=64m`, `ReservedCodeCacheSize=128m`,
  `MetaspaceSize=192m`, `-Dmax.bg.threads=3`,
  classpath (non-native jars + client.jar), native/tmp paths, `StackShadowPages=32`,
  `--sun-misc-unsafe-memory-access=allow` (Round 7 / 1.14),
  `--enable-native-access=ALL-UNNAMED`,
  `--add-exports=java.base/jdk.internal.misc=ALL-UNNAMED`, GC log, brand/version
  (`-Dminecraft.launcher.version=1.14`). Per-profile `ram_mb` (512–1536,
  default 768) selects `-Xmx<ram>M`; validated per-profile `jvm_args` are
  inserted before required options (Fabric appends its profile mainClass/JVM
  args afterward). `options.txt` perf profile writes
  `preferredGraphicsBackend:"vulkan"` for modern SDL/legacy 3.2.2 and 26.2,
  `"opengl"` for legacy GLFW plans and 26.1 (both 26.1/26.2 use
  `MC_NATIVE_GLFW_341`; `version_id` chooses the backend). Game args include
  offline/full profile fields, `--offlineDeveloperMode` in offline mode,
  `--width 1920 --height 1080`. Optional extra JVM options are read from
  `/data/tessel/jvm_extra.txt` (currently carries the `--patch-module`).
- Startup timing: launcher logs show roughly 40 s from Play Offline to the game
  display on PS4 Slim (down from ~50 s after disabling verbose Orbis JDK native
  tracing): JVM create/lookup to `Main` ~6.5 s, `Main` to
  `CrashReport.preload` ~9 s, Datafixer + `Bootstrap.bootStrap`/client bootstrap
  to Environment ~23 s, window + first resource reload ~4 s. The remaining time
  is Java class loading/bootstrap/JIT. The `orbis_set_debug_log` trace used to
  write 84k lines / 8 MiB in 18 s per launch; it is now opt-in via
  `/data/tessel/jvm_native_debug`. CDS was considered and cancelled by the owner.
- Launcher text: stock OpenOrbis sample `Scene2D::DrawText` overwrites pixels
  with `fg * coverage` and uses a signed `char` for the 8-bit coverage, which
  breaks antialiased edges on coloured panels. `src/text_render.cpp`
  (`tessel_draw_text_blended`) reads the active `0x80000000|RGB` Scene2D frame buffer
  and blends unsigned glyph coverage over the existing pixel; `src/launcher_ui.h`
  calls it for `text()`/`text_tracked()`.
- Source legal constraints: own code only; do not copy CyreneLauncher, mesa-orbis,
  lwjgl-orbis, openal-soft-orbis, sdl-orbis, orbis-runtime-support (no license).
  Verified external licenses: OpenOrbis toolchain `LICENSE`/README are GPL-3.0
  (accompanying LLVM binaries Apache-2.0); orbis-compat is MIT except
  `include/sys/ioccom.h` (BSD-3-Clause); orbis-porting-kit is MIT except
  `cmake/orbis-tls.ld` (GPL-3.0-only per its LICENSE); Mesa is mostly MIT with
  per-file SPDX and varied `licenses/`; LWJGL BSD-3-Clause; SDL3 zlib; libffi
  MIT-style; shaderc/SPIRV-Cross Apache-2.0; FreeType FTL/GPLv2+; Orbis OpenJDK
  GPLv2+CE. Keep licenses/attribution and see `LEGAL.md`/`THIRD_PARTY_NOTICES.md`.
  Makefile builds graphics from `$(COMMONDIR)` and the broken
  `third_party/graphics.{cpp,h}` symlinks were removed. Removed tracked build log
  and dead/unbuilt legacy files; offline profile default name is `OfflinePlayer`.

## Verified commands

- Launcher build:
  `OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain make`
- Host tests: `make test` (green on `main` for the 1.14 release, on
  `round7`/`round6` for 1.14/1.13 and at the 1.12 release, including
  `tools/check_version.py`; covers auth
  codec/refresh, HTTP policy incl. Fabric allowlist and dedicated GitHub update
  allowlist, async jobs, relaunch, install marker/fsync/negative cache/
  background SHA-1 verify/cancel/epoch/legacy migration/download retry, fs_util
  stat/temp, runtime/natives sync incl. GLFW sets/readiness and 3.3.2
  freetype, diagnostics/native parser parity, OpenAL host 3D/API self-check,
  loading screen, text UTF-8, Fabric codec, Fabric API metadata/version/URL
  checks, profiles/RAM/JVM/rename/delete/play stats/tombstones/profile colors,
  What's new notes/state/decision table (Round 6 test-package notes),
  background GitHub update checker parsing/allowlist/settings/worker states,
  confirmed-version list/status labels/experimental warnings, settings backup
  allowlist/roundtrip/rollback incl. `profile.color`, screenshots list/fit,
  resource packs list/options toggle/backup, crash report redaction/load/marker
  plus bounded prefilled GitHub issue URL/title/body encoding/path-email-IP
  scrubbing, world level parser, worlds listing/v2 hash manifest/sidecar/verify/safety
  backups/legacy warning/free-space parser, background world manager stages/
  progress/cancel/stop, real-metadata version compatibility sweep (57 entries/
  23 JSONs) and GLFW classification/directories, plan-aware options backend,
  controls/launch, version + README-confirmed-list consistency + CI workflow,
  musl `__libc`/`__lock` ABI (skips without toolchain), runtime bundle tool,
  embedded exit-hook class, `tests/native_ime_trigger_test.py` menu
  click/Touchpad IME trigger and `tests/native_glfw341_test.py` GLFW 3.4.1
  IME/preedit/GLFWVulkan wiring)
- Version check: `python3 tools/check_version.py` or `make check-version`
- CI: `.github/workflows/host-tests.yml` runs `make test` + version check on
  push/PR/manual dispatch (Ubuntu, clang installed if absent; musl ABI check
  skips without the Orbis toolchain)
- Console FTP: `curl --ftp-create-dirs -T file ftp://<PS4_IP>:2121/data/.../`
- Rebuild libSDL3: compile `native/src/sdl3_shim.c` with the documented clang
  flags to `~/ps4/build-tessel/sdl/sdl3_shim.o.new`, run
  `bash .work/link_sdl.sh` (or the equivalent objects/archives/Sce libs in
  `native/README.md`), then upload the patched PRX to
  `/data/tessel/natives/libSDL3.so`. Round 6's rebuilt PRX is also staged as
  `assets/libSDL3.so`.
- Rebuild libvulkan: `ninja -C ~/ps4/src/mesa-ps4/build-orbis
  src/amd/vulkan/libvulkan_radeon.a`, compile `vulkan_shim.c` to
  `.work/vkbuild/vulkan_shim.o`, run
  `bash .work/vkbuild/link_vulkan.sh`, upload `libvulkan.prx` to
  `/data/tessel/natives/libvulkan.so.1`.

## Next steps

1. Round 7 is released as **v1.14** (hardware-confirmed on PS4; `round7`
   fast-forward merged into `main` and deleted; release package SHA-256
   `70684e54bbeec16e670b1cae0ea411109f6c281342524c0a1f28671fb8d55347`).
   The fresh release build matched the console-tested package except for
   `eboot.bin` (confirmed-list/release-notes update), and the release package
   was uploaded to `/data/pkg/` with matching FTP readback and attached to the
   GitHub release.
2. Round 6 is released as **v1.13** (hardware-confirmed on PS4; `round6`
   was fast-forward merged into `main` and deleted; release package SHA-256
   `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`). The
   fresh build from the released source matched the console-tested package's
   extracted contents (44/44 files), and after the console install every
   `/data/tessel/natives*/` file matched the staged `assets/` (including
   `natives-lwjgl/3.2.2/libglfw.so`). The exact tested package is preserved at
   `.work/round6_1.13_uploaded.pkg`.
3. v1.12 remains available for rollback at launcher/package version
   **1.12** (package SHA-256
   `4176c166714d06656f11c03c76b4f211909c1b92029c51ba4adfdbab1705657f`); v1.11,
   v1.10 and v1.09 also remain available. `fabric-support` was left untouched.
4. Optionally fold `--patch-module=jdk.net=/data/tessel/jdkpatch` into
   `mc_launch.cpp`/package while clearing remote `jvm_extra.txt` to avoid
   duplicate options.
