#!/usr/bin/env python3
"""Check that the Tessel release version is consistent across the repo.

The comparison is anchored on `VERSION := X` in the root Makefile. Checks
cover the build/launcher fallbacks, the launcher host test expectation, and
the explicit current-release markers in README.md, HANDOFF.md and
native/README.md. Historical release notes and unrelated test fixture version
arguments are intentionally ignored.
"""
import argparse
import re
import sys
from pathlib import Path

VERSION_RE = re.compile(r"^\d+\.\d{2}$")

# (label, relative path, regex, flags, expected match count)
# Each regex has one capture group with the version string.
SITE_CHECKS = [
    (
        "Makefile VERSION",
        "Makefile",
        r"^VERSION[ \t]*:=[ \t]*([^ \t\r\n#]+)",
        re.MULTILINE,
        1,
    ),
    (
        "TESSEL_VERSION fallback",
        "src/mc_launch.cpp",
        r'^#define[ \t]+TESSEL_VERSION[ \t]+"([^"]*)"',
        re.MULTILINE,
        1,
    ),
    (
        "TESSEL_VERSION fallback",
        "src/launcher_ui.h",
        r'^#define[ \t]+TESSEL_VERSION[ \t]+"([^"]*)"',
        re.MULTILINE,
        1,
    ),
    (
        "launcher.version expectation",
        "tests/mc_launch_test.cpp",
        r"-Dminecraft\.launcher\.version=([0-9A-Za-z._-]+)",
        0,
        1,
    ),
    (
        "README current release/test-package heading",
        "README.md",
        r"\*\*v?(\d+\.\d+) (?:release|test package):\*\*",
        0,
        1,
    ),
    (
        "README current package marker",
        "README.md",
        r"launcher/package\s+version \*\*v?(\d+\.\d+)\*\*",
        re.DOTALL,
        1,
    ),
    (
        "HANDOFF current launcher/package version",
        "HANDOFF.md",
        r"current launcher/package\s+version is \*\*v?(\d+\.\d+)\*\*",
        re.DOTALL,
        1,
    ),
    (
        "native/README current package marker",
        "native/README.md",
        r"for package version \*\*v?(\d+\.\d+)\*\*",
        0,
        1,
    ),
]


def line_number(text, pos):
    return text.count("\n", 0, pos) + 1


def check_root(root):
    root = Path(root).resolve()
    results = []  # (ok, site, detail)

    makefile = root / "Makefile"
    if not makefile.is_file():
        return [(False, "Makefile VERSION", "missing file: Makefile")], None

    text = makefile.read_text(encoding="utf-8")
    m = re.search(SITE_CHECKS[0][2], text, SITE_CHECKS[0][3])
    if not m:
        return [(False, "Makefile VERSION", "missing VERSION := ... in Makefile")], None
    version = m.group(1)
    if not VERSION_RE.match(version):
        return [
            (
                False,
                f"Makefile:{line_number(text, m.start())} VERSION format",
                f"invalid version {version!r} (expected digits.digits, e.g. 1.09)",
            )
        ], version

    for label, rel, pattern, flags, expected_count in SITE_CHECKS:
        path = root / rel
        if not path.is_file():
            results.append((False, f"{rel} ({label})", "missing file"))
            continue
        site_text = path.read_text(encoding="utf-8")
        found = list(re.finditer(pattern, site_text, flags))
        if not found:
            results.append((False, f"{rel} ({label})", f"missing marker (expected {version})"))
            continue
        if len(found) != expected_count:
            results.append(
                (
                    False,
                    f"{rel} ({label})",
                    f"expected {expected_count} marker(s), found {len(found)}",
                )
            )
            continue
        ok = True
        details = []
        for match in found:
            got = match.group(1)
            if got != version:
                ok = False
                details.append(f"expected {version}, found {got}")
            else:
                details.append(got)
        site = f"{rel}:{line_number(site_text, found[0].start())} ({label})"
        results.append((ok, site, "; ".join(details)))

    return results, version


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        default=str(Path(__file__).resolve().parent.parent),
        help="repository root (default: parent of tools/)",
    )
    args = parser.parse_args()

    results, version = check_root(args.root)
    failures = 0
    if version is not None:
        print(f"version-check: Makefile VERSION = {version}")
    for ok, site, detail in results:
        status = "OK  " if ok else "FAIL"
        if not ok:
            failures += 1
        print(f"{status:4} {site}: {detail}")

    if failures:
        print(f"version-check: FAILED ({failures} of {len(results)} checks)", file=sys.stderr)
        return 1
    print(f"version-check: OK ({len(results)} checks)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
