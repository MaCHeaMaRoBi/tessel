# Legal and disclaimer notes

This file is a project notice, not legal advice. Consult qualified counsel
before public release or commercial distribution, especially for the
toolchain/binary-distribution questions described in `THIRD_PARTY_NOTICES.md`.

## Independent project and trademarks

This is an independent community project. It is not affiliated with, endorsed
by, or sponsored by Microsoft Corporation, Mojang Studios, Sony Interactive
Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL,
JNA, Modrinth, Sodium, Iris, OptiFine, or any other third party. "Minecraft",
"PlayStation", "PS4", "Orbis", "GoldHEN" and other names are trademarks or
marks of their respective owners and are used only for identification and
interoperability.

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
them to `/data/tessel/jre/25/` and `/data/tessel/jdkpatch/` on first launch. OpenJDK is
distributed under GPL-2.0 with the Classpath Exception (GPLv2+CE); the runtime's
`legal/` notices are included in the bundle and extracted with it. The JDK
sources are not in this repository. Anyone redistributing or modifying the
package must comply with GPLv2+CE source/notice obligations and OpenJDK
trademark guidance, and confirm the runtime build's provenance/license. The
project's own source code remains GPL-3.0-only.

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

See `THIRD_PARTY_NOTICES.md` for third-party components and attribution. In
particular:

- `third_party/cJSON.*` is MIT-licensed; see `third_party/cJSON.LICENSE`.
- `assets/font.ttf` is Gontserrat Regular under the SIL Open Font License 1.1;
  see `assets/OFL.txt`.
- The build uses the externally installed OpenOrbis PS4 Toolchain (GPL-3.0 per
  its LICENSE/README), orbis-compat/orbis-porting-kit (MIT with specific
  BSD-3/GPL-3.0 exceptions), Mesa (mostly MIT, per-file licenses vary), and
  other externally built libraries. Review `THIRD_PARTY_NOTICES.md` and include
  applicable notices/licenses with any binary distribution.
- The Round 8 LWJGL 2.9.x bridge includes generated JNI wrappers derived from
  LWJGL 2 (BSD-3-Clause, LWJGL Project); include the LWJGL BSD-3 notice and
  disclaimer with binary distributions. Official LWJGL 2 jars are downloaded at
  runtime from Mojang and are not bundled.

## Project license

This project's own source code is licensed under the **GNU General Public
License, version 3 (GPL-3.0-only)**. The full license text is in `LICENSE`.
Third-party components and build/runtime dependencies remain under their own
licenses; see `THIRD_PARTY_NOTICES.md`. Because the build uses GPL-3.0
OpenOrbis sample/toolchain pieces, keep the corresponding source and notices
available with any binary distribution.

## Offline/local profile path

The public build keeps the "Play Offline" local-profile path for local/offline
use. It does not bundle game files, provide online services, or grant any
rights to Minecraft. You are responsible for owning a legitimate copy of
Minecraft: Java Edition and complying with its EULA and Microsoft's terms; do
not use this project or describe it as a way to bypass ownership, licensing,
or access controls.
