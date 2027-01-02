# Source-offer materials

This directory publishes the project-owned, OpenJDK-derived and local patch sources that are
needed to correspond to the binaries in the Tessel **v1.17** package, together
with exact upstream versions and source locations for components that are not
vendored in this repository. No Sony SDK files, proprietary binaries, packages,
or game files are included here; every file in this directory is source text or
a license.

See [`LEGAL.md`](../../LEGAL.md) for the project license, notices, and the
written source offer covering complete external source trees that are not
included in this repository.

## Published files

| File | SHA-256 | Description |
| --- | --- | --- |
| `jdkpatch/jdk/net/BsdSocketOptions.java` | `533a2b627dc2c733e2218f7b3b947b15a4d3a4ba6943bac09877c38a7d2758fb` | Project-owned GPL-3.0-only `jdk.net.BsdSocketOptions` patch source. |
| `../../java/java/net/MulticastSocket.java` | `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750` | OpenJDK-derived GPL-2.0-only WITH Classpath-exception-2.0 `java.net.MulticastSocket` `java.base` patch source (modified from OpenJDK 25 `java.net.MulticastSocket`; bundled as `jdkpatch/base/java/net/MulticastSocket.class`, SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`). |
| `../../java/sun/font/PlatformFontInfo.java` | `caae30d512ecd3b6a8012ea3d980c4c134e750043d08e186226c18f7a37dc5c1` | Project-owned GPL-3.0-only `sun.font.PlatformFontInfo` patch source (bundled as `jdkpatch/desktop/sun/font/PlatformFontInfo.class`). |
| `mesa-ps4-local-orbis-patches.patch` | `52b47920d8d5c74ec70cbd785ac8c192ed84ecb6c2d2a47b26f972b60f0df82b` | Local Mesa Orbis patches as a unified diff against the upstream `orbis-ports/mesa-ps4` tree. |
| `orbis-tls/orbis-tls.ld` | `a27a6714cc437e120f1e6afe59602decd5c2cf0da49ca15fcd4e992690fb94b1` | Orbis TLS linker script from `orbis-ports/orbis-porting-kit` (GPL-3.0-only). |
| `orbis-tls/LICENSE` | `4779da3951b061ca11b215a91995f551ce5fed842274aa099b783d155ebcdc3e` | License/notice file of `orbis-ports/orbis-porting-kit`, including the GPL-3.0-only exception for `cmake/orbis-tls.ld`. |

### `BsdSocketOptions.java`

The bundled `jdkpatch/jdk/net/BsdSocketOptions.class` has SHA-256
`583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030`.
Compiling the published source with JDK 25 reproduces that class byte-for-byte:

```sh
mkdir -p /tmp/tessel-jdkpatch-check
cp docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java \
   /tmp/tessel-jdkpatch-check/BsdSocketOptions.java
(cd /tmp/tessel-jdkpatch-check && javac --patch-module jdk.net=. BsdSocketOptions.java)
sha256sum /tmp/tessel-jdkpatch-check/BsdSocketOptions.class
# 583727b8549ef535b5467dc7bf89adcaa4878df21d84ebde8c932f5dae793030
```

The other bundled JDK patch classes, `sun.net.dns.ResolverConfigurationImpl`,
`java.net.MulticastSocket` and `sun.font.PlatformFontInfo`, are tracked in this
repository at `java/sun/net/dns/ResolverConfigurationImpl.java`
(SHA-256 `2846fc18f3ff69774f92ea938aeaa4dba2482a77b26628e00938d5002df6f424`),
`java/java/net/MulticastSocket.java`
(SHA-256 `b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`;
modified from OpenJDK 25 `java.net.MulticastSocket`, OpenJDK GPLv2+CE with
Classpath Exception; bundled class `jdkpatch/base/java/net/MulticastSocket.class`
SHA-256 `fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`,
loaded by the existing `--patch-module=java.base=/data/tessel/jdkpatch/base`
and resolving a concrete IPv4 multicast interface for Orbis LAN discovery
without adding a launch flag), and `java/sun/font/PlatformFontInfo.java`
(SHA-256 `caae30d512ecd3b6a8012ea3d980c4c134e750043d08e186226c18f7a37dc5c1`;
bundled class SHA-256 `adce0386a87f6a96108bac9bc50a068abc5c04419a46c6a45ab5e402c1c4a261`).
`PlatformFontInfo` preloads the JRE's `libfreetype.so` through the JVM native
loader (so its Orbis module initializers run) and then returns the Orbis JDK's
packaged `sun.font.OrbisFontManager`. It is loaded only for pre-1.6 launches
through `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop`.
`ResolverConfigurationImpl.java`, `PlatformFontInfo.java` and
`BsdSocketOptions.java` are project-owned GPL-3.0-only code;
`MulticastSocket.java` is OpenJDK-derived and remains under GPLv2+CE.

### Local Mesa Orbis patches

- **Upstream repository:** `https://github.com/orbis-ports/mesa-ps4.git`
  branch `orbis`, tag `orbis-mesa-1a59cc147b54`, commit
  `1a59cc147b54e3970814b37313e2f27357672e9d`
  (commit URL:
  `https://github.com/orbis-ports/mesa-ps4/commit/1a59cc147b54e3970814b37313e2f27357672e9d`).
- **Mesa version at that commit:** `26.3.0-devel` (`VERSION` file).
- **Patch:** `mesa-ps4-local-orbis-patches.patch` — 29 files changed,
  +1480/-107 lines, including `src/vulkan/wsi/wsi_orbis.c`,
  `src/amd/common/ac_orbis_drm.c`,
  `src/amd/common/nir/ac_nir_lower_mem_access_bit_sizes.c`, the Round 9 NIR
  fixes/serializer repair, `src/egl/drivers/dri2/platform_orbis.c`, and the
  `build-support/orbis/tools/glrun.sh` zlib link update.

Apply the patch to a clean checkout of the upstream commit:

```sh
git clone https://github.com/orbis-ports/mesa-ps4.git mesa-ps4
git -C mesa-ps4 checkout 1a59cc147b54e3970814b37313e2f27357672e9d
git -C mesa-ps4 apply --check "$PWD/docs/source-offer/mesa-ps4-local-orbis-patches.patch"
git -C mesa-ps4 apply "$PWD/docs/source-offer/mesa-ps4-local-orbis-patches.patch"
```

Mesa is distributed under its per-file licenses; the upstream checkout's
`licenses/` directory and copyright headers apply. The local patch file itself
is published here so the patches are not left only in the external tree.

### `orbis-tls.ld` and its license

- **Upstream source:** `https://github.com/orbis-ports/orbis-porting-kit`
  commit `213b0c38ff25ea7ca402c8844a6494086d0f1cae` (current public `main` at
  the time this offer was prepared), path `cmake/orbis-tls.ld`
  (SHA-256 `a27a6714cc437e120f1e6afe59602decd5c2cf0da49ca15fcd4e992690fb94b1`).
- **License:** `orbis-tls/LICENSE` is copied verbatim from that repository's
  `LICENSE` (SHA-256 `4779da3951b061ca11b215a91995f551ce5fed842274aa099b783d155ebcdc3e`);
  `orbis-tls.ld` is the one named **GPL-3.0-only** exception (the surrounding
  kit is MIT). The full GPL-3.0 text is in the repository root `LICENSE`.
- **Upstream base:** OpenOrbis PS4 Toolchain v0.5.4 `link.x`, with the two
  `.tls` match-pattern changes (`*(.tdata .tdata.*)` and
  `*(.tbss .tbss.*)`) documented in the script header. The file directs the
  linker and is not linked into the output, though its `.text` QUAD values do
  emit bytes into linked executables.

## OpenJDK 25.0.4 Orbis runtime

The bundled runtime in `assets/jre-runtime.bundle` contains
`jre/25/release` with `JAVA_VERSION="25.0.4"` and its build provenance at
`jre/25/build-provenance.json`. The provenance records:

- **Source repository:** `https://github.com/battleblow/jdk25u.git`
- **Base commit:** `b33cb4d762011f1671fe2f07ec76515aa596fe65`
  (`https://github.com/battleblow/jdk25u/commit/b33cb4d762011f1671fe2f07ec76515aa596fe65`)
  — public on 2026-12-27.
- **Orbis port revision (recorded in provenance):**
  `ee087fb75371851ea84902086a4e6a72ca2dd044`
- **Orbis port patch:** `patches/25/0001-orbis-port.patch`, SHA-256
  `2e2785e0417df4f91013a064e7d38fc703a7c2d0b58742898cc7e93a3e9bebfc`
- **Boot JDK:** Temurin `25.0.2+10` (`OpenJDK Runtime Environment
  Temurin-25.0.2+10 (build 25.0.2+10-LTS)`)
- **Bundled runtime notices:** `jre/25/legal/` is included in the bundle and
  extracted with the runtime.

The complete OpenJDK source tree for the exact `ee087fb…` port revision is not
present in this workspace and was not publicly retrievable from the upstream
remote when checked on 2026-12-27 (`battleblow/jdk25u` exposes base commit
`b33cb4d…` but not `ee087fb…`; `patches/25/0001-orbis-port.patch` is likewise
not in the public tree). It is therefore covered by the written source offer
in [`LEGAL.md`](../../LEGAL.md). The three project-owned patch sources and the
OpenJDK-derived `MulticastSocket` patch source are published
in this repository (`java/sun/net/dns/ResolverConfigurationImpl.java`,
`java/java/net/MulticastSocket.java`,
`java/sun/font/PlatformFontInfo.java`, and
`docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java`). The current
`assets/jre-runtime.bundle` is SHA-256
`63f05b90a555545a8170ed643e29bf17416415959d305680a16311bc7c1309bf`
(292 entries) and includes the new
`jdkpatch/base/java/net/MulticastSocket.class`.

## OpenOrbis PS4 Toolchain v0.5.4

The package compiles the toolchain sample `samples/_common/graphics.cpp` into
`eboot.bin`, copies `samples/hello_world/sce_module/libc.prx` and
`libSceFios2.prx` into `sce_module/`, and copies
`samples/hello_world/sce_sys/about/right.sprx` into `sce_sys/about/`.

- **Upstream repository:** `https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain`
- **Tag:** `v0.5.4`, commit `b458dfd9d2f5c40aa249b127c9b9b4488afdc686`
  (`https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/commit/b458dfd9d2f5c40aa249b127c9b9b4488afdc686`)
- **Release asset used as the local toolchain:** `toolchain-llvm-18.tar.gz`
  (`https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/download/v0.5.4/toolchain-llvm-18.tar.gz`),
  extracted at `~/ps4/OpenOrbis/PS4Toolchain`
- **License:** GPL-3.0 (the toolchain `LICENSE` is GPLv3; accompanying LLVM
  binaries are Apache-2.0 with LLVM exception). The full GPLv3 text is in this
  repository's root `LICENSE`.

The full OpenOrbis v0.5.4 toolchain and sample source tree is external and is
not copied into this repository; its exact tag/commit and release asset are
listed above, and it is covered by the written source offer in
[`LEGAL.md`](../../LEGAL.md).

## Written source offer

The complete external source trees that could not be published directly in
this repository — the OpenJDK 25.0.4 Orbis runtime source for the recorded
port revision and the OpenOrbis PS4 Toolchain v0.5.4 source/samples — are
covered by the written offer in [`LEGAL.md`](../../LEGAL.md). The locally
modified Mesa Orbis patches and `orbis-tls.ld` plus its license are published
in this directory; the repository-tracked `java/java/net/MulticastSocket.java`
is listed above.
