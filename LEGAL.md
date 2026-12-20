# Legal and disclaimer notes

This file is a project notice, not legal advice. Consult qualified counsel
before public release or commercial distribution, especially for the
toolchain/binary-distribution questions described in `THIRD_PARTY_NOTICES.md`.

## Independent project and trademarks

This is an independent community project. It is not affiliated with, endorsed
by, or sponsored by Microsoft Corporation, Mojang Studios, Sony Interactive
Entertainment, PlayStation, OpenOrbis, Mesa, LWJGL, SDL, FreeType, OpenAL,
JNA, or any other third party. "Minecraft", "PlayStation", "PS4", "Orbis",
"GoldHEN" and other names are trademarks or marks of their respective owners
and are used only for identification and interoperability.

## No game files, runtime binaries, or console SDK binaries

This repository does not contain or distribute:

- Minecraft: Java Edition game files (`client.jar`, libraries, assets, or
  other Minecraft content);
- Microsoft/Mojang account credentials, tokens, or client secrets;
- OpenJDK runtime binaries;
- Sony proprietary SDK/console binaries or kernel/exploit code.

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
