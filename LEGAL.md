# Legal and disclaimer notes

This file is a project notice, not legal advice. Consult qualified counsel
before public release or commercial distribution, especially for the
toolchain/binary-distribution and source-availability questions described in
`THIRD_PARTY_NOTICES.md`.

## Independent project and trademarks

This is an independent community project. It is not affiliated with, endorsed
by, or sponsored by Microsoft Corporation, Mojang Studios, Sony Interactive
Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, GLFW, SDL, FreeType,
OpenAL, JNA, Fabric, Modrinth, Sodium, Iris, OptiFine, or any other third
party. "Minecraft", "PlayStation", "PS4", "Orbis", "GoldHEN" and other names
are trademarks or marks of their respective owners and are used only for
identification and interoperability.

## No game files or console SDK binaries; bundled runtime notice

This repository does not contain or distribute:

- Minecraft: Java Edition game files (`client.jar`, libraries, assets, or
  other Minecraft content);
- Microsoft/Mojang account credentials, tokens, or client secrets;
- Sony proprietary SDK/console binaries or kernel/exploit code.

**Bundled OpenJDK runtime:** starting with release 1.06, the `.pkg` bundles an
externally built Orbis OpenJDK 25 runtime, project-owned JDK patch classes
(`jdk.net.BsdSocketOptions`, the resolver configuration under `jdkpatch/base/`,
and the pre-1.6 `java.desktop` `sun.font.PlatformFontInfo` patch under
`jdkpatch/desktop/`), and an OpenJDK-derived `java.net.MulticastSocket`
`java.base` LAN-discovery patch (GPLv2+CE) inside `assets/jre-runtime.bundle`; the
launcher extracts them to `/data/tessel/jre/25/` and `/data/tessel/jdkpatch/`
on first launch.
The bundle records its provenance in `jre/25/build-provenance.json`:
`JAVA_VERSION="25.0.4"` (`jre/25/release`), source repository
`https://github.com/battleblow/jdk25u.git`, base commit
`b33cb4d762011f1671fe2f07ec76515aa596fe65`, Orbis port revision
`ee087fb75371851ea84902086a4e6a72ca2dd044`, and patch
`patches/25/0001-orbis-port.patch` (SHA-256
`2e2785e0417df4f91013a064e7d38fc703a7c2d0b58742898cc7e93a3e9bebfc`), built
with a Temurin 25.0.2+10 boot JDK. OpenJDK is distributed under GPL-2.0 with
the Classpath Exception (GPLv2+CE); the runtime's `legal/` notices (including
notices for bundled third-party components such as FreeType, Mesa and zlib)
are included in the bundle and extracted with it. The exact source locations
and versions are published in [`docs/source-offer/README.md`](docs/source-offer/README.md);
base commit `b33cb4d762011f1671fe2f07ec76515aa596fe65` is public at
`https://github.com/battleblow/jdk25u.git`, while the recorded Orbis port
revision `ee087fb75371851ea84902086a4e6a72ca2dd044` and
`patches/25/0001-orbis-port.patch` were not publicly retrievable when this
offer was prepared. **The full JDK source tree is not in this repository or
package.** It is covered by the written source offer below; anyone
distributing or modifying the package must satisfy the GPLv2+CE source/notice
obligations, OpenJDK trademark guidance, and confirm the runtime build's
provenance/license. All four JDK patch sources are now published: the
project-owned `java/sun/net/dns/ResolverConfigurationImpl.java`,
`java/sun/font/PlatformFontInfo.java` and
`docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java` (which compiles
byte-for-byte to the bundled class), plus the OpenJDK-derived
`java/java/net/MulticastSocket.java` (modified from OpenJDK 25
`java.net.MulticastSocket`, remaining GPL-2.0-only WITH
Classpath-exception-2.0). The project's own source code remains GPL-3.0-only.

Game files are downloaded at runtime only from Mojang's official servers by the
user. Online Play uses the user's own Microsoft account and the official
Minecraft Services entitlement check. You are responsible for complying with
the Minecraft End User License Agreement, Microsoft's terms, and applicable
law. Do not use this project to bypass ownership, licensing, or access
controls. The local offline-profile path is for local/offline use and does not
provide online services or grant any rights to Minecraft.

