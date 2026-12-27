# Round 11 / issue #5 — Tessel 1.18 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Round 11 / issue #5 is merged into `main` as the released **v1.18** (tag
`v1.18`; `fix-issue-5` deleted). It is a focused bug-fix and maintenance
release with no native PRX or staged asset changes from 1.16/1.17.

- **Issue #5 root cause:** Modrinth's 29-character
  `client_or_server_prefers_both` environment was silently truncated into the
  24-byte `ModrinthVersion.environment` buffer and rejected. The buffer is now
  40 bytes, overlong allowlisted fields fail parsing instead of truncating,
  newer client-compatible environment values are accepted, and unknown values
  are rejected with a clear log line naming the value.
- **Pinned-install fixes:** pinned validation errors now name the failed check
  (environment, loader, game version or hash) instead of a generic version
  mismatch; an existing Fabric API jar installed from the profile page is kept
  and reused instead of blocking the one-tap Sodium + Iris install. SHA-512,
  SHA-1 and size verification were not loosened.
- **Pin audit:** all 14 unique pinned version IDs (18 table rows) were checked
  against the live Modrinth API; every ID, project/version number, game
  version, release/listed status, Fabric loader, file size, SHA-512 and SHA-1
  matched. No pins moved.
- **Deferred maintenance:** applied/reviewed `THIRD_PARTY_NOTICES.md` against
  the packaged assets and updated stale source-availability notes to link
  `docs/source-offer/` and the `LEGAL.md` written offer; rewrote What's New;
  removed the stale `TESSEL_VERSION` fallback from `src/http_policy.h` (build
  error if undefined) and extended `tools/check_version.py`; corrected the
  Diagnostic logging description to list every verbose native log file.
- **Verification:** `make test` and `make check-version` pass (15 checks).
  Extracted package diff vs v1.17 is only `eboot.bin`,
  `THIRD_PARTY_NOTICES.md` and `param.sfo` version fields (`APP_VER`/`VERSION`
  1.18, `ATTRIBUTE=2`, plus generated `PUBTOOLINFO c_date` rollover).
  **Release package:** `IV0000-TESS00001_00-TESSEL0000000000.pkg` version 1.18,
  SHA-256 `24d01b2d73d623c41740e1b46263740aaa4709eb4112e318c419814caef9b2c4`
  (uploaded to `/data/pkg/`; FTP readback matched; exact copy
  `.work/v1.18_release_new.pkg`; GitHub release asset re-download verified).
  Hardware-confirmed on PS4 by the user: pinned Sodium + Iris install works
  with an existing profile-page Fabric API jar. Issue #5 replied to and closed.
