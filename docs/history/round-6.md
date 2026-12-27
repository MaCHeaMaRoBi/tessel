# Round 6 — Tessel 1.13 (hardware-confirmed)

[← History index](README.md) · [HANDOFF](../../HANDOFF.md)

Round 6 is merged into `main` at launcher/package version **1.13**,
hardware-confirmed on PS4 and released as **v1.13** (release package SHA-256
`7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`). It rebuilt
`assets/libSDL3.so` for the menu text-field click probe and
`assets/libglfw322.so`/`assets/libglfw340.so` for the modern I-beam cursor
click trigger (`native/src/glfw_shim.c`); the other 1.12 staged GLFW/TinyFD/
modern/legacy PRXs, rebuilt shared `libopenal.so`, other assets and runtime
bundle are reused byte-identical. `main` now holds released/hardware-confirmed
**v1.13**.

Commits on the branch (plus this docs/test-package version-bump commit):

- `a934992` `native-sync: include freetype in GLFW 3.3.2 native set`: maps the
  existing `libfreetype.so` into `natives-lwjgl/3.3.2/` too (previously only
  3.3.3 had it), fixing missing freetype for LWJGL `3.3.2` snapshots such as
  `24w03a`..`24w14potato`; host test updated in `tests/natives_sync_test.cpp`.
- `055eebf` `launcher: label versions Confirmed, Experimental or Not supported`:
  single authoritative `MC_CONFIRMED_VERSIONS` in `src/mc_version.cpp` (`26.4.1`,
  `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`, `1.21.11`),
  manifest-only status estimate for entries without cached version JSON,
  `Confirmed`/`Experimental`/`Not supported yet` labels in the Versions list and
  detail, and one-line experimental launch warning in the Play panel/profile
  detail/loading screen/launch log+status; tests in `mc_version_test.cpp` and
  `version_sweep_test.cpp`.
- `e9ca335` `launcher: add background GitHub release update checker`:
  `src/update_checker.{cpp,h}`, `tests/update_checker_test.cpp`, dedicated
  `api.github.com` update allowlist in `http_policy` + tests, **Settings → Check
  for updates** and **Settings → Quiet startup check** (saved atomically as
  `quiet_check=0/1` in `/data/tessel/update_check.cfg`, excluded from settings
  backup), quiet startup check default on and silent offline, manual check
  notices with release URL, no download/install, no tokens/account data, TLS
  verification on, background via `AsyncJob`, Makefile object/test wiring.
- `d0cea06` `native: open PS4 IME from Touchpad in menus` + `7551a2f`
  `native: auto-open IME when clicking menu text fields` + `b2fc650`
  `native: open menu IME immediately after click probe` + `db17c05`
  `native: open IME on I-beam text-field click` + `a28a945`
  `native: fix I-beam cursor token encoding`: `sdl3_shim.c` handles legacy
  GLFW clients by scheduling a Ctrl+A/C probe on the menu/cursor Cross press
  (+30 ms) and reusing probe-captured text as IME prefill when an EditBox
  consumes the clipboard path. For modern GLFW clients (`26.1-snapshot-7`,
  which requests the standard I-beam cursor for editable EditBoxes via
  `glfwCreateStandardCursor`/`glfwSetCursor`), `glfw_shim.c` keeps shape-aware
  cursor tokens and opens the IME with `SDL_StartTextInput` immediately after
  Minecraft's synchronous click/focus callback when a Cross click is over an
  I-beam field in cursor mode. (The first I-beam build accidentally masked the
  token's upper shape bits so `ibeam` stayed 0; fixed with full-width
  `0x100000 + shape` tokens.) Clicking Add Server's address or a Create World
  name field therefore opens the PS4 IME automatically; Touchpad press remains
  a manual fallback (`[sdl] menu touchpad -> StartTextInput`), and in-world
  Touchpad/chat triggers are unchanged. `tests/native_ime_trigger_test.py`
  checks the source wiring and `tests/whats_new_test.cpp` asserts the notes
  mention Touchpad. Rebuilt `assets/libSDL3.so` (SHA-256
  `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`),
  `assets/libglfw322.so` (`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`)
  and `assets/libglfw340.so` (`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`)
  using existing Orbis recipes and staged them flat. `libSDL3.so` can be
  updated by direct FTP; `libglfw340.so` is part of the content-verified
  optional GLFW sets, so the updated 1.13 package must be reinstalled for the
  launcher to sync it into `/data/tessel/natives-lwjgl/3.3.x/libglfw.so`
  (direct FTP alone would be replaced by the old package asset on next launch).

