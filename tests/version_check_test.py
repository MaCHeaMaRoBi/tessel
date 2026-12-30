#!/usr/bin/env python3
"""Host self-check for tools/check_version.py and the CI workflow."""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "tools" / "check_version.py"
WORKFLOW = ROOT / ".github" / "workflows" / "host-tests.yml"

FIXTURE_FILES = [
    "Makefile",
    "src/mc_launch.cpp",
    "src/launcher_ui.h",
    "src/http_policy.h",
    "src/mc_version.cpp",
    "tests/mc_launch_test.cpp",
    "README.md",
    "docs/RELEASES.md",
    "docs/VERSIONS.md",
    "HANDOFF.md",
    "native/README.md",
    "tools/check_version.py",
]


def make_fixture(tmp):
    root = Path(tmp) / "repo"
    for rel in FIXTURE_FILES:
        dst = root / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / rel, dst)
    return root


def run_checker(root):
    return subprocess.run(
        [sys.executable, str(root / "tools" / "check_version.py"), "--root", str(root)],
        capture_output=True,
        text=True,
        timeout=30,
    )


def mutate_and_expect_fail(root, rel, old, new, needle):
    path = root / rel
    original = path.read_text(encoding="utf-8")
    assert old in original, f"{rel}: fixture text not found: {old!r}"
    path.write_text(original.replace(old, new, 1), encoding="utf-8")
    try:
        r = run_checker(root)
        assert r.returncode != 0, f"{rel}: expected failure after mutating {old!r}"
        output = r.stdout + r.stderr
        assert "FAIL" in output, output
        assert needle in output, f"{rel}: report missing {needle!r}:\n{output}"
    finally:
        path.write_text(original, encoding="utf-8")


def test_valid_tree():
    r = run_checker(ROOT)
    assert r.returncode == 0, r.stdout + r.stderr
    assert "version-check: OK" in r.stdout
    assert "Makefile VERSION = " in r.stdout


def test_site_mutations(tmp):
    root = make_fixture(tmp)
    r = run_checker(root)
    assert r.returncode == 0, r.stdout + r.stderr

    mutate_and_expect_fail(
        root,
        "Makefile",
        "VERSION    := 1.25",
        "VERSION    := 1.08",
        "Makefile",
    )
    mutate_and_expect_fail(
        root,
        "src/mc_launch.cpp",
        '#define TESSEL_VERSION "1.25"',
        '#define TESSEL_VERSION "1.08"',
        "src/mc_launch.cpp",
    )
    mutate_and_expect_fail(
        root,
        "src/launcher_ui.h",
        '#define TESSEL_VERSION "1.25"',
        '#define TESSEL_VERSION "1.08"',
        "src/launcher_ui.h",
    )
    mutate_and_expect_fail(
        root,
        "src/http_policy.h",
        '#ifndef TESSEL_VERSION\n#error "TESSEL_VERSION must be defined by the build (Makefile -DTESSEL_VERSION=...)"\n#endif',
        '#ifndef TESSEL_VERSION\n#define TESSEL_VERSION "1.14"\n#endif',
        "src/http_policy.h",
    )
    mutate_and_expect_fail(
        root,
        "tests/mc_launch_test.cpp",
        "-Dminecraft.launcher.version=1.25",
        "-Dminecraft.launcher.version=1.08",
        "tests/mc_launch_test.cpp",
    )
    mutate_and_expect_fail(
        root,
        "tests/mc_launch_test.cpp",
        'assert(has_opt(l2.jvm_opts, "-Dminecraft.launcher.version=1.25"));',
        'assert(has_opt(l2.jvm_opts, "-Dminecraft.launcher.version=1.08"));',
        "tests/mc_launch_test.cpp",
    )
    mutate_and_expect_fail(
        root,
        "docs/RELEASES.md",
        "**1.25 pre-release:**",
        "**1.08 pre-release:**",
        "docs/RELEASES.md",
    )
    mutate_and_expect_fail(
        root,
        "README.md",
        "latest_release-v1.24",
        "latest_release-v1.08",
        "README latest release badge",
    )
    mutate_and_expect_fail(
        root,
        "docs/RELEASES.md",
        "Stable release | **v1.24**",
        "Stable release | **v1.08**",
        "stable release status row",
    )
    mutate_and_expect_fail(
        root,
        "README.md",
        "latest stable **v1.24** release",
        "latest stable **v1.08** release",
        "README latest stable install version",
    )
    mutate_and_expect_fail(
        root,
        "README.md",
        "What's new in 1.25",
        "What's new in 1.08",
        "current What's new heading",
    )
    mutate_and_expect_fail(
        root,
        "docs/RELEASES.md",
        "launcher/package version **1.25**",
        "launcher/package version **1.08**",
        "current package marker",
    )
    mutate_and_expect_fail(
        root,
        "HANDOFF.md",
        "launcher/package version is **1.25**",
        "launcher/package version is **1.08**",
        "HANDOFF.md",
    )
    mutate_and_expect_fail(
        root,
        "native/README.md",
        "for package version **1.25**",
        "for package version **1.08**",
        "native/README.md",
    )
    mutate_and_expect_fail(
        root,
        "docs/VERSIONS.md",
        "**Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** "
        "26.4.1, 26.3, 1.16.5, 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11, "
        "24w03a, 1.20.5, 1.18.2, 1.19.4, 1.14 Pre-Release 3, 1.14.3-pre1, "
        "26.1-snapshot-7, 26.1, 26.2, 1.12.2, 1.7.10, 1.6.4, 1.5.2, "
        "1.4.7, 1.3.2, 1.2.5, 1.1, 1.0, 26.3-snapshot-1, "
        "26.3-snapshot-2, 26.3-snapshot-3",
        "**Hardware-confirmed (matches `MC_CONFIRMED_VERSIONS`):** "
        "26.4.1, 26.3, 1.16.5, 1.13.2, 1.14.2, 1.20.1, 1.20.4, 1.21.11, "
        "24w03a, 1.20.5, 1.18.2, 1.19.4, 1.14 Pre-Release 3, 1.14.3-pre1, "
        "26.1-snapshot-7",
        "confirmed versions",
    )
    mutate_and_expect_fail(
        root,
        "src/mc_version.cpp",
        '    "26.3-snapshot-3",\n};',
        '    "26.3-snapshot-3",\n    "1.21.4",\n};',
        "confirmed versions",
    )
    mutate_and_expect_fail(
        root,
        "tools/check_version.py",
        '    "26.1", "26.2", "1.12.2", "1.7.10", "1.6.4",\n    "1.5.2", "1.4.7", "1.3.2", "1.2.5", "1.1", "1.0",\n    "26.3-snapshot-1", "26.3-snapshot-2", "26.3-snapshot-3",\n]',
        '    "26.1", "26.2",\n]',
        "expected confirmed versions",
    )