The PS4 console must already be running GoldHEN; this project does not
provide, modify, or include exploit or firmware/kernel components.

## Third-party components

See `THIRD_PARTY_NOTICES.md` (included in the package build) for the bundled
component and attribution notes. In particular:

- `third_party/cJSON.*` is MIT-licensed; see `third_party/cJSON.LICENSE`.
  The full MIT text is reproduced in `THIRD_PARTY_NOTICES.md`, which is
  packaged with the launcher.
- `assets/font.ttf` is Gontserrat Regular under the SIL Open Font License 1.1;
  see `assets/OFL.txt`, which is also copied into the `.pkg` alongside the
  font.
- The build uses the externally installed OpenOrbis PS4 Toolchain v0.5.4
  (GPL-3.0 per its LICENSE/README; accompanying LLVM binaries Apache-2.0),
  orbis-compat (MIT except `include/sys/ioccom.h` BSD-3-Clause, with the
  GPL-3.0-only `orbis-tls.ld` now in orbis-porting-kit), Mesa PS4 (per-file
  licenses vary; `licenses/` contains MIT, Apache-2.0, BSL-1.0,
  GPL-1.0-or-later, GPL-2.0-only and SGI-B-2.0), zlib, LWJGL 2 and 3
  (BSD-3-Clause), GLFW and SDL3 (zlib), FreeType (FTL or GPLv2+), shaderc and
  SPIRV-Cross (Apache-2.0 with their own bundled/third-party notices), and
  other externally built libraries. `assets/libSDL3.so` and
  `assets/libvulkan.so.1` contain statically linked Mesa code;
  `assets/libshaderc.so` includes shaderc/glslang/SPIRV-Tools/SPIRV-Headers;
  `assets/liblwjgl*.so` contain LWJGL modules plus libffi/dyncall/stb/VMA as
  detailed in `THIRD_PARTY_NOTICES.md`. Review that file and include the
  applicable notices/licenses with any binary distribution.
- Fabric Loader, Fabric API, Fabric Meta/Maven metadata and user-requested
  Fabric libraries are downloaded at runtime from official Fabric servers
  (`meta.fabricmc.net`, `maven.fabricmc.net`), not bundled in the package or
  this repository. Their own licenses and terms apply; no endorsement is
  implied.
- The LWJGL 2.9.x bridge includes generated JNI wrappers derived from
  LWJGL 2.9.3 (BSD-3-Clause, LWJGL Project; `extgl` portions also carry Mesa
  MIT and Lev Povalahev BSD-3 notices); include the LWJGL and helper notices
  with binary distributions. Official LWJGL 2 jars are downloaded at runtime
  from Mojang and are not bundled.
- OpenAL and JNA have no upstream library code bundled: `assets/libopenal*.so`
  come from the project-owned `native/src/openal_fake.c` mixer, and
  `assets/libjnidispatch.so` comes from the project-owned
  `native/src/jnidispatch.c` ABI shim. No OpenAL Soft or JNA source/binary is
  redistributed.

### Notice audit gaps (current packaged `THIRD_PARTY_NOTICES.md`)

The Round 10 cleanup keeps the packaged `THIRD_PARTY_NOTICES.md` byte-identical
to the tested 1.17 package, so the following gaps found by the legal/notices
audit are recorded here (and in the local audit diff under
`.work/cleanup_third_party_notices_audit.patch`) for the next package update:

- **Fabric** Loader/API/Meta/Maven runtime downloads are absent from the
  packaged notices; they are not bundled and remain under their own licenses
  and terms (added above).
