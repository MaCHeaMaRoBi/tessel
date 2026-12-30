#!/usr/bin/env python3
"""Check that the Tessel release version is consistent across the repo.

The comparison is anchored on `VERSION := X` in the root Makefile. Checks
cover the build/launcher fallbacks, the launcher host test expectation, and
the explicit current-release markers in README.md, docs/RELEASES.md,
HANDOFF.md and native/README.md. The latest stable release markers are
checked against `STABLE_VERSION` (which can differ from `VERSION` while a
pre-release is current). Historical release notes and unrelated test
fixture version arguments are intentionally ignored.
"""
import argparse
import re
import sys
from pathlib import Path

VERSION_RE = re.compile(r"^\d+\.\d{2}$")
STABLE_VERSION = "1.24"

# docs/VERSIONS.md's authoritative hardware-confirmed list and the C array it mirrors.
# Version IDs may contain spaces (for example "1.14 Pre-Release 3").
EXPECTED_CONFIRMED_VERSIONS = [
    "26.4.1", "26.3", "1.16.5", "1.13.2",
    "1.14.2", "1.20.1", "1.20.4", "1.21.11",
    "24w03a", "1.20.5", "1.18.2", "1.19.4",
    "1.14 Pre-Release 3", "1.14.3-pre1", "26.1-snapshot-7",
    "26.1", "26.2", "1.12.2", "1.7.10", "1.6.4",
    "1.5.2", "1.4.7", "1.3.2", "1.2.5", "1.1", "1.0",
    "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",
]
VERSIONS_CONFIRMED_RE = re.compile(
    r"\*\*Hardware-confirmed \(matches `MC_CONFIRMED_VERSIONS`\):\*\* "
    r"([0-9A-Za-z._ -]+(?:, [0-9A-Za-z._ -]+)*)"
)
MC_CONFIRMED_RE = re.compile(
    r"const char \*const MC_CONFIRMED_VERSIONS\[\]\s*=\s*\{(.*?)\};",
    re.DOTALL,
)

