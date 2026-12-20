## Summary

<!-- What changed and why. Link related issues (e.g. Fixes #123). -->

## Checklist

- [ ] Code is my own work or properly licensed; any new third-party code/dependency is compatible with **GPL-3.0-only** and noted in `THIRD_PARTY_NOTICES.md` / `LEGAL.md` as needed.
- [ ] No bundled Minecraft game files, OpenJDK runtime binaries, Sony/Orbis SDK binaries or other unlicensed binaries are added.
- [ ] No secrets, Microsoft tokens, client IDs, private server addresses or user account data are committed or logged.
- [ ] `make test` passes (host-side helper self-checks) and relevant docs/notes are updated.
- [ ] Hardware testing is described accurately: PS4 results are only claimed as confirmed after the user confirms them on the console.
- [ ] Package/PRX deployment notes are included if packaging or native PRXs changed (e.g. `.pkg` in `/data/pkg/`, PRX updates in `/data/tessel/natives/`, FTP readback/SHA-256 verification, and which native libraries need rebuilding/relinking).