def test_malformed_and_missing(tmp):
    root = make_fixture(tmp)

    makefile = root / "Makefile"
    orig_make = makefile.read_text(encoding="utf-8")
    makefile.write_text(
        orig_make.replace("VERSION    := 1.25", "VERSION    := 1.9", 1),
        encoding="utf-8",
    )
    r = run_checker(root)
    assert r.returncode != 0
    assert "invalid version" in (r.stdout + r.stderr), r.stdout + r.stderr
    makefile.write_text(orig_make, encoding="utf-8")

    releases = root / "docs" / "RELEASES.md"
    orig_releases = releases.read_text(encoding="utf-8")
    releases.write_text(orig_releases.replace("**1.25 pre-release:**", "**release:**", 1), encoding="utf-8")
    r = run_checker(root)
    assert r.returncode != 0
    assert "missing marker" in (r.stdout + r.stderr), r.stdout + r.stderr
    releases.write_text(orig_releases, encoding="utf-8")

    policy = root / "src" / "http_policy.h"
    orig_policy = policy.read_text(encoding="utf-8")
    policy.write_text(
        orig_policy.replace(
            '#error "TESSEL_VERSION must be defined by the build (Makefile -DTESSEL_VERSION=...)"',
            "",
            1,
        ),
        encoding="utf-8",
    )
    r = run_checker(root)
    assert r.returncode != 0
    assert "src/http_policy.h" in (r.stdout + r.stderr), r.stdout + r.stderr
    policy.write_text(orig_policy, encoding="utf-8")

    launch = root / "src" / "mc_launch.cpp"
    orig_launch = launch.read_text(encoding="utf-8")
    launch.unlink()
    r = run_checker(root)
    assert r.returncode != 0
    assert "missing file" in (r.stdout + r.stderr), r.stdout + r.stderr
    launch.write_text(orig_launch, encoding="utf-8")

    makefile.unlink()
    r = run_checker(root)
    assert r.returncode != 0
    assert "missing file" in (r.stdout + r.stderr), r.stdout + r.stderr


def test_workflow_text_sanity():
    assert WORKFLOW.is_file(), "missing CI workflow"
    text = WORKFLOW.read_text(encoding="utf-8")
    for needle in [
        "push:",
        "pull_request:",
        "workflow_dispatch:",
        "permissions:",
        "contents: read",
        "concurrency:",
        "cancel-in-progress: true",
        "runs-on: ubuntu-latest",
        "actions/checkout@v4",
        "timeout-minutes:",
        "make test",
        "python3 tools/check_version.py",
    ]:
        assert needle in text, f"workflow missing {needle!r}"

    try:
        import yaml  # type: ignore
    except ImportError:
        yaml = None
    if yaml is not None:
        data = yaml.safe_load(text)
        assert isinstance(data, dict)
        # PyYAML's YAML 1.1 parser treats unquoted `on` as boolean True.
        triggers = data.get("on", data.get(True))
        assert isinstance(triggers, dict), triggers
        for key in ("push", "pull_request", "workflow_dispatch"):
            assert key in triggers, f"workflow trigger missing: {key}"
        assert data["permissions"]["contents"] == "read"
        assert data["concurrency"]["cancel-in-progress"] is True
        job = data["jobs"]["host-tests"]
        assert job["runs-on"] == "ubuntu-latest"
        assert isinstance(job.get("timeout-minutes"), int)
        steps = job["steps"]
        assert any(s.get("uses") == "actions/checkout@v4" for s in steps)
        runs = "\n".join(s.get("run", "") for s in steps)
        assert "make test" in runs
        assert "python3 tools/check_version.py" in runs
        assert "command -v clang" in runs and "command -v clang++" in runs


def main():
    with tempfile.TemporaryDirectory(prefix="tessel_version_check_test_") as tmp:
        test_valid_tree()
        test_site_mutations(Path(tmp) / "mutations")
        test_malformed_and_missing(Path(tmp) / "malformed")
        test_workflow_text_sanity()
    print("version_check self-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