- **Bundled-artifact mapping:** the packaged notice should map each packaged
  file (`eboot.bin`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, font/OFL, `icon0.png`,
  OpenOrbis sample modules, all 41 staged native assets (40 PRXs plus the owned LWJGL 2 compat jar), the
  font/OFL, and `jre-runtime.bundle`) to its origin and required notices. It does not yet
  cover VMA (`liblwjgl_vma.so`), embedded stb in every `liblwjgl_stb*.so`, Mesa's
  linked zlib 1.3.1, shaderc's embedded glslang/SPIRV-Tools/SPIRV-Headers,
  SPIRV-Cross's `LICENSES/`, TinyFileDialogs shim assets, or the full set of
  LWJGL 3.1.6–3.4.3/2.9.3 assets and their exact provenance.
- **License texts not packaged separately:** Mesa's `licenses/` and per-file
  copyrights, FreeType `docs/FTL.TXT`/`docs/GPLv2.TXT` and required credit line,
  Apache-2.0 license/NOTICE texts for shaderc/SPIRV-Cross/LLVM, glslang/
  SPIRV-Tools/SPIRV-Headers notices, and OpenOrbis/orbis-porting-kit/
  orbis-compat license directories are referenced but not all copied into or
  alongside the `.pkg`.
- **Attribution corrections:** the packaged LWJGL 2 notice cites Copyright
  (c) 2002-2015; the external `lwjgl2.9.3` license reads 2002-2008, and the
  generated `extgl` helpers also carry Mesa MIT and Lev Povalahev BSD-3
  notices. Full zlib notices for GLFW/SDL3, LWJGL 3 BSD-3, VMA MIT, stb,
  libffi, dyncall, and the exact FreeType 2.15.0 build credit should be
  included with binaries.
- **Source availability:** the project-owned `BsdSocketOptions.java` patch
  source, the local Mesa Orbis patches (`wsi_orbis.c`, `ac_orbis_drm.c`,
  Round 9 NIR/serializer fixes, GFX6/7 SMEM clamp, etc.), and the
  `orbis-porting-kit` `orbis-tls.ld` script plus its license are now published
  in [`docs/source-offer/`](docs/source-offer/README.md). The complete
  GPL-3.0 OpenOrbis v0.5.4 toolchain/sample source tree and the GPLv2+CE
  OpenJDK 25.0.4 runtime source for the exact Orbis port revision are external
  full trees not copied into this repository; their exact upstream locations
  are listed in `docs/source-offer/README.md`, and they are covered by the
  written source offer below. Shipping the `.pkg` alone is not sufficient
  source compliance.
- **Clarified ownership:** `assets/libopenal*.so`, `libjnidispatch.so`,
  `libglfw*.so`, `liblwjgl_tinyfd*.so`, `libSDL3.so` and `libGL.so.1` are
  project-owned shims over the public APIs, not upstream OpenAL Soft/JNA/GLFW/
  SDL3 code; no upstream SDL3 library/implementation is linked.

## Project license and GPL-3.0-only source availability

This project's own source code is licensed under the **GNU General Public
License, version 3 (GPL-3.0-only)**. The full license text is in `LICENSE`,
which is included in the package. The Tessel source in this repository, at the
matching release tag/commit, is the corresponding source for Tessel's own
GPL-3.0-only code (launcher, owned native shims, owned Java compatibility
classes/tools and build/test scripts). Third-party components and build/runtime
dependencies remain under their own licenses; see `THIRD_PARTY_NOTICES.md`.

