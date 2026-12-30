# Third-party notices and attribution

This file summarizes third-party components referenced, used or distributed by
this repository, the staged native assets and the release `.pkg`. The project's
own code is GPL-3.0-only (see `LICENSE`). This file is not a substitute for the
complete license texts shipped with each component. Before publishing or
distributing binaries, verify the exact versions and licenses of the external
components you built against, and include all required notices with the
distribution. See also `LEGAL.md` for source-availability notes and the written
source offer, and `docs/source-offer/README.md` for published local patch
sources and exact upstream versions.

## Components distributed in this repository

### cJSON

- Files: `third_party/cJSON.c`, `third_party/cJSON.h`, `third_party/cJSON.LICENSE`
- License: MIT
- Copyright: Copyright (c) 2009-2017 Dave Gamble and cJSON contributors
- Use: JSON parsing/serialization in the launcher (`eboot.bin`)

The full MIT license text is in `third_party/cJSON.LICENSE` and is reproduced
here for binary/source distributions (this file is included in the `.pkg`):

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

### Lucide icons

- Files: `src/lucide_icons.h` (generated geometry from the pinned SVGs under
  `third_party/lucide/icons/`), `third_party/lucide/LICENSE`
- Source: Lucide **v1.97.0** (`https://github.com/lucide-icons/lucide/releases/tag/1.97.0`)
- Icons used: `activity`, `archive`, `arrow-left`, `bell`, `bug`, `check`,
  `circle-user-round`, `cpu`, `download`, `funnel`, `gamepad-2`, `gauge`,
  `globe`, `image`, `layers`, `library`, `log-in`, `monitor`, `package`,
  `package-plus`, `palette`, `pencil`, `play`, `refresh-cw`, `rotate-ccw`,
  `search`, `settings`, `sliders-horizontal`, `sparkles`, `store`, `terminal`,
  `trash`, `triangle-exclamation-point`, `upload`, `user-round`, `wifi`,
  `wrench` (converted to C++ stroke centerlines for launcher menus; no SVG
  parser or runtime icon library is added)
- License: ISC (Copyright (c) 2026 Lucide Icons and Contributors); the
  upstream license also carries the MIT notice for Lucide icons derived from
  the Feather project (Copyright (c) 2013-present Cole Bemis)

