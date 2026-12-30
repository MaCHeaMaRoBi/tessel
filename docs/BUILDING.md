# Building Tessel from source

## 🛠️ Build from source

### Contributor quick-start

```sh
git clone https://github.com/MaCHeaMaRoBi/tessel.git
cd tessel
make test          # host C++/Python self-checks (no PS4 or Orbis toolchain needed)
make check-version # VERSION and release-marker/confirmed-list consistency
```

- Launcher sources are in `src/`; owned PRX shim sources are in `native/src/` with build recipes in [`native/README.md`](../native/README.md).
- `make test` is serial and self-contained; CI (`.github/workflows/host-tests.yml`) runs `make test` and `python3 tools/check_version.py` on push, pull request and manual dispatch.
- Keep changes minimal and run `make test` plus `make check-version` before sending changes. Do not commit build outputs, `.pkg`/`gp4` files, game files, `kernel.bin`, credentials/`client_id`, or third-party checkouts; PRX binaries and `assets/jre-runtime.bundle` are gitignored.

Profiling tools (host launcher flamegraph and PS4 startup timeline) are documented in [`PROFILING.md`](PROFILING.md).

### Requirements

- Linux host with `clang`/`clang++`, `python3`, `git`, and the OpenOrbis toolchain v0.5.4 at `~/ps4/OpenOrbis/PS4Toolchain`.
- JDK 25 with `javac` and `jar` on `PATH` (needed for `make lwjgl2-compat-jar`) and JNI headers at `/usr/lib/jvm/java-25-openjdk/include` (needed for the launcher JNI build).
- Host PRX build directory `~/ps4/build-tessel`; Mesa PS4 tree/build at `~/ps4/src/mesa-ps4` (`build-orbis`); `orbis-compat` prebuilt at `~/ps4/src/orbis-compat/build`.
- OpenSSL 1.1 libraries at `~/ps4/ssl11/usr/lib` (the Makefile sets `LD_LIBRARY_PATH` and `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` for `PkgTool.Core`).

```sh
export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain
make                    # builds eboot.bin + IV0000-TESS00001_00-TESSEL0000000000.pkg
make test               # host-side launcher/helper self-checks (includes version check)
make check-version      # verify VERSION and release-marker/confirmed-list consistency
make lwjgl2-compat-jar  # rebuild and verify the LWJGL 2 compatibility jar
```

The package build expects the gitignored native PRXs (`assets/lib*.so*`, `assets/tessel-lwjgl2-compat.jar`) and the runtime bundle (`assets/jre-runtime.bundle`) to be staged flat in `assets/`; `make` fails with `Missing assets/... - stage the deployed PRXs / runtime bundle in assets/ before packaging` if they are absent. Build PRXs with the recipes in [`native/README.md`](../native/README.md). The runtime bundle is generated from a deployed Orbis OpenJDK 25 runtime and jdkpatch directory with:

```sh
python3 tools/make_runtime_bundle.py --jre <jre-25-dir> --jdkpatch <jdkpatch-dir> --out assets/jre-runtime.bundle
```

The build produces `IV0000-TESS00001_00-TESSEL0000000000.pkg`. Do **not** use `make -j` for the PS4 package build; run it serially. `.github/workflows/host-tests.yml` runs `make test` and `python3 tools/check_version.py` on push, pull request and manual dispatch.

### LWJGL 2 compatibility jar

`assets/tessel-lwjgl2-compat.jar` is the owned GPL-3.0-only Java platform layer for the LWJGL 2.9.x native set (`java/org/lwjgl/...` and `java/org/tessel/compat/...`, including `LegacyLaunch` for pre-1.6 applets). It is gitignored and generated locally; it is never tracked in git and never bundled with official LWJGL jars.

Build and verify it with:

```sh
make lwjgl2-compat-jar
# Or point at the downloaded official API jar if it is not in the Makefile's .work lookup paths:
make lwjgl2-compat-jar LWJGL2_API_JAR=/path/to/lwjgl-2.9.4-nightly-20150209.jar
```

The target compiles the nine owned Java sources listed in `Makefile` `LWJGL2_COMPAT_SOURCES` against the official LWJGL 2 API jar (`javac --add-exports java.desktop/sun.java2d=ALL-UNNAMED`), writes `build/tessel-lwjgl2-compat.jar`, and compares every entry name and uncompressed byte with the staged `assets/tessel-lwjgl2-compat.jar` using `python3 tools/check_jar_contents.py` (jar metadata is ignored). The target does not modify `assets/`; copy `build/tessel-lwjgl2-compat.jar` to `assets/tessel-lwjgl2-compat.jar` to stage a refreshed package asset, then rerun the target to confirm. If the staged asset does not exist yet, the check fails after building until you copy it into `assets/`.

The input is the official Mojang runtime library `lwjgl-2.9.4-nightly-20150209.jar` listed by Minecraft 1.12.2's version JSON (`org.lwjgl.lwjgl:lwjgl:2.9.4-nightly-20150209`), downloaded from Mojang's official library server: `https://libraries.minecraft.net/org/lwjgl/lwjgl/lwjgl/2.9.4-nightly-20150209/lwjgl-2.9.4-nightly-20150209.jar` (SHA-1 `697517568c68e78ae0b4544145af031c81082dfe`). It is downloaded, not committed, and must never be added to the repo or `assets/`; `tests/lwjgl2_compat_test.py` also rejects official LWJGL 2 jars in `assets/`. Its optional host compile probe looks for the downloaded jar at `.work/lwjgl2/lwjgl-2.9.4-nightly-20150209.jar`.