# (label, relative path, regex, flags, expected match count, version target)
# Each regex has one capture group with the version string. "current" checks
# against Makefile VERSION; "stable" checks against STABLE_VERSION.
SITE_CHECKS = [
    (
        "Makefile VERSION",
        "Makefile",
        r"^VERSION[ \t]*:=[ \t]*([^ \t\r\n#]+)",
        re.MULTILINE,
        1,
        "current",
    ),
    (
        "TESSEL_VERSION fallback",
        "src/mc_launch.cpp",
        r'^#define[ \t]+TESSEL_VERSION[ \t]+"([^"]*)"',
        re.MULTILINE,
        1,
        "current",
    ),
    (
        "TESSEL_VERSION fallback",
        "src/launcher_ui.h",
        r'^#define[ \t]+TESSEL_VERSION[ \t]+"([^"]*)"',
        re.MULTILINE,
        1,
        "current",
    ),
    (
        "launcher.version expectation",
        "tests/mc_launch_test.cpp",
        r"-Dminecraft\.launcher\.version=([0-9A-Za-z._-]+)",
        0,
        2,
        "current",
    ),
    (
        "current release/test-package/pre-release heading",
        "docs/RELEASES.md",
        r"\*\*v?(\d+\.\d+) (?:release|test package|pre-release):\*\*",
        0,
        1,
        "current",
    ),
    (
        "current package marker",
        "docs/RELEASES.md",
        r"launcher/package\s+version \*\*v?(\d+\.\d+)\*\*",
        re.DOTALL,
        1,
        "current",
    ),
    (
        "README latest release badge",
        "README.md",
        r"latest_release-v(\d+\.\d+)",
        0,
        1,
        "stable",
    ),
    (
        "stable release status row",
        "docs/RELEASES.md",
        r"Stable release \| \*\*v?(\d+\.\d+)\*\*",
        0,
        1,
        "stable",
    ),
    (
        "README latest stable install version",
        "README.md",
        r"latest stable \*\*v?(\d+\.\d+)\*\* release",
        0,
        1,
        "stable",
    ),
    (
        "HANDOFF current launcher/package version",
        "HANDOFF.md",
        r"current launcher/package\s+version is \*\*v?(\d+\.\d+)\*\*",
        re.DOTALL,
        1,
        "current",
    ),
    (
        "native/README current package marker",
        "native/README.md",
        r"for package version \*\*v?(\d+\.\d+)\*\*",
        0,
        1,
        "current",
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

    for label, rel, pattern, flags, expected_count, target in SITE_CHECKS:
        path = root / rel
        if not path.is_file():
            results.append((False, f"{rel} ({label})", "missing file"))
            continue
        site_text = path.read_text(encoding="utf-8")
        expected = version if target == "current" else STABLE_VERSION
        found = list(re.finditer(pattern, site_text, flags))
        if not found:
            results.append((False, f"{rel} ({label})", f"missing marker (expected {expected})"))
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
            if got != expected:
                ok = False
                details.append(f"expected {expected}, found {got}")
            else:
                details.append(got)
        site = f"{rel}:{line_number(site_text, found[0].start())} ({label})"
        results.append((ok, site, "; ".join(details)))

    # src/http_policy.h must not keep a stale fallback version; the build must
    # provide TESSEL_VERSION and a missing definition must be a compile error.
    policy_path = root / "src" / "http_policy.h"
    if not policy_path.is_file():
        results.append((False, "src/http_policy.h (TESSEL_VERSION guard)", "missing file"))
    else:
        policy_text = policy_path.read_text(encoding="utf-8")
        fallback = re.search(
            r"^#define[ \t]+TESSEL_VERSION\b", policy_text, re.MULTILINE
        )
        guard = re.search(
            r"^#ifndef[ \t]+TESSEL_VERSION[ \t]*\r?\n[ \t]*#error\b",
            policy_text,
            re.MULTILINE,
        )
        if fallback:
            results.append(
                (
                    False,
                    f"src/http_policy.h:{line_number(policy_text, fallback.start())} (TESSEL_VERSION guard)",
                    "fallback #define TESSEL_VERSION must not exist; define it via the build",
                )
            )
        elif not guard:
            results.append(
                (
                    False,
                    "src/http_policy.h (TESSEL_VERSION guard)",
                    "missing #ifndef TESSEL_VERSION / #error build guard",
                )
            )
        else:
            results.append(
                (
                    True,
                    f"src/http_policy.h:{line_number(policy_text, guard.start())} (TESSEL_VERSION guard)",
                    "#error when TESSEL_VERSION is undefined",
                )
            )

    # The newest README "What's new" section heading must match VERSION; older
    # sections remain as historical release notes.
    readme_path = root / "README.md"
    if readme_path.is_file():
        readme_text = readme_path.read_text(encoding="utf-8")
        whats_new = list(
            re.finditer(
                r"^### .*What's new in (\d+\.\d+)\s*$", readme_text, re.MULTILINE
            )
        )
        if not whats_new:
            results.append(
                (
                    False,
                    "README.md (current What's new heading)",
                    "missing '### ... What's new in X' heading",
                )
            )
        else:
            latest = whats_new[-1]
            got = latest.group(1)
            site = (
                f"README.md:{line_number(readme_text, latest.start())} "
                "(current What's new heading)"
            )
            if got != version:
                results.append((False, site, f"expected {version}, found {got}"))
            elif sum(1 for m in whats_new if m.group(1) == version) != 1:
                results.append(
                    (False, site, f"expected one What's new heading for {version}")
                )
            else:
                results.append((True, site, got))

    # The docs/VERSIONS.md hardware-confirmed list must exactly match the
    # single authoritative MC_CONFIRMED_VERSIONS array in src/mc_version.cpp.
    versions_path = root / "docs" / "VERSIONS.md"
    mcver_path = root / "src" / "mc_version.cpp"
    if not versions_path.is_file():
        results.append((False, "docs/VERSIONS.md (confirmed versions)", "missing file"))
    elif not mcver_path.is_file():
        results.append(
            (False, "src/mc_version.cpp (confirmed versions)", "missing file")
        )
    else:
        versions_text = versions_path.read_text(encoding="utf-8")
        mcver_text = mcver_path.read_text(encoding="utf-8")
        rm = VERSIONS_CONFIRMED_RE.search(versions_text)
        cm = MC_CONFIRMED_RE.search(mcver_text)
        if not rm:
            results.append(
                (
                    False,
                    "docs/VERSIONS.md (confirmed versions)",
                    "missing **Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** marker",
                )
            )
        elif not cm:
            results.append(
                (
                    False,
                    "src/mc_version.cpp (confirmed versions)",
                    "missing MC_CONFIRMED_VERSIONS array",
                )
            )
        else:
            versions_list = rm.group(1).split(", ")
            mc_list = re.findall(r'"([^"]+)"', cm.group(1))
            site = (
                f"docs/VERSIONS.md:{line_number(versions_text, rm.start())} "
                "(confirmed versions)"
            )
            if versions_list == mc_list:
                results.append((True, site, ", ".join(versions_list)))
            else:
                results.append(
                    (
                        False,
                        site,
                        f"VERSIONS list {versions_list!r} != MC_CONFIRMED_VERSIONS {mc_list!r}",
                    )
                )
            if mc_list == EXPECTED_CONFIRMED_VERSIONS:
                results.append(
                    (
                        True,
                        "tools/check_version.py (expected confirmed versions)",
                        ", ".join(mc_list),
                    )
                )
            else:
                results.append(
                    (
                        False,
                        "tools/check_version.py (expected confirmed versions)",
                        f"MC_CONFIRMED_VERSIONS {mc_list!r} != expected {EXPECTED_CONFIRMED_VERSIONS!r}",
                    )
                )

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