```
ISC License

Copyright (c) 2026 Lucide Icons and Contributors

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

---

The following Lucide icons are derived from the Feather project:
airplay, alert-circle, alert-octagon, alert-triangle, aperture,
arrow-down-circle, arrow-down-left, arrow-down-right, arrow-down,
arrow-left-circle, arrow-left, arrow-right-circle, arrow-right,
arrow-up-circle, arrow-up-left, arrow-up-right, arrow-up, at-sign,
calendar, cast, check, chevron-down, chevron-left, chevron-right,
chevron-up, chevrons-down, chevrons-left, chevrons-right, chevrons-up,
circle, clipboard, clock, code, columns, command, compass,
corner-down-left, corner-down-right, corner-left-down, corner-left-up,
corner-right-down, corner-right-up, corner-up-left, corner-up-right,
crosshair, database, divide-circle, divide-square, dollar-sign, download,
external-link, feather, frown, hash, headphones, help-circle, info,
italic, key, layout, life-buoy, link-2, link, loader, lock, log-in,
log-out, maximize, meh, minimize, minimize-2, minus-circle, minus-square,
minus, monitor, moon, more-horizontal, more-vertical, move, music,
navigation-2, navigation, octagon, pause-circle, percent, plus-circle,
plus-square, plus, power, radio, rss, search, server, share, shopping-bag,
sidebar, smartphone, smile, square, table-2, tablet, target, terminal,
trash-2, trash, triangle, tv, type, upload, x-circle, x-octagon, x-square,
x, zoom-in, zoom-out

The MIT License (MIT) (for the icons listed above)

Copyright (c) 2013-present Cole Bemis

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
complete OFL text and copyright notices are in `assets/OFL.txt`, which the
`Makefile` `ASSETS` list includes in the `.pkg` together with
`assets/font.ttf`. Binary distributions that include the font must also include
the OFL notice/license (and must not sell the font by itself or use the
reserved name for modified versions).

### Project branding / icon

- Files: `assets/icon0.png`, `assets/branding/tessel/*` (from the owner-supplied
  Tessel brand kit v1.0), `assets/branding/tessel/BRAND_NOTES.md`.
- The mark, wordmark and artwork are original project branding; do not use
  third-party logos or trade dress. Run trademark/domain checks before public
  launch. SVG wordmarks are outlined; fonts named in the brand notes (Space
  Grotesk, JetBrains Mono) are SIL OFL and are not bundled as font files.

### Project-owned Java/native compatibility code

- `java/org/lwjgl/**`, `java/org/tessel/**`, `java/sun/**`,
  `java/tessel/ExitHook.java`, `native/src/**`, `src/**`, and `tools/**` are
  project-owned GPL-3.0-only code (unless a file says otherwise).
- `assets/tessel-lwjgl2-compat.jar` contains only the project-owned classes
  compiled from `java/org/lwjgl/**` and `java/org/tessel/**`; it contains no
  LWJGL classes or official LWJGL jars (the 1.19 rebuild adds the owned
  `LegacyLaunch` pre-1.6 applet launcher with its `Stub` and displayable
  `TesselCanvas` helper; the previous 8 class entries remain byte-identical).
- `java/sun/net/dns/ResolverConfigurationImpl.java` is the project-owned
  resolver patch source. The bundled
  `jdkpatch/jdk/net/BsdSocketOptions.class` source is published at
  `docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java` (GPL-3.0-only);
  compiling it with JDK 25 reproduces the bundled class byte-for-byte.
- `java/sun/font/PlatformFontInfo.java` is the project-owned `java.desktop`
  patch source that restores the Orbis JDK's `OrbisFontManager` factory hook
  for pre-1.6 AWT font rendering (bundled as
  `jdkpatch/desktop/sun/font/PlatformFontInfo.class`).

## Bundled package artifacts (release `.pkg`)

The `Makefile` packages `eboot.bin`, `LICENSE`, `THIRD_PARTY_NOTICES.md`,
`assets/font.ttf`, `assets/OFL.txt`, `assets/icon0.png` (as
`sce_sys/icon0.png`), `assets/jre-runtime.bundle`, the 41 staged assets listed
in `NATIVE_NAMES` (40 `.so` shims plus `tessel-lwjgl2-compat.jar`), the
OpenOrbis sample files copied into `sce_module/`/`sce_sys/`, and the
PkgTool-generated `sce_sys/param.sfo`/`sce_sys/keystone` metadata. The staged
`.so`/`.jar`/`.bundle` files are gitignored build outputs, not source in this
repository. Exact local patch sources and upstream source locations are
published in `docs/source-offer/`; the complete external trees that are not
included there are covered by the written source offer in `LEGAL.md`.

| Package artifact(s) | Content / origin | Required licenses/attributions |
| --- | --- | --- |
| `eboot.bin` | Project GPL-3.0-only launcher; `third_party/cJSON.c` (MIT); OpenOrbis v0.5.4 `samples/_common/graphics.cpp` (GPL-3.0); Home menu icons converted from Lucide v1.97.0 (`src/lucide_icons.h`) | Project `LICENSE` (GPL-3.0), cJSON MIT text, OpenOrbis GPL-3.0 source/notice, Lucide ISC/Feather MIT notice |
| `LICENSE` | Project GPL-3.0-only license text | Included in package |
| `THIRD_PARTY_NOTICES.md` | This notice | Included in package |
| `assets/font.ttf`, `assets/OFL.txt` | Gontserrat Regular under OFL-1.1 | Full OFL text included in package |
| `sce_sys/icon0.png` | Copy of `assets/icon0.png`, project branding | Project branding (no third-party code) |
| `sce_module/libc.prx`, `sce_module/libSceFios2.prx`, `sce_sys/about/right.sprx` | Copied from OpenOrbis PS4 Toolchain v0.5.4 `samples/hello_world/` (`libc`/`libSceFios2` sample modules, `right.sprx`) | OpenOrbis v0.5.4 GPL-3.0 terms/source and notices; supplied by external toolchain, not in this repo |
| `assets/libSDL3.so` | Project-owned SDL3 shim/stubs (`native/src/sdl3_shim.c`, `sdl_stubs.c`), `realloc_safe.c`, Orbis TLS/contract glue, plus statically linked Mesa libraries (EGL/zink/gallium/glapi/mesa/addrlib/amdgpu/RADV) and Mesa's zlib 1.3.1; **no upstream SDL3 source/library is linked** | Project GPL-3.0-only; SDL3 zlib attribution; Mesa per-file licenses/notices (including `licenses/` and copyright notices); zlib notice; orbis-compat MIT notice |
| `assets/libvulkan.so.1` | Project-owned Vulkan loader shim (`native/src/vulkan_shim.c`), Orbis TLS/contract glue, plus statically linked Mesa RADV/Orbis libraries (`libvulkan_radeon.a`, addrlib, amd_common), Mesa zlib and orbis-compat | Project GPL-3.0-only; Mesa per-file licenses/notices and local MIT patch attribution; zlib notice; orbis-compat MIT notice |
| `assets/libGL.so.1` | Project-owned `native/src/gl_shim.c` proc-address shim | Project GPL-3.0-only |
| `assets/libopenal.so`, `assets/libopenal341.so` | Project-owned `native/src/openal_fake.c` OpenAL 1.1 mixer + Orbis TLS/contract glue (`341` adds LWJGL 3.4.1 ALC/AL entry points); **no OpenAL Soft code or library** | Project GPL-3.0-only; OpenAL name/API attribution only (no OpenAL Soft notice required) |
| `assets/libjnidispatch.so` | Project-owned `native/src/jnidispatch.c` minimal JNA 7.0.4-ABI JNI shim + Orbis contract glue; **no JNA source/binary, no JNA jar bundled** | Project GPL-3.0-only; JNA jars are external Minecraft runtime downloads under their own terms |
| `assets/libfreetype.so` | External FreeType 2.15.0 built from `~/ps4/src/freetype` (configured with brotli/bzip2/harfbuzz/png/zlib disabled), linked with Orbis glue; not vendored | FreeType License (FTL) or GPLv2+; required FreeType credit/disclaimer (see below); include `docs/FTL.TXT` or `docs/GPLv2.TXT` with binary distributions |
| `assets/libshaderc.so` | External shaderc built from `~/ps4/src/shaderc` using `libshaderc_combined.a`; statically includes glslang, SPIRV-Tools and SPIRV-Headers (PRX reports glslang 16.7.0); not vendored | shaderc Apache-2.0; SPIRV-Tools Apache-2.0; SPIRV-Headers MIT/Khronos; glslang 3-Clause/2-Clause BSD, MIT, Apache-2.0 and NVIDIA BSD-style notices; include upstream LICENSE files/NOTICE content |
| `assets/libspirv-cross.so` | External SPIRV-Cross built from unchanged upstream sources at `~/ps4/src/SPIRV-Cross` (`vulkan-sdk-1.4.370.0`-based checkout; sources are Apache-2.0 OR MIT plus MIT; `LICENSES/` also has KhronosFreeUse and CC-BY-4.0), relinked for Orbis with project-owned `native/src/orbis_tls.c`, `native/src/orbis_contract.c`, orbis-compat objects and `native/patch_tls_relocs.py`; not vendored | Apache-2.0/MIT/other file-level licenses; include SPIRV-Cross `LICENSE` and `LICENSES/` notices; project-owned Orbis glue GPL-3.0-only |
| `assets/liblwjgl.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`, `liblwjgl_vma.so` | External LWJGL 3.4.3 source (`~/ps4/src/lwjgl3`) generated JNI/native modules + project `lwjgl_glue.c`/TLS/contract glue; `liblwjgl.so` links libffi 3.8.3; `liblwjgl_stb.so` embeds stb (`stb_image`, `stb_vorbis`, etc.); `liblwjgl_vma.so` embeds Vulkan Memory Allocator (VMA 3.4.0) with LWJGL wrappers | LWJGL BSD-3-Clause; libffi MIT-style notice; stb MIT/Unlicense notice; VMA MIT notice; Khronos header notices where applicable |
| `assets/liblwjgl322.so`, `liblwjgl_opengl322.so`, `liblwjgl_stb322.so` | External LWJGL 3.2.2 source (`~/ps4/src/lwjgl3-3.2.2`) generated native modules; core links dyncall; `liblwjgl_stb322.so` embeds stb | LWJGL BSD-3-Clause; dyncall ISC-style notice; stb notice; Khronos notices |
| `assets/liblwjgl316.so`, `liblwjgl_opengl316.so`, `liblwjgl_stb316.so`, `liblwjgl321.so`, `liblwjgl_opengl321.so`, `liblwjgl_stb321.so`, `liblwjgl331.so`, `liblwjgl_opengl331.so`, `liblwjgl_stb331.so`, `liblwjgl332.so`, `liblwjgl_opengl332.so`, `liblwjgl_stb332.so`, `liblwjgl333.so`, `liblwjgl_opengl333.so`, `liblwjgl_stb333.so`, `liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so` | External LWJGL tags 3.1.6, 3.2.1, 3.3.1, 3.3.2, 3.3.3 and 3.4.1 generated native modules; 3.1.6/3.2.1 cores link dyncall, 3.3.1–3.3.3 and 3.4.1 link libffi (3.4.1 verified with libffi 3.5.2); `liblwjgl316.so` uses project-owned `lwjgl316_threadlocal.c`; every `liblwjgl_stb3xx.so` embeds stb; `opengl` modules are generated wrappers | LWJGL BSD-3-Clause; dyncall or libffi notice as applicable; stb notice; Khronos notices |
| `assets/libglfw322.so`, `libglfw340.so`, `libglfw341.so` | Project-owned `native/src/glfw_shim.c` GLFW ABI shim over `libSDL3.so` (no upstream GLFW library linked); compiled against GLFW 3.5 header `.work/glfwbuild/include/GLFW/glfw3.h` (and GLFW 3.4.1 API additions) plus host SDL3 headers | Project GPL-3.0-only; GLFW zlib attribution (header copyright); SDL3 zlib attribution |
| `assets/liblwjgl_tinyfd322.so`, `liblwjgl_tinyfd33.so` | Project-owned `native/src/tinyfd_shim.c` minimal TinyFileDialogs JNI ABI stubs; no TinyFD library/source linked | Project GPL-3.0-only; TinyFileDialogs name/API attribution only (its zlib license applies if TinyFD itself is used/distributed) |
| `assets/liblwjgl2.so` | Generated LWJGL 2.9.3 JNI wrappers (157 GL + 3 AL classes; `extgl` helpers carry Mesa MIT and Lev Povalahev BSD-3 notices) compiled with project-owned `native/src/lwjgl2_shim.c`, `lwjgl2_al.c`, `orbis_contract.c`, `orbis_tls.c`; no official LWJGL 2 jars bundled | LWJGL 2 BSD-3-Clause notice; Mesa MIT notice; Lev Povalahev BSD-3 notice; project GPL-3.0-only |
| `assets/tessel-lwjgl2-compat.jar` | Project-owned Java classes from `java/org/lwjgl/**` and `java/org/tessel/**` (verified jar listing: only those 11 classes + manifest, including `LegacyLaunch`/`LegacyLaunch$Stub`/`LegacyLaunch$TesselCanvas`) | Project GPL-3.0-only; no LWJGL classes bundled |
| `assets/jre-runtime.bundle` | Orbis OpenJDK 25 runtime (release 25.0.4; provenance recorded in `jre/25/build-provenance.json`; runtime `legal/` notices included) plus project-owned patch classes `jdkpatch/jdk/net/BsdSocketOptions.class`, `jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class`, and `jdkpatch/desktop/sun/font/PlatformFontInfo.class` | OpenJDK GPLv2+CE; bundled `legal/` notices (FreeType/Mesa/zlib/etc.); `ResolverConfigurationImpl` source is `java/sun/net/dns/ResolverConfigurationImpl.java`; `BsdSocketOptions.class` source is `docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java`; `PlatformFontInfo.class` source is `java/sun/font/PlatformFontInfo.java`; complete exact JDK source tree is covered by the written source offer in `LEGAL.md` |

## External build/runtime components (not vendored in this repository)

The repository contains own launcher/shim sources and uses the components below
from external host trees, the PS4 toolchain or runtime downloads. They are not
bundled as source in this repository, but built PRXs/packages contain code from
them, so binary distributors must satisfy the corresponding license obligations.

| Component | Use in this project | License/provenance notes |
| --- | --- | --- |
| OpenOrbis PS4 Toolchain v0.5.4 | Compiler/linker sysroot, headers, packaging tools; `samples/_common/graphics.{cpp,h}` is compiled by `Makefile` (`$(COMMONDIR)/graphics.cpp`); `samples/hello_world/sce_module/libc.prx`, `libSceFios2.prx` and `samples/hello_world/sce_sys/about/right.sprx` are copied from the toolchain sample into the package | Root toolchain `LICENSE` and README (in the external toolchain tree) state GPL-3.0 (GPLv3); accompanying LLVM binaries are Apache-2.0 (LLVM). `PkgTool.Core`/`LibOrbisPkg` packaging tools are LGPL-3.0-only per `bin/README.md`/orbis-compat `NOTICE.md` (build-time only unless redistributed). GPL-3.0 obligations apply to linked sample `graphics.cpp` and copied toolchain sample files; the exact tag/commit/release asset are recorded in `docs/source-offer/README.md`, and the complete toolchain/sample source tree is covered by the written source offer in `LEGAL.md`. |
| orbis-compat | PS4 compatibility layer/CRT/headers linked into native PRXs (`orbis_log.o`, `orbis_mmap.o`, `crt/crtlib.o`, `liborbis-compat.a`, include headers) | MIT per `LICENSE` (Copyright (c) 2026 Mikołaj Mikołajczyk), except `include/sys/ioccom.h` (BSD-3-Clause). Its `cmake/orbis-tls.ld` moved to orbis-porting-kit under GPL-3.0-only. Its `licenses/` directory carries additional notices (Mesa MIT, musl MIT, compiler-rt/libcxx/libcxxabi/libunwind Apache-2.0 with LLVM exception, SDL/stb/zlib, FTL, GPL/LGPL texts); the package does not currently include `orbis-compat/licenses/`. |
| orbis-porting-kit (opk) | `cmake/orbis-tls.ld` Orbis TLS linker script used in PRX link recipes | MIT per `LICENSE`, except `cmake/orbis-tls.ld`, which is GPL-3.0-only (derivative of OpenOrbis `link.x` with no linking exception). The kit notes that a linker script directs the linker and is not linked into output, but anyone shipping binaries should verify this with counsel and retain the license/notice. The exact `orbis-tls.ld` and its license are published in `docs/source-offer/orbis-tls/` (upstream commit `213b0c38ff25ea7ca402c8844a6494086d0f1cae`). |
| Mesa PS4 (RADV/Orbis, RADV Vulkan, gallium/zink/EGL, addrlib, amd_common) | Static Mesa libraries linked into `assets/libvulkan.so.1` and `assets/libSDL3.so`; local MIT-licensed Orbis patches in `~/ps4/src/mesa-ps4` include `src/vulkan/wsi/wsi_orbis.c`, `src/amd/common/ac_orbis_drm.c`, `src/amd/common/nir/ac_nir_lower_mem_access_bit_sizes.c` (GFX6/7 SMEM clamp), NIR fixes and `nir_serialize.c` repair | Mesa core is MIT; per-file SPDX identifiers vary and Mesa's external `licenses/` directory contains MIT, Apache-2.0, BSL-1.0, GPL-1.0-or-later, GPL-2.0-only and SGI-B-2.0 plus Linux-Syscall-Note, with `docs/license.rst` explaining per-component terms. Linked directories inspected (`src/amd`, `src/gallium/drivers/zink`, `src/gallium/frontends/dri`, `src/egl`, `src/vulkan/wsi`, `src/util`, `src/compiler/nir`, `src/mesa`) carry MIT SPDX in the checked files, but do not assume the group is all MIT—reproduce the notices/copyright lines for components actually linked and include Mesa `licenses/` texts. Local Orbis patch files carry `Copyright 2026 Mikołaj Mikołajczyk` / SPDX MIT. The external Mesa tree is not in this repo; the local Orbis patch diff against upstream `orbis-ports/mesa-ps4` commit `1a59cc147b54e3970814b37313e2f27357672e9d` is published at `docs/source-offer/mesa-ps4-local-orbis-patches.patch`. |
| zlib 1.3.1 | Mesa's pinned `subprojects/zlib-1.3.1` static library linked into `assets/libSDL3.so` and `assets/libvulkan.so.1` (and separate zlib legal notices inside the OpenJDK runtime bundle) | zlib license, Copyright (C) 1995-2024 Jean-loup Gailly and Mark Adler; preserve notice/attribution in binary documentation. |
| Orbis OpenJDK 25 runtime + project-owned `jdk.net.BsdSocketOptions` / resolver configuration / `java.desktop` font patches | Runtime at `/data/tessel/jre/25` loaded by `src/jvm_runner.cpp`; from 1.06 bundled in the `.pkg` as `assets/jre-runtime.bundle` and extracted by the launcher. Runtime `legal/` files are included in the bundle; JDK source is not in this repo. The patch classes (`jdkpatch/jdk/net/BsdSocketOptions.class`, `jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class`, `jdkpatch/desktop/sun/font/PlatformFontInfo.class`) are project-owned GPL-3.0-only code; sources are `docs/source-offer/jdkpatch/jdk/net/BsdSocketOptions.java` (compiles byte-for-byte to the bundled class), `java/sun/net/dns/ResolverConfigurationImpl.java`, and `java/sun/font/PlatformFontInfo.java` (pre-1.6 launches pass `--patch-module=java.desktop=/data/tessel/jdkpatch/desktop`) | Bundle provenance: `jre/25/release` says `JAVA_VERSION="25.0.4"`; `jre/25/build-provenance.json` records source `https://github.com/battleblow/jdk25u.git`, base commit `b33cb4d762011f1671fe2f07ec76515aa596fe65`, Orbis port revision `ee087fb75371851ea84902086a4e6a72ca2dd044`, and `patches/25/0001-orbis-port.patch` SHA-256 `2e2785e0417df4f91013a064e7d38fc703a7c2d0b58742898cc7e93a3e9bebfc` (Temurin 25.0.2+10 boot JDK). OpenJDK is GPL-2.0 with the Classpath Exception (GPLv2+CE); `jre/25/legal/` contains the GPLv2/Classpath/Assembly Exception texts and third-party notices (FreeType, Mesa, zlib, ICU, etc.). Redistribution requires GPLv2+CE source/notice compliance, OpenJDK trademark guidance, and confirmation of provenance/license; the exact source location is recorded in `docs/source-offer/README.md`, and the complete runtime source tree is covered by the written source offer in `LEGAL.md`. Project code remains GPL-3.0-only. |
| LWJGL 3.4.3 | External source at `~/ps4/src/lwjgl3` (module version 3.4.3); builds `assets/liblwjgl.so`, `liblwjgl_opengl.so`, `liblwjgl_stb.so`, `liblwjgl_vma.so`; `liblwjgl_vma.so` embeds VMA 3.4.0 + LWJGL VMA bindings; `liblwjgl_stb.so` embeds stb modules; `liblwjgl.so` links libffi 3.8.3 | BSD-3-Clause (LWJGL; see `LICENSE.md` and full text below); libffi MIT-style; stb MIT/Unlicense; VMA MIT; Khronos header licenses where included. No LWJGL source or jars are vendored in this repo; `native/src/lwjgl_glue.c` and TLS/contract glue are project-owned. Binary distributions need the BSD-3 copyright/notice/disclaimer and subcomponent notices; do not use the LWJGL name to endorse this project. |
| LWJGL 3.4.1 | External source tag `3.4.1` (commit `b800ccffab14396fc529ddb6c931b7c5c5226763`) at `~/ps4/src/lwjgl3-3.4.1`; `assets/liblwjgl341.so`, `liblwjgl_opengl341.so`, `liblwjgl_stb341.so` built for the 26.1/26.2 native set; core links libffi 3.5.2 built against LWJGL's bundled 3.5.0 ABI headers | BSD-3-Clause (LWJGL 3.4.1); libffi notice (3.5.2 copyright 1996-2025); stb/Khronos notices. No LWJGL source vendored; build notes live in `.work/lwjgl341/BUILD_NOTES.md`/`build.sh` (not tracked). |
| LWJGL 3.2.2 (legacy) | External source at `~/ps4/src/lwjgl3-3.2.2`; `assets/liblwjgl322.so`, `liblwjgl_opengl322.so`, `liblwjgl_stb322.so` built for the legacy 1.16.5-era native set; core links dyncall; `liblwjgl_stb322.so` embeds stb | BSD-3-Clause (LWJGL 3.2.2); dyncall ISC notice; stb/Khronos notices; project-owned `glfw_shim.c`/`tinyfd_shim.c` are ABI glue, not GLFW/TinyFD source. |
| LWJGL 3.1.6 / 3.2.1 / 3.3.1–3.3.3 (experimental GLFW native sets) | External LWJGL source tags 3.1.6, 3.2.1, 3.3.1, 3.3.2 and 3.3.3 (plus generated JNI sources for 3.1.6 from the external `lwjgl3-generated` tree); `assets/liblwjgl316/321/331/332/333` and matching `liblwjgl_opengl*`/`liblwjgl_stb*` built externally; 3.1.6/3.2.1 cores link dyncall, 3.3.1–3.3.3 cores link libffi; all `stb` modules embed stb | BSD-3-Clause (LWJGL); dyncall ISC notice for 3.1.6/3.2.1; libffi MIT-style notice for 3.3.1–3.3.3; stb/Khronos notices. No LWJGL source vendored; `native/src/lwjgl316_threadlocal.c` is project-owned and replaces LWJGL 3.1.6's JVMTI-dependent ThreadLocalUtil native surface; `glfw_shim.c`/`tinyfd_shim.c` are project-owned ABI glue. |
| LWJGL 2 (LWJGL 2.9.x, 1.6.4–1.12.2 native set) | External official LWJGL source tag `lwjgl2.9.3` at `~/ps4/src/lwjgl2` (generator patched externally to emit direct JNI C for 157 GL and 3 AL classes) and official 2.9.4 sources jar reference for API compilation; generated JNI wrapper C (`extgl` helpers included) is compiled with project-owned `native/src/lwjgl2_shim.c`/`lwjgl2_al.c`/`orbis_*.c` into `assets/liblwjgl2.so`; project-owned compat Java classes are under `java/org/lwjgl` and `java/org/tessel` and in `assets/tessel-lwjgl2-compat.jar` | BSD-3-Clause (LWJGL 2; `doc/LICENSE` in the `lwjgl2.9.3` tree reads Copyright (c) 2002-2008 Lightweight Java Game Library Project); generated `extgl.h`/`extgl.c` helpers also carry Mesa MIT (Copyright (C) 1999-2006 Brian Paul) and Lev Povalahev BSD-3 (Copyright (c) 2002, Lev Povalahev) notices. Include all three notices in binary distributions. The project does not vendor LWJGL source or official LWJGL 2 jars; official `lwjgl.jar`/`lwjgl_util.jar` are downloaded at runtime from Mojang's `libraries.minecraft.net`. Compat Java classes are project-owned GPL-3.0-only implementations of public LWJGL 2/AWT APIs. Do not imply LWJGL endorsement. |
| dyncall (linked into LWJGL 3.2.2, 3.2.1 and 3.1.6 cores) | External source at `~/ps4/src/dyncall` (LWJGL-CI mirror) provides the dynamic-call backend linked into `assets/liblwjgl322.so`, `liblwjgl321.so` and `liblwjgl316.so` | ISC-style permissive license, Copyright (c) 2007-2020 Daniel Adler and Tassilo Philipp; see full notice below. Reproduce notice in binary distributions. |
| GLFW (headers/ABI; project-owned shim) | `native/src/glfw_shim.c` implements the GLFW 3.3 C ABI for legacy LWJGL 3.2.2 and, behind compile-time guards, the 3.3+/3.4 API subset (`TESSEL_GLFW_EXTENDED`) and GLFW 3.4.1 IME/preedit + `GLFWVulkan` wrapper ABI (`TESSEL_GLFW_341`); compiled against `.work/glfwbuild/include/GLFW/glfw3.h` (GLFW 3.5 header copyright 2002-2006 Marcus Geelnard / 2006-2019 Camilla Löwy) and host SDL3 headers; `assets/libglfw322.so`, `libglfw340.so`, `libglfw341.so` are project shims, **not upstream GLFW** | GLFW is zlib-licensed (full notice below); the shipped `libglfw*.so` files are project-owned ABI glue over `libSDL3.so`, and binary distributions include no upstream GLFW library/source. Include the GLFW zlib attribution and do not imply GLFW endorsement. |
| SDL3 | Host SDL3 3.4.22 headers in `~/ps4/build-tessel/sdl/inc` (copyright 1997-2026 Sam Lantinga) used to build `native/src/sdl3_shim.c` and generated link-only stubs `native/src/sdl_stubs.c`; no SDL3 implementation is bundled or linked; `assets/libSDL3.so` is the project shim/stubs plus Mesa, not upstream SDL3 | SDL3 is zlib-licensed (full notice below). Include the SDL3/zlib notice in documentation for binary distributions. `sdl_stubs.c` states it is generated LWJGL SDL3 stub code and is project-owned (no SDL source copied); verify its provenance if redistributing modified versions. |
| OpenAL | `native/src/openal_fake.c` is a project-owned OpenAL 1.1-compatible mixer over `sceAudioOut`; `assets/libopenal.so` and `assets/libopenal341.so` are built from it (the `alsoft_get_version` symbol is only a compatibility stub returning `"1.0-tessel"`). No OpenAL Soft source or binary is in this repo/package | Project GPL-3.0-only; no OpenAL Soft license notice is required for the shipped PRXs. The OpenAL API/name is third-party; this project does not claim endorsement by the OpenAL project. If you build/link OpenAL Soft externally, follow its own license instead. |
| FreeType | Console `-lSceFreeType` system library (not redistributed) and external `assets/libfreetype.so` PRX built from `~/ps4/src/freetype` tag `VER-2-15-0` (FreeType 2.15.0) with zlib/brotli/bzip2/harfbuzz/png disabled; not vendored | FreeType License (FTL) or GPLv2+ (see FreeType `LICENSE.TXT`, `docs/FTL.TXT`, `docs/GPLv2.TXT`). FTL requires the FreeType credit/disclaimer in product documentation and retention of the FTL notice; the package currently does not include `docs/FTL.TXT` separately. Required credit line: "Portions of this software are copyright © 2026 The FreeType Project (https://freetype.org). All rights reserved." |
| shaderc | External host artifact/PRX `assets/libshaderc.so` built from `~/ps4/src/shaderc` (v2026.5 checkout at audit time; PRX reports glslang Khronos 16.7.0) using `libshaderc_combined.a`; includes static glslang, SPIRV-Tools and SPIRV-Headers | shaderc Apache-2.0; SPIRV-Tools Apache-2.0 (Copyright The Khronos Group Inc./Google/LunarG); SPIRV-Headers MIT/Khronos (Copyright 2015-2024 The Khronos Group Inc.); glslang 3-Clause BSD (Copyright 2015-2018 Google, Inc. and others), 2-Clause BSD/MIT and NVIDIA BSD-style notices per `third_party/LICENSE.glslang`. Binary distribution requires the Apache-2.0 license and applicable NOTICE/attribution content plus glslang/SPIRV notices; these full texts are not currently in this repo/package. |
| SPIRV-Cross | External host artifact/PRX `assets/libspirv-cross.so` built from unchanged upstream `~/ps4/src/SPIRV-Cross` (`vulkan-sdk-1.4.370.0`-based checkout), relinked for Orbis with project-owned `native/src/orbis_tls.c`, `native/src/orbis_contract.c`, orbis-compat objects and `native/patch_tls_relocs.py`; not vendored | Apache-2.0 (many files `Apache-2.0 OR MIT`, some MIT); `LICENSES/` also carries MIT, KhronosFreeUse and CC-BY-4.0 texts; project-owned Orbis glue GPL-3.0-only. Binary distribution requires the Apache-2.0 license, attribution and applicable `LICENSES/` notices; these full texts are not currently in this repo/package. |
| Vulkan Memory Allocator (VMA 3.4.0) | Embedded in `assets/liblwjgl_vma.so` with LWJGL VMA bindings (also referenced by the 3.4.1 set's existing shared PRX) | MIT license, Copyright (c) 2017-2018 Advanced Micro Devices, Inc.; full notice below. |
| stb | Embedded in every `assets/liblwjgl_stb*.so` (`stb_image`, `stb_image_resize2`, `stb_image_write`, `stb_truetype`, `stb_vorbis`, `stb_rect_pack`, `stb_dxt`, `stb_easy_font`, `stb_perlin` from LWJGL source) | Dual-licensed MIT or public domain (Unlicense), Copyright (c) 2017 Sean Barrett (and contributors as stated in each header); include attribution/license notice in binary documentation. |
| TinyFileDialogs | No upstream TinyFD code/library is bundled; `native/src/tinyfd_shim.c` compiles to `assets/liblwjgl_tinyfd322.so` and `assets/liblwjgl_tinyfd33.so` as project-owned JNI ABI stubs | Project GPL-3.0-only; TinyFileDialogs itself is zlib-licensed (see external LWJGL `tinyfd_license.txt`) but is not redistributed here. Include TinyFD's notice only if you build/link TinyFD itself. |
| JNA | Java-side JNA is not bundled; `native/src/jnidispatch.c` is a project-owned shim exporting minimal JNA-compatible JNI entry points (`libjnidispatch.so`); no JNA jar or source is redistributed | No JNA source copied here (the shim is own code). Any JNA jars downloaded by older Minecraft versions come from Mojang's libraries and remain under JNA's own license/notices; follow them if you redistribute those jars. |
| libffi | External libffi source/objects used with project `native/src/ffi_orbis.c`/`ffi_stub.c`, linked into `assets/liblwjgl.so` (3.4.3, libffi 3.8.3), `assets/liblwjgl341.so` (3.4.1, libffi 3.5.2) and the experimental 3.3.1–3.3.3 cores | MIT-style libffi license: Copyright (c) 1996-2025/2026 Anthony Green, Red Hat, Inc and others (3.5.2 says 1996-2025; 3.8.3 says 1996-2026); full notice below. No libffi source vendored in this repo; reproduce its notice in binary distributions. |
| clang / lld / LLVM | Build tools invoked by `Makefile`/PRX recipes | LLVM Apache-2.0 with LLVM exception (OpenOrbis toolchain README also notes accompanying LLVM binaries are Apache-2.0). Toolchain output/usage does not normally make the compiler part of the output; verify if distributing modified toolchain binaries. |

### Required third-party license/attribution texts

The following short texts are reproduced here because the corresponding code is
linked into packaged assets. Longer texts from the external trees (Apache-2.0
for shaderc/SPIRV-Cross/Mesa/LLVM, Mesa's `licenses/` collection, FreeType
`FTL.TXT`, glslang's composite notices, OpenJDK `legal/`) must also be included
with binary distributions; see the last section for what is still missing from
the current package.

#### LWJGL 3 (BSD-3-Clause)

Applies to LWJGL 3.4.3, 3.4.1, 3.2.2, 3.1.6, 3.2.1, 3.3.1–3.3.3 native modules.

```
Copyright (c) 2012-present Lightweight Java Game Library
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

- Redistributions of source code must retain the above copyright
  notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
  notice, this list of conditions and the following disclaimer in the
  documentation and/or other materials provided with the distribution.

- Neither the name Lightweight Java Game Library nor the names of
  its contributors may be used to endorse or promote products derived
  from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

#### LWJGL 2 (BSD-3-Clause)

The LWJGL 2 native set includes generated JNI wrapper code derived from
LWJGL 2 (LWJGL Project, `https://www.lwjgl.org/`). The project does not
vendor LWJGL source or official LWJGL jars; the notice below is required when
distributing binary PRXs containing the generated wrappers.

```
Copyright (c) 2002-2008 Lightweight Java Game Library Project. All rights reserved.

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
```

The external LWJGL 2 generated `extgl.h`/`extgl.c` helpers also carry these
notices:

```
Mesa 3-D graphics library
Version:  6.5.1

Copyright (C) 1999-2006  Brian Paul   All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
BRIAN PAUL BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

Copyright (c) 2002, Lev Povalahev
All rights reserved.

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright notice,
      this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright notice,
      this list of conditions and the following disclaimer in the documentation
      and/or other materials provided with the distribution.
    * The name of the author may be used to endorse or promote products
      derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,
OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
THE POSSIBILITY OF SUCH DAMAGE.
```

#### GLFW (zlib)

Applies to GLFW headers/ABI used to build the project-owned shim; no upstream
GLFW library is bundled.

```
Copyright (c) 2002-2006 Marcus Geelnard
Copyright (c) 2006-2019 Camilla Löwy <elmindreda@glfw.org>

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
```

#### SDL3 (zlib)

Applies to SDL3 headers used to build the project-owned shim/stubs.

```
Simple DirectMedia Layer
Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

#### zlib 1.3.1 (zlib)

```
Copyright (C) 1995-2024 Jean-loup Gailly and Mark Adler

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

#### dyncall (ISC-style)

```
Copyright (c) 2007-2020 Daniel Adler <dadler@uni-goettingen.de>,
                        Tassilo Philipp <tphilipp@potion-studios.com>

Permission to use, copy, modify, and distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
```

#### Vulkan Memory Allocator / VMA (MIT)

```
Copyright (c) 2017-2018 Advanced Micro Devices, Inc. All rights reserved.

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
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

#### libffi (MIT-style)

```
libffi - Copyright (c) 1996-2026  Anthony Green, Red Hat, Inc and others.
See source files for details.

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
``Software''), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED ``AS IS'', WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

The libffi 3.5.2 tree (used for the LWJGL 3.4.1 core) carries the same text
with `Copyright (c) 1996-2025`.

#### orbis-compat (MIT)

```
Copyright (c) 2026 Mikołaj Mikołajczyk

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

`orbis-compat/include/sys/ioccom.h` is BSD-3-Clause (FreeBSD-derived); see the
external `orbis-compat/licenses/` directory for its text and other notices.

#### stb (MIT or public domain / Unlicense)

stb modules embedded in `liblwjgl_stb*.so` are Copyright (c) Sean Barrett and
contributors (for example `stb_truetype.h`/`stb_vorbis.c`/`stb_perlin.h`/
`stb_rect_pack.h`/`stb_image_write.h`/`stb_dxt.h`/`stb_easy_font.h` state
`Copyright (c) 2017 Sean Barrett`) and are offered under either the MIT
license or the public-domain Unlicense. Include the stb copyright and chosen
license notice with binary documentation; the complete dual-license text is
in each upstream stb header.

#### FreeType (FTL or GPLv2+)

`assets/libfreetype.so` is FreeType 2.15.0. If distributed under the FreeType
License, include the FTL text (`docs/FTL.TXT` in the FreeType source), preserve
the FreeType copyright notices, and include this credit in documentation:

```
Portions of this software are copyright © 2026 The FreeType Project
(https://freetype.org). All rights reserved.
```

Alternatively the GPLv2+ option may be used, but the FreeType License is the
option contemplated by this documentation.

#### Mesa PS4 and local Orbis patches

Mesa core files are generally MIT, but per-file SPDX licenses vary. Include the
Mesa `licenses/` directory (MIT, Apache-2.0, BSL-1.0, GPL-1.0-or-later,
GPL-2.0-only, SGI-B-2.0, Linux-Syscall-Note) and the applicable copyright
notices from the linked Mesa sources with binary distributions. Local Orbis
patch files in the external Mesa tree (`wsi_orbis.c`, `ac_orbis_drm.c`,
`ac_nir_lower_mem_access_bit_sizes.c`, and the NIR/serializer fixes) are
Copyright 2026 Mikołaj Mikołajczyk, SPDX-License-Identifier: MIT. The local
Mesa patch diff is published at
`docs/source-offer/mesa-ps4-local-orbis-patches.patch`.

#### OpenJDK runtime, shaderc/SPIRV-Cross and other longer notices

The OpenJDK runtime bundle ships its own `legal/` directory (including GPLv2,
Classpath Exception, Assembly Exception and third-party notices), which the
launcher extracts alongside the runtime. Shaderc/glslang/SPIRV-Tools/
SPIRV-Headers and SPIRV-Cross require their full Apache-2.0/BSD/MIT/NOTICE
files; FreeType requires the FTL text; Mesa requires its `licenses/` texts;
OpenOrbis and orbis-porting-kit require their GPL-3.0/MIT notices and
corresponding source. Those full texts are available in the external source
trees but are not all currently copied into this repository or the `.pkg`
(only `LICENSE`, `THIRD_PARTY_NOTICES.md`, `assets/OFL.txt` and the runtime's
own `legal/` notices are packaged). Local patch sources, `orbis-tls.ld` and
its license are published in `docs/source-offer/`; the complete external
OpenOrbis and OpenJDK source trees are covered by the written source offer in
`LEGAL.md`. Remaining long third-party license texts should still be added to
binary distributions and resolved with counsel before public release.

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
- **Third-party services, mod names and installers**:
  - **Fabric (Fabric Loader / Fabric API / Fabric Meta and Maven):** Tessel may
    query official Fabric metadata (`meta.fabricmc.net`) and download
    Fabric Loader libraries from `maven.fabricmc.net`, and optionally download
    `fabric-api` and its `.sha1` sidecar from `maven.fabricmc.net`, only on
    user request for a Fabric profile. No Fabric Loader, Fabric API, Fabric
    libraries or mods are bundled in this repository or the `.pkg`; installed
    files are written under `/data/tessel/fabric/` and the profile's `mods/`
    folder and remain third-party software under their own licenses and terms.
    Fabric names are used only for identification; no endorsement is implied.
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
- **Other marks**: OpenOrbis, Mesa, LWJGL, GLFW, SDL, FreeType, OpenAL, JNA,
  Fabric, Modrinth, Sodium, Iris, OptiFine, shaderc, SPIRV-Cross, TinyFileDialogs
  and other names are the property of their respective owners and are used only
  for identification/compatibility.
