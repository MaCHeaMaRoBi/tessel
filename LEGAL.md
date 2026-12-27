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
externally built Orbis OpenJDK 25 runtime and the project-owned JDK patch
classes (`jdk.net.BsdSocketOptions` and the resolver configuration patch under
`jdkpatch/base/`) inside `assets/jre-runtime.bundle`; the launcher extracts
them to `/data/tessel/jre/25/` and `/data/tessel/jdkpatch/` on first launch.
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
are included in the bundle and extracted with it. **The JDK source is not in
this repository and the package does not contain a source archive or written
source offer.** Anyone distributing or modifying the package must provide, or
make a valid written offer for, the corresponding source for the exact Orbis
runtime build (the upstream revisions, Orbis port patch and build metadata
above), comply with GPLv2+CE notice/source obligations and OpenJDK trademark
guidance, and confirm the runtime build's provenance/license. The
resolver-patch source is `java/sun/net/dns/ResolverConfigurationImpl.java` in
this repository; the source for the bundled
`jdkpatch/jdk/net/BsdSocketOptions.class` is not tracked in this repository and
must also be published or otherwise made available for source-availability
compliance. The project's own source code remains GPL-3.0-only.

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
- **Source availability:** the OpenOrbis v0.5.4 GPL-3.0 toolchain/sample
  sources, the orbis-porting-kit GPL-3.0-only `cmake/orbis-tls.ld` source, the
  GPLv2+CE OpenJDK runtime source/written offer, local Orbis Mesa patches
  (`wsi_orbis.c`, `ac_orbis_drm.c`, Round 9 NIR/serializer fixes, GFX6/7 SMEM
  clamp), and the `BsdSocketOptions.java` source for the bundled class are not
  in this repository or package; publish them or provide a valid offer for
  binary distributions. Shipping the `.pkg` alone is not sufficient source
  compliance.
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
rather than being linked into the output). The OpenOrbis toolchain and
orbis-porting-kit sources are not in this repository. A binary distributor must
therefore accompany the package with the corresponding source and notices for
those GPL-3.0 components (or a valid GPL written offer therefor); the exact
toolchain is OpenOrbis PS4 Toolchain v0.5.4 and the linker script is from
orbis-porting-kit at the version used by the build. The package also bundles
the separately licensed GPLv2+CE OpenJDK runtime described above, for which a
separate source offer/compliance step is required. Local Orbis patches to the
external Mesa tree (including `wsi_orbis.c`, `ac_orbis_drm.c`, the Round 9
NIR fixes and the GFX6/7 constant-load clamp) and the
`BsdSocketOptions.class` source are also outside this repository; publish or
include them with distributions to make the full source corresponding to the
shipped binaries available.

Shipping the `.pkg` alone is not sufficient source compliance for the GPL-3.0
and GPLv2+CE components: keep the corresponding source and notices available
with any binary distribution. If you only redistribute this repository's
source code, no binary source offer is triggered, but third-party notice texts
still apply to any binaries you build.

## Offline/local profile path

The public build keeps the "Play Offline" local-profile path for local/offline
use. It does not bundle game files, provide online services, or grant any
rights to Minecraft. You are responsible for owning a legitimate copy of
Minecraft: Java Edition and complying with its EULA and Microsoft's terms; do
not use this project or describe it as a way to bypass ownership, licensing,
or access controls.
