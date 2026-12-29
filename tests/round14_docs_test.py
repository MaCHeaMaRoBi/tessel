#!/usr/bin/env python3
"""Check the Round 14 issue templates and CONTRIBUTING guidance."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    bug = read(".github/ISSUE_TEMPLATE/bug_report.yml")
    for needle in [
        "Tessel version",
        "Minecraft version",
        "Profile type",
        "Console model",
        "Firmware version",
        "GoldHEN version",
        "What happened",
        "Diagnostic logging",
        "`options patch:` line from launcher.log",
        "Logs",
        "Never paste Microsoft tokens",
        "account.json",
        "never pasted Microsoft tokens",
    ]:
        assert needle in bug, f"bug_report.yml missing {needle!r}"

    feature = read(".github/ISSUE_TEMPLATE/feature_request.yml")
    for needle in [
        "name: Feature request",
        "What problem does this solve?",
        "Proposed solution",
        "Scope and PS4 constraints",
        "checks",
    ]:
        assert needle in feature, f"feature_request.yml missing {needle!r}"

    contributing = read("CONTRIBUTING.md")
    for needle in ["make test", "tools/check_version.py", "THIRD_PARTY_NOTICES.md", "account.json"]:
        assert needle in contributing, f"CONTRIBUTING.md missing {needle!r}"
    print("round14_docs_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"round14_docs_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
