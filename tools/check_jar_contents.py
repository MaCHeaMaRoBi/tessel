#!/usr/bin/env python3
"""Compare two JAR/ZIP archives by entry names and uncompressed contents.

Outer archive metadata (timestamps, entry order, extra fields) is ignored;
every entry must exist in both archives with identical bytes.
"""
import sys
import zipfile


def main(argv):
    if len(argv) != 3:
        print(f"usage: {argv[0]} <expected.jar> <actual.jar>", file=sys.stderr)
        return 2
    expected_path, actual_path = argv[1], argv[2]
    with zipfile.ZipFile(expected_path) as expected_zip:
        expected = {n: expected_zip.read(n) for n in expected_zip.namelist()}
    with zipfile.ZipFile(actual_path) as actual_zip:
        actual = {n: actual_zip.read(n) for n in actual_zip.namelist()}
    differing = sorted(
        name for name in set(expected) | set(actual)
        if expected.get(name) != actual.get(name)
    )
    if differing:
        print(f"jar contents differ between {expected_path} and {actual_path}:",
              file=sys.stderr)
        for name in differing:
            if name not in expected:
                print(f"  extra: {name}", file=sys.stderr)
            elif name not in actual:
                print(f"  missing: {name}", file=sys.stderr)
            else:
                print(f"  changed: {name}", file=sys.stderr)
        return 1
    print(f"jar contents match: {expected_path} == {actual_path} "
          f"({len(expected)} entries)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