Behavior details:

- **Update checker**: HTTPS GET only to
  `https://api.github.com/repos/MaCHeaMaRoBi/tessel/releases/latest`; response
  capped at 64 KiB, redirects disabled, TLS verification left on; parses
  `tag_name` and validates `html_url` as
  `https://github.com/MaCHeaMaRoBi/tessel/releases/tag/<tag>`; numeric version
  compare supports `major.minor[.patch]`. No account/tokens are sent and nothing
  is downloaded or installed. Quiet startup results: available update shows a
  one-line status notice with URL; up-to-date logs only; failures/cancellation
  are silent in the UI. Manual checks show checking/available/up-to-date/failed/
  cancelled and the release URL in the Settings page. The checker is stopped in
  `stop_all_background_jobs()` before launch/teardown.
- **Snapshots in Versions**: `Versions` hides snapshot entries by default
  (`filter_versions_for_ui` uses `mc_version_visible_for_ui`); **Square** on the
  Versions page toggles Show/Hide snapshots so snapshot entries such as
  `24w03a`/`24w14potato` can be selected, labeled Confirmed/Experimental as
  applicable with the launch warning for Experimental versions. Input queue
  tracks Square release/press edges (no behavior change elsewhere).
- **Version status**: `MC_CONFIRMED_VERSIONS` now has 15 hardware-confirmed IDs
  (`26.4.1`, `26.3`, `1.16.5`, `1.13.2`, `1.14.2`, `1.20.1`, `1.20.4`,
  `1.21.11`, `24w03a`, `1.20.5`, `1.18.2`, `1.19.4`, `1.14 Pre-Release 3`,
  `1.14.3-pre1`, `26.1-snapshot-7`); only those IDs are `Confirmed`. Other IDs
  mapping to a supported native family are `Experimental` with the warning
  `Experimental: Minecraft <id> is not hardware-confirmed on PS4.`;
  unsupported/unknown families are `Not supported yet`. Manifest-only
  estimation is conservative; cached version JSON classification remains
  authoritative on launch/install. Labels are informational and do not change
  native-set selection or existing refusal behavior.
- **Same-version native content verification**: `src/natives_sync.cpp` now
  verifies every mapped native file by size + SHA-1 on a same-version sync too
  (required modern/legacy sets and optional GLFW sets), instead of trusting the
  version stamp. Reinstalling the same-version 1.13 package therefore refreshes
  stale installed copies such as `/data/tessel/natives-lwjgl/3.2.2/libglfw.so`,
  and `tests/natives_sync_test.cpp` covers same-size content mismatches for
  modern, legacy 3.2.2 (including `libglfw.so`), and optional sets.
- **Fresh-profile options fix (1.18.2 hardware testing)**: missing
  `options.txt` previously made `mc_options_apply_perf()` return without
  creating the file, so the first launch used Minecraft defaults (12/12 chunks,
  Fancy, 120 FPS). 1.18.2 took 346,985 ms to prepare spawn and logged repeated
  `Can't keep up!` (up to 15.6 s / 312 ticks behind). The launcher now creates
  `/data/tessel/games/<profile>/options.txt` with `renderDistance:6`,
  `simulationDistance:5`, `maxFps:60`, Fancy visuals kept and plan-aware
  graphics backend when missing; `tests/mc_launch_test.cpp` covers it.
