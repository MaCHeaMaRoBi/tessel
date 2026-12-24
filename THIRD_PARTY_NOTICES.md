# Third-party notices and attribution

This file summarizes third-party components referenced by this repository
and the build/runtime stack. The project's own code is GPL-3.0-only (see
`LICENSE`). It is not a substitute for the complete license texts
shipped with each component. Before publishing or distributing binaries, verify
the exact versions and licenses of the external components you built against,
and include all required notices with the distribution.

## Components distributed in this repository

### cJSON

- Files: `third_party/cJSON.c`, `third_party/cJSON.h`, `third_party/cJSON.LICENSE`
- License: MIT
- Copyright: Copyright (c) 2009-2017 Dave Gamble and cJSON contributors

The full MIT license text is in `third_party/cJSON.LICENSE` and is reproduced
here for binary/source distributions:

```
Copyright (c) 2009-2017 Dave Gamble and cJSON contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

### Gontserrat Regular (font)

- Files: `assets/font.ttf`, `assets/OFL.txt`
- License: SIL Open Font License, Version 1.1 (OFL-1.1)
- Copyright: Gontserrat is a derivative work of Montserrat under the Open Font
  License. Copyright 2020 Ospiro Enterprises (ospiro.com). Montserrat copyright
  2011 The Montserrat Project Authors.
- Reserved font name: Gontserrat

The font is embedded in the launcher/package for UI text rendering. The
complete OFL text and copyright notices are in `assets/OFL.txt`. Binary
distributions that include the font must also include the OFL notice/license
(and must not sell the font by itself or use the reserved name for modified
versions). The current package build copies `assets/font.ttf`; verify that the
OFL notice is also included in any distributed package or accompanying
documentation.

### Project branding / icon

- Files: `assets/icon0.png`, `assets/branding/tessel/*` (from the owner-supplied
  Tessel brand kit v1.0). The mark, wordmark and artwork are original project
  branding; do not use third-party logos or trade dress. Run trademark/domain
  checks before public launch. SVG wordmarks are outlined; fonts named in the
  brand notes (Space Grotesk, JetBrains Mono) are SIL OFL.

## External build/runtime components (not vendored in this repository)

The repository contains own launcher/shim sources and uses the components below
from external host trees or the PS4 toolchain. They are not bundled as source
in this repository, but built PRXs/packages may contain code from them, so
binary distributors must satisfy the corresponding license obligations.

| Component | Use in this project | License/provenance notes |
| --- | --- | --- |
| OpenOrbis PS4 Toolchain v0.5.4 | Compiler/linker sysroot, headers, packaging tools; `samples/_common/graphics.{cpp,h}` is compiled by `Makefile` (`$(COMMONDIR)/graphics.cpp`); `sce_module/*.prx` and `sce_sys/about/right.sprx` are copied from the toolchain sample into the package | Root toolchain `LICENSE` and README state GPL-3.0 (GPLv3); accompanying LLVM binaries are Apache-2.0 (LLVM). The toolchain README states GPLv3. Check GPL-3.0 obligations for any binary distribution that links the sample `graphics.cpp` and for copied toolchain sample files. |
| orbis-compat | PS4 compatibility layer linked into native PRXs | MIT per `LICENSE`, except `include/sys/ioccom.h` (BSD-3-Clause) and its note that `cmake/orbis-tls.ld` moved to orbis-porting-kit under GPL-3.0-only. Its `licenses/` directory carries additional notices (Mesa MIT, musl MIT, compiler-rt/libcxx/libcxxabi/libunwind Apache-2.0 with LLVM exception, SDL/stb/zlib, FTL, etc.); verify the exact linked components. |
| orbis-porting-kit (opk) | `cmake/orbis-tls.ld` Orbis TLS linker script used in PRX link recipes | MIT per `LICENSE`, except `cmake/orbis-tls.ld`, which is GPL-3.0-only (derivative of the OpenOrbis `link.x` with no linking exception). The kit notes that a linker script directs the linker and is not linked into output, but anyone shipping a closed-source binary should verify this with counsel. |
| Mesa PS4 (RADV/Orbis and related Mesa libraries) | Static Mesa libraries (`libvulkan_radeon.a`, `libaddrlib.a`, `libamd_common.a`, `libEGL.a`, `libzink.a`, `libgallium`, etc.) linked into `libvulkan.so.1`/`libSDL3.so`; local Orbis patches include `wsi_orbis.c` and `ac_orbis_drm.c` in the external tree | Mesa core is MIT; per-file SPDX identifiers and `licenses/` include MIT, Apache-2.0, BSL-1.0, GPL-1.0-or-later, GPL-2.0-only, SGI-B-2.0. Do not assume the entire linked set is MIT; reproduce the notices for the components actually linked. The local Orbis patches are in the external Mesa tree, not this repo—publish them or document them if the project claims a reproducible full stack. |
| Orbis OpenJDK 25 runtime + project-owned `jdk.net.BsdSocketOptions` / resolver configuration patches | Runtime at `/data/tessel/jre/25` loaded by `src/jvm_runner.cpp`; from 1.06 bundled in the `.pkg` as `assets/jre-runtime.bundle` and extracted by the launcher. Runtime `legal/` files are included in the bundle; JDK source is not in this repo. The patch classes (`jdkpatch/jdk/net/BsdSocketOptions.class`, `jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class`) are project-owned GPL-3.0-only code compiled from `java/`/external `jdkpatch` sources | OpenJDK is distributed under GPL-2.0 with the Classpath Exception (GPLv2+CE), subject to the specific runtime build's license/notices. Redistribution requires GPLv2+CE source/notice compliance and OpenJDK trademark guidance; confirm the runtime build's provenance/license. The project's own code remains GPL-3.0-only. |
| LWJGL 3.4.3 | External source at `~/ps4/src/lwjgl3`; native PRXs and jars are built/obtained externally | BSD-3-Clause (see `LICENSE.md` in the LWJGL source). No LWJGL source is vendored in this repo; `native/src/lwjgl_glue.c` is the project's own Orbis glue. Binary distributions including LWJGL need the BSD-3 copyright/notice and disclaimer; do not use the LWJGL name to endorse this project. |
| LWJGL 3.4.1 | External source tag `3.4.1` at `~/ps4/src/lwjgl3-3.4.1`; `assets/liblwjgl341.so`, `assets/liblwjgl_opengl341.so`, `assets/liblwjgl_stb341.so` built for the Experimental 26.1/26.2 native set (Round 7) | BSD-3-Clause (LWJGL 3.4.1); include the BSD-3 copyright/notice and disclaimer in binary distributions. No LWJGL source is vendored; the 3.4.1 core links external libffi 3.5.2 built against its bundled headers. |
| LWJGL 3.2.2 (legacy) | External source at `~/ps4/src/lwjgl3-3.2.2`; `liblwjgl322.so`/`liblwjgl_opengl322.so`/`liblwjgl_stb322.so` built for the legacy 1.16.5-era native set | BSD-3-Clause (LWJGL 3.2.2); include the BSD-3 copyright/notice and disclaimer in binary distributions. `native/src/glfw_shim.c` is project-owned ABI glue, not GLFW source. |
| LWJGL 3.1.6 / 3.2.1 / 3.3.1–3.3.3 (experimental GLFW native sets) | External LWJGL source tags 3.1.6, 3.2.1, 3.3.1, 3.3.2 and 3.3.3 (plus generated JNI sources for 3.1.6 from the external `lwjgl3-generated` tree); `liblwjgl316`/`321`/`331`/`332`/`333`, matching `liblwjgl_opengl*`/`liblwjgl_stb*`, `libglfw340.so` and `liblwjgl_tinyfd33.so` are built externally for experimental GLFW-based Minecraft clients | BSD-3-Clause (LWJGL); include the BSD-3 copyright/notice and disclaimer in binary distributions. No LWJGL source is vendored in this repo. `native/src/glfw_shim.c` and `native/src/tinyfd_shim.c` are project-owned ABI glue, not LWJGL/GLFW/tinyfd source; `native/src/lwjgl316_threadlocal.c` is a project-owned JNI replacement for LWJGL 3.1.6's JVMTI-dependent ThreadLocalUtil native surface. |
| LWJGL 2 (LWJGL 2.9.x, Experimental 1.6.4–1.12.2 native set) | External official LWJGL source tag `lwjgl2.9.3` at `~/ps4/src/lwjgl2` (generator patched externally to emit direct JNI C for 157 GL and 3 AL classes) and official 2.9.4 sources jar reference; generated JNI wrapper C is compiled with project-owned `native/src/lwjgl2_shim.c`/`lwjgl2_al.c` into `assets/liblwjgl2.so` (project-owned compat Java classes live under `java/`) | BSD-3-Clause (LWJGL 2, Copyright (c) 2002-2015 LWJGL Project; portions from Mesa/Lev Povalahev with their MIT/BSD notices in `extgl.h`); include the BSD-3 copyright notice, conditions and disclaimer in binary distributions. The project does not vendor LWJGL source or official LWJGL 2 jars; official `lwjgl.jar`/`lwjgl_util.jar` are downloaded at runtime from Mojang's `libraries.minecraft.net` under the user's own game setup. Compat Java classes under `java/org/lwjgl` and `java/org/tessel` are project-owned GPL-3.0-only implementations of the public LWJGL 2/AWT APIs. Do not imply LWJGL endorsement. |
| dyncall (linked into legacy LWJGL 3.2.2, 3.2.1 and 3.1.6 core) | External source at `~/ps4/src/dyncall` (LWJGL-CI mirror) provides the dynamic-call backend linked into `liblwjgl322.so`, `liblwjgl321.so` and `liblwjgl316.so` | ISC-style permissive license (copyright Daniel Adler and Tassilo Philipp; see dyncall `LICENSE`). Reproduce the notice in binary distributions. |
| GLFW 3.3/3.4 ABI | `native/src/glfw_shim.c` implements the GLFW 3.3 C ABI for legacy LWJGL 3.2.2 and, behind compile-time guards, the 3.3+/3.4 API subset (`TESSEL_GLFW_EXTENDED`) and GLFW 3.4.1 IME/preedit + `GLFWVulkan` wrapper ABI (`TESSEL_GLFW_341`, for Experimental 26.1/26.2); no GLFW source/library is vendored | GLFW is zlib-licensed; the shim uses the C API/ABI only (project-owned ABI glue, not GLFW source), and binary distributions include no GLFW library. Do not imply GLFW endorsement. |
| SDL3 | Host SDL3 3.4.22 headers in `~/ps4/build-tessel/sdl/inc` used to build the shim; `sdl3_shim.c`/`sdl_stubs.c` are project shims/stubs for SDL3 ABI entry points | SDL3 is zlib-licensed. No SDL3 source/library is bundled in this repo. Include the SDL3/zlib notice in documentation for binary distributions and verify the generated stub file's provenance if redistribution is intended. |
| OpenAL | `native/src/openal_fake.c` is a project-owned OpenAL 1.1-compatible mixer over `sceAudioOut`; no OpenAL Soft source or binary is in this repo | OpenAL Soft (if built externally) has its own license; verify it for any PRX you distribute. The OpenAL API/name is third-party; this project does not claim endorsement by the OpenAL project. |
| FreeType | `-lSceFreeType` on console and an external `libfreetype.so` PRX built in `~/ps4/build-tessel`; not vendored | FreeType offers the FreeType License (FTL) or GPLv2+; FTL requires the FreeType credit in product documentation (see FreeType's `LICENSE.TXT`/`docs/FTL.TXT`). The console's `libSceFreeType` is a system library. |
| shaderc | External host artifact/PRX built from `~/ps4/src/shaderc`; not vendored | Apache-2.0. Binary distribution requires the Apache-2.0 license and any applicable NOTICE content. |
| SPIRV-Cross | External host artifact/PRX built from `~/ps4/src/SPIRV-Cross`; not vendored | Apache-2.0. Binary distribution requires the Apache-2.0 license and any applicable NOTICE content. |
| JNA | Java-side JNA is not bundled; `native/src/jnidispatch.c` is a project shim exporting minimal JNA-compatible JNI entry points | No JNA source copied here (the shim is own code). If JNA jars/binaries are distributed, follow JNA's own license/notices. |
| libffi | Headers and external libffi source/objects used with `native/src/ffi_orbis.c` and `native/src/ffi_stub.c`, linked into the modern LWJGL 3.4.x core (3.4.1/3.4.3) and the experimental LWJGL 3.3.1–3.3.3 cores | MIT-style libffi license (see libffi `LICENSE`, copyright 1996-2026 Anthony Green, Red Hat, Inc. and others). No libffi source is vendored in this repo; reproduce its notice if linked into a distributed binary. |
| clang / lld / LLVM | Build tools invoked by the `Makefile` | LLVM Apache-2.0 with LLVM exception (OpenOrbis toolchain README also notes accompanying LLVM binaries are Apache-2.0). Toolchain output/usage does not normally make the compiler part of the output; verify if distributing modified toolchain binaries. |

### LWJGL 2 (BSD-3-Clause)

The Round 8 LWJGL 2 native set includes generated JNI wrapper code derived
from LWJGL 2 (LWJGL Project, `https://www.lwjgl.org/`). The project does not
vendor LWJGL source or official LWJGL jars; the notice below is required when
distributing binary PRXs containing the generated wrappers.

Copyright (c) 2002-2015 LWJGL Project. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.
- Neither the name of the LWJGL Project nor the names of its contributors may
  be used to endorse or promote products derived from this software without
  specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

The external LWJGL 2 generated `extgl.h`/`extgl.c` helpers also carry Mesa
(MIT) and Lev Povalahev (BSD-3) notices; reproduce those notices when
redistributing binaries built with them.

## Content and platform names

- **Minecraft / Mojang / Microsoft**: This repository contains no Minecraft
  game files (`client.jar`, libraries, assets, logs, etc.) and does not grant
  any right to Minecraft. Game files must be obtained only from Mojang's
  official servers under the user's own legitimate Microsoft account and in
  compliance with Minecraft's EULA and Microsoft terms. "Minecraft" is a
  trademark of Mojang Synergies AB / Microsoft; this is an independent project
  and is not affiliated with or endorsed by Microsoft or Mojang.
- **Sony / PlayStation / Orbis / GoldHEN**: This repository contains no Sony
  SDK or proprietary binaries and no exploit/kernel code. PlayStation, PS4 and
  related marks are trademarks of Sony Interactive Entertainment; GoldHEN is
  third-party homebrew software. This is an independent project and is not
  affiliated with or endorsed by Sony Interactive Entertainment or the GoldHEN
  project.
- **Third-party services and mod names**:
  - **Modrinth API/CDN:** Tessel may query the public Modrinth API
    (`api.modrinth.com`) and download user-requested files from
    `cdn.modrinth.com`; no Modrinth code, jars, API keys or credentials are
    bundled or sent. Requests send an identifying `User-Agent` naming Tessel
    and its version (never browser-spoofed and never containing account data or
    tokens) and follow Modrinth's documented rate limits; Modrinth marks are
    used only for identification and imply no endorsement.
  - **Sodium and Iris:** third-party Fabric mods by their respective authors;
    Tessel does not bundle or redistribute their code or jars, only references
    their official Modrinth listings/names for optional user-requested
    installation. Their own licenses and terms apply; no endorsement is implied.
  - **OptiFine:** not implemented, bundled or automated by Tessel. OptiFine is
    closed-source and not redistributable; users must obtain it from OptiFine's
    own download pages and follow its terms. No affiliation or endorsement.
- **Other marks**: OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL, JNA,
  shaderc, SPIRV-Cross, Modrinth, Sodium, Iris, OptiFine and other names are
  the property of their respective owners and are used only for
  identification/compatibility.
