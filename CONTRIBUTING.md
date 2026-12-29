# Contributing to Tessel

Thanks for helping improve Tessel. Please keep changes small, focused and
consistent with the existing launcher/native layout.

## Before opening an issue

- Use the bug report or feature request form in `.github/ISSUE_TEMPLATE/`.
- Include the Tessel version, Minecraft version/profile type, PS4 model,
  firmware and GoldHEN version.
- For launch or performance bugs, include the `options patch:` line from
  `/data/tessel/launcher.log`, whether Diagnostic logging was enabled, and the
  relevant log paths.
- **Never paste Microsoft tokens, client IDs, `account.json` contents or
  private server addresses.** Redact logs before posting.

## Making a pull request

1. Fork the repository and create a focused branch.
2. Keep native PRX changes separate from launcher-only changes unless the fix
   requires both, and explain which libraries need rebuilding/relinking.
3. Run the host checks before opening the PR:

   ```sh
   make test
   python3 tools/check_version.py
   ```

   Use `export OO_PS4_TOOLCHAIN=$HOME/ps4/OpenOrbis/PS4Toolchain` for the
   package build; see `README.md` and `HANDOFF.md` for details.
4. Add or update host tests for non-trivial logic and keep docs/release notes in
   sync when behavior or versions change.
5. Do not include secrets, game files, build outputs, `kernel.bin`, `.pkg`
   files or third-party source checkouts.
6. Hardware results must be described accurately: only claim PS4 confirmation
   after testing on a console.

By contributing, you agree your changes are provided under the project's
license (GPL-3.0-only) and that any third-party code or binaries are compatible
and properly attributed in `THIRD_PARTY_NOTICES.md` / `LEGAL.md`.