- **Default profile RAM changed to 1024M**: `PROFILE_RAM_DEFAULT` is now 1024
  MB (UI presets remain 512/768/1024/1280/1536). Existing profiles without an
  explicit `ram=` line use 1024 MB on next launch; profiles with an explicit
  `ram=` keep it. This increases direct-memory use by ~256 MB and needs PS4
  stability/OOM revalidation (not yet hardware-confirmed). **Reverted to 768M
  after fresh-console 1.14 OOM reports (issue #2).**
- **Menu IME for GLFW versions (PS4 testing)**: 1.14 Pre-Release 3,
  1.14.3-pre1 and 26.1-snapshot-7 log checks confirmed launches were clean, but
  menu text fields (Add Server, Create World name) did not open the PS4 IME.
  Legacy Minecraft GLFW clients have no `StartTextInput` call; only in-game
  chat/command keys triggered the shim. The first Touchpad-only fallback was
  not discoverable (26.1-snapshot-7 log had no menu touchpad trigger).
  `sdl3_shim.c` probes Ctrl+A/C 30 ms after a menu Cross press
  (`[sdl] menu click probe -> StartTextInput`), while `glfw_shim.c` detects
  modern GLFW I-beam cursor requests and opens the IME directly on the I-beam
  click (`[glfw] I-beam field click -> SDL_StartTextInput`). Touchpad remains
  a manual fallback; field prefill/confirm/Return behavior is preserved.
  In-world Touchpad stays `Tab`; no layout mapping changes. Rebuilt
  `assets/libSDL3.so` (SHA-256
  `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97`),
  `assets/libglfw322.so` (`0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06`)
  and `assets/libglfw340.so` (`6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3`);
  other PRXs unchanged.
- **Prefilled redacted crash-report issue**: `src/crash_report.{cpp,h}` adds
  `crash_build_issue_url()`; **Settings → Crash report → Cross** opens a
  bounded `<= 1800`-byte GitHub new-issue URL with `title`/`body` prefilled
  from the viewer's redacted launch error, crash summary/log lines and
  Tessel/Minecraft versions; **Settings → Report a bug** opens the generic
  Tessel-version template. Fields are re-redacted and scrubbed of emails,
  IPv4 addresses and absolute paths; profile names/IDs, game dirs and log
  paths are omitted; title cap 110 bytes, 30 lines max/170 bytes each,
  UTF-8-safe percent-encoding; `launcher.log` logs only the base URL and
  length. Idea inspired by AliLauncher's CrashReport flow (MIT); independent
  code, no AliLauncher code copied. `tests/crash_report_test.cpp`
  (`test_issue_url`) covers caps/encoding/scrubbing/generic/UTF-8/small-buffer
  cases; `tests/whats_new_test.cpp` asserts the Round 6 note.
- **GLFW 3.3.2 freetype**: `GLFW_332_FILES` now includes
  `libfreetype.so` (shared, `verify_content=true`), using the existing staged
  1.12 `assets/libfreetype.so` (SHA-256
  `64895115a391a70a78caf335424a8fe4b3cb837809dd04484152bdad15159061`);
  no PRX rebuild. `natives_set_ready()` requires it in the 3.3.2 set.

### 26.1/26.2 feasibility audit (Area 1 result)

- **Decision: no-go for Round 6; deferred to staged future work.**
- `26.1`/`26.2` require LWJGL `3.4.1` with the **GLFW** backend, which needs
  mandatory GLFW 3.4.1 IME/preedit ABI support and `GLFWVulkan` wrappers that
  the current GLFW shim/PRX set does not implement. Not a cheap mapping:
  estimated as a multi-step future round requiring GLFW 3.4.1 shim/PRX work
  (IME/preedit callbacks, GLFWVulkan/loader wrappers), new staged native PRXs
  and a `26.1` runtime audit (FFM/unsafe compatibility risk on the Orbis OpenJDK).
  Both stay `Not supported yet` (including `26.1-snapshot-8+`, `26w14a`,
  `26.2` and `26.3-snapshot-1`..`3`).
- `26.3` modern snapshots that add `lwjgl-tinyfd`/`lwjgl-spng` modules were
  flagged as native-set gaps (no staged modules for them). Do not claim them as
  supported/confirmed; they classify as `Experimental` (modern SDL family) with
  this known caveat — recommend not testing them as supported or flagging any
  failure. `26.4.1`/`26.3` remain the confirmed modern SDL3 set.

### Round 6 host tests and recommended PS4 checks

Host verification (run on `round6`):

- `make test`: green, including `tests/update_checker_test.cpp`,
  `tests/http_policy_test.cpp` (dedicated update allowlist/release URL),
  `tests/mc_version_test.cpp` + `tests/version_sweep_test.cpp` (confirmed list,
  status labels, manifest estimates, experimental warnings),
  `tests/natives_sync_test.cpp` (same-version content verification for modern,
  legacy 3.2.2 `libglfw.so`, optional sets and 3.3.2 freetype mapping),
  `tests/whats_new_test.cpp`
  (Round 6 test-package notes), `tests/crash_report_test.cpp`
  (`test_issue_url`: bounded prefilled redacted GitHub issue URL),
  `tests/native_ime_trigger_test.py` (menu click/Touchpad IME trigger and
  in-world Touchpad/chat triggers), and `tests/version_check_test.py` (new
  check that README's hardware-confirmed list matches
  `MC_CONFIRMED_VERSIONS`).
- `make check-version`: green (`Makefile VERSION = 1.13`; version fallbacks,
  test expectation, README/HANDOFF/native README markers and confirmed-list
  consistency all pass). `.github/workflows/host-tests.yml` unchanged.

Recommended PS4 test order for the 1.13 test package (hardware confirmation):

1. Menu IME on `26.1-snapshot-7`, `1.14 Pre-Release 3` / `1.14.3-pre1` (and
   other GLFW versions): **reinstall the updated 1.13 package** (required to
   update the content-verified optional `libglfw340.so`/`libglfw322.so` sets),
   then click Add Server Server Name/Address or Create World name (no Touchpad
   needed), confirm the PS4 system keyboard opens automatically with R2/Cross,
   and verify the edited text replaces the field while in-world Touchpad still
   toggles player list (`Tab`) and D-pad right still opens chat/IME. Check
   `glfw.log` for `[glfw] I-beam field click -> SDL_StartTextInput`, `sdl.log`
   for `[sdl] menu click probe -> StartTextInput` (older clients), and a clean
   IME result. Touchpad with a focused field is an optional fallback
   (`[sdl] menu touchpad -> StartTextInput`).
2. `24w03a` or `24w14potato` (LWJGL `3.3.2`): verify `libfreetype.so` is synced
   into `/data/tessel/natives-lwjgl/3.3.2/`, the Experimental warning shows, and
   the game starts/renders text without missing-freetype errors.
3. `1.20.5` / `1.20.6` (LWJGL `3.3.3`): freetype/family regression check; both
   are Experimental (not confirmed).
4. `1.18.2` (legacy `3.2.2`): legacy set regression check on the latest package
   with the fresh-profile `options.txt` fix and 1024 MB RAM default; verify
   spawn speed and no OOM.
5. `1.19.4` (LWJGL `3.3.1`): retest on the latest package with the
   fresh-profile options fix and 1024 MB RAM; verify speed/no OOM.
6. `1.14 Pre-Release 3` (LWJGL `3.1.6`): Experimental boundary check plus menu
   text-field click/Touchpad IME regression.
7. `1.14.3-pre1` boundary: `pre1` maps to `3.2.1`, `1.14.3-pre2`/`1.14.3` maps
   to legacy `3.2.2`; verify status/warning, launch mapping and menu
   click/Touchpad IME.
8. `26.1-snapshot-7` (LWJGL `3.3.3`): Experimental warning/launch check; do not
   test `26.1`/`26.2` releases as supported (must stay `Not supported yet`).
9. Note the `26.3` snapshot `lwjgl-tinyfd`/`lwjgl-spng` module gap above; do not
   record those snapshots as confirmed without staged modules.

UI/update-checker hardware checks (no network/tokens in logs):

- Versions page: labels under each entry match the 15-ID confirmed list and
  Experimental/Not supported classifications; version detail status line; Square
  toggles snapshots so `24w03a`/`24w14potato` etc. are reachable.
- Profile detail/Play panel/loading screen/log: one-line
  `Experimental: Minecraft <id> is not hardware-confirmed on PS4.` warning for
  Experimental versions only; confirmed versions have no warning.
- Settings → Check for updates: manual online check returns up-to-date or
  available + release URL; offline/failure shows the manual failure notice;
  repeated checks do not block UI; launch/teardown stops the worker cleanly.
- Settings → Quiet startup check: toggle persists `quiet_check=0/1` in
  `/data/tessel/update_check.cfg` (atomic 0644), default on, offline startup
  check stays silent; available update shows notice with URL.
- `26.1`/`26.2` remain refused with `Not supported yet`; profile play count/
  crash report/launch marker are not touched by a refusal.

## Release summary (from old HANDOFF Active / known issues)

- **1.13 release (Round 6; hardware-confirmed)**: Round 6 adds the background
  GitHub release update checker + `update_check.cfg`, version
  Confirmed/Experimental/Not supported labels with experimental launch warnings
  (single 15-ID `MC_CONFIRMED_VERSIONS` list), snapshot toggle, GLFW 3.3.2
  `libfreetype.so` mapping fix, same-version native content verification for
  all sets, menu text-field IME trigger, console performance options/1024 MB
  RAM defaults, prefilled crash-report issue URL and the user-friendly README.
  `26.1`/`26.2` releases stay Not supported yet after the GLFW 3.4.1 audit;
  `26.3` snapshots with unstaged `lwjgl-tinyfd`/`lwjgl-spng` stay a known
  Experimental caveat. Released as **v1.13** with package SHA-256
  `7ac8d62af6659b27c743c04989ba05b37c0c13f3d05ed58d465e67221b95f3a1`.

## Host-testable seams (from old HANDOFF Key technical facts)

- Round-6 host-testable seams: `src/mc_version.{cpp,h}`
  (`MC_CONFIRMED_VERSIONS`, manifest-only status estimate/labels and
  experimental warning), `src/update_checker.{cpp,h}` (GitHub latest-release
  JSON/URL/version parsing, allowlist request shape, `AsyncJob` worker states,
  `/data/tessel/update_check.cfg` load/save/cycle), `src/http_policy.{cpp,h}`
  (dedicated `api.github.com` release API allowlist + `github.com` release page
  URL validation), `src/natives_sync.cpp` (GLFW 3.3.2 freetype mapping) and
  `src/whats_new.cpp` (Round 6 test-package notes). `make test` adds
  `tests/update_checker_test.cpp`, extends `http_policy_test.cpp`,
  `mc_version_test.cpp`, `version_sweep_test.cpp`, `natives_sync_test.cpp` and
  `whats_new_test.cpp`, and `tools/check_version.py`/
  `tests/version_check_test.py` check the README hardware-confirmed list
  against `MC_CONFIRMED_VERSIONS`.

## Rebuilt 1.13 PRX hashes (from old HANDOFF environment list)

    - **Round 6 (released in 1.13; hardware-confirmed) rebuilt PRXs:**
      - `assets/libSDL3.so` = `d97705d473245f7c6d721847c6ae61c1eb69008d0b633183d69034343f14eb97` (replaces 1.12 `bec8ff...`)
      - `assets/libglfw322.so` = `0e4bf6cbb3ad825360d9d49ebf65ca9d6fe2b60260ce7ecfcd3b4c97a564bd06` (replaces 1.12 `cabcaf...`)
      - `assets/libglfw340.so` = `6ec3ae1c579781e4bbd7eeebf07a447fc79ec6ce02dd0910ac668c1905b68ad3` (replaces 1.12 `f8d09f...`)

## Release packaging note (from old HANDOFF Next steps)

The fresh build from the released source matched the console-tested package's extracted contents (44/44 files), and after the console install every `/data/tessel/natives*/` file matched the staged `assets/` (including `natives-lwjgl/3.2.2/libglfw.so`). The exact tested package is preserved at `.work/round6_1.13_uploaded.pkg`.