The release `.pkg` is a combined binary distribution that also contains or
links GPL-3.0 external material. `eboot.bin` compiles OpenOrbis v0.5.4
`samples/_common/graphics.cpp`; the package copies toolchain sample
`sce_module/libc.prx`, `sce_module/libSceFios2.prx` and
`sce_sys/about/right.sprx`; and the PRX link recipes use orbis-porting-kit's
GPL-3.0-only `cmake/orbis-tls.ld` linker script (which directs the linker
rather than being linked into the output). Exact upstream versions and source
locations for the OpenOrbis PS4 Toolchain v0.5.4 (tag commit
`b458dfd9d2f5c40aa249b127c9b9b4488afdc686`, release asset
`toolchain-llvm-18.tar.gz`) and the orbis-porting-kit commit
`213b0c38ff25ea7ca402c8844a6494086d0f1cae` are recorded in
[`docs/source-offer/README.md`](docs/source-offer/README.md). The linker
script and its license are published in `docs/source-offer/orbis-tls/`; the
local Mesa Orbis patches, the `BsdSocketOptions.java` source (which reproduces
the bundled class byte-for-byte), the resolver patch source
(`java/sun/net/dns/ResolverConfigurationImpl.java`) and the LAN multicast
patch source (`java/java/net/MulticastSocket.java`, OpenJDK-derived GPLv2+CE
with Classpath Exception, SHA-256
`b1798104cd348d9d24780ec1d089cbdecae1edeaf6a1a125966190eb9de7f750`; bundled
class `jdkpatch/base/java/net/MulticastSocket.class`, SHA-256
`fbe8142fff1fc2d6dcda73d2371e90f933732aa5974aa7f0d6232d563993a6fb`) are
published in this repository. The full OpenOrbis v0.5.4 toolchain/sample source tree and the full
OpenJDK 25.0.4 runtime source tree for the exact recorded Orbis port revision
are external trees not copied here, and are covered by the written source
offer below.

Shipping the `.pkg` alone is not sufficient source compliance for the GPL-3.0
and GPLv2+CE components: keep the corresponding source, notices, and the
written offer available with any binary distribution. If you only redistribute
this repository's source code, no binary source offer is triggered, but
third-party notice texts still apply to any binaries you build.

## Written source offer

For the GPL-3.0-only and GPLv2+CE components whose complete corresponding
source is not included in this repository or the release `.pkg`, the Tessel
project (maintainer: MaCHeaMaRoBi, <https://github.com/MaCHeaMaRoBi/tessel>)
hereby offers to any recipient of a Tessel 1.17 release `.pkg`, for at least
three years from the date of distribution, to provide the complete
corresponding source for those components on a durable medium for a charge no
greater than the cost of physically performing source distribution (or to
provide a public download location at no charge). Requests can be made by
opening an issue at
<https://github.com/MaCHeaMaRoBi/tessel/issues/new> with the subject
"Source offer request", including the package version/SHA-256 and the component
needed.

This offer covers:

- **OpenJDK 25.0.4 Orbis runtime (GPLv2+CE):** source repository
  `https://github.com/battleblow/jdk25u.git`, base commit
  `b33cb4d762011f1671fe2f07ec76515aa596fe65`, recorded Orbis port revision
  `ee087fb75371851ea84902086a4e6a72ca2dd044`, and
  `patches/25/0001-orbis-port.patch` (SHA-256
  `2e2785e0417df4f91013a064e7d38fc703a7c2d0b58742898cc7e93a3e9bebfc`),
  built with Temurin 25.0.2+10; the complete source tree for the exact port
  revision is not published in this repository.
- **OpenOrbis PS4 Toolchain v0.5.4 (GPL-3.0):** source repository
  `https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain`, tag `v0.5.4`
  commit `b458dfd9d2f5c40aa249b127c9b9b4488afdc686`, release asset
  `toolchain-llvm-18.tar.gz`, including the sample files used by this package
  (`samples/_common/graphics.cpp`, `samples/hello_world/sce_module/libc.prx`,
  `libSceFios2.prx`, and `samples/hello_world/sce_sys/about/right.sprx`); the
  complete source tree is not published in this repository.

The locally modified Mesa Orbis patches, `orbis-tls.ld` and its license,
the `BsdSocketOptions.java` patch source, the repository-tracked OpenJDK-derived
`java/java/net/MulticastSocket.java` (GPLv2+CE), and the other project-owned JDK
patch sources are published directly in this repository and
[`docs/source-offer/`](docs/source-offer/README.md) and do not require a
separate request.

## Offline/local profile path

The public build keeps the "Play Offline" local-profile path for local/offline
use. It does not bundle game files, provide online services, or grant any
rights to Minecraft. You are responsible for owning a legitimate copy of
Minecraft: Java Edition and complying with its EULA and Microsoft's terms; do
not use this project or describe it as a way to bypass ownership, licensing,
or access controls.
