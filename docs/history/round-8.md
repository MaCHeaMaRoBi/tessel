# Round 8 — Tessel 1.15 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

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
