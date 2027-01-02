#!/usr/bin/env python3
"""Build the flat runtime bundle packed into the Tessel .pkg.

Bundle format (little-endian):
  8-byte magic b"TESSELB1"
  repeated entries: u32 path_len, u64 size, path bytes (UTF-8 relative), data bytes
Paths are relative to /data/tessel and must use forward slashes without "..".
The output is written atomically via a temporary file in the destination
directory; a failed run leaves any pre-existing bundle untouched.

Usage: tools/make_runtime_bundle.py --jre <jre25-dir> --jdkpatch <jdkpatch-dir> --out <bundle>
"""
import argparse
import os
import stat
import struct
import sys
import tempfile

MAGIC = b"TESSELB1"
# Must match src/runtime_sync.cpp: path_len is rejected when 0 or >= 384,
# and entry sizes above 512 MiB are rejected as corrupt.
MAX_PATH_BYTES = 384
MAX_FILE_SIZE = 512 * 1024 * 1024
CRITICAL_PATHS = (
    "jre/25/lib/server/libjvm.prx",
    "jre/25/lib/modules",
    "jdkpatch/jdk/net/BsdSocketOptions.class",
    "jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class",
    "jdkpatch/base/java/net/MulticastSocket.class",
    "jdkpatch/desktop/sun/font/PlatformFontInfo.class",
)
COPY_CHUNK = 1024 * 1024


class BundleError(Exception):
    pass


def _check_base(path, label):
    if not os.path.exists(path):
        raise BundleError(f"{label} directory missing: {path}")
    if os.path.islink(path):
        raise BundleError(f"{label} path must not be a symlink: {path}")
    if not os.path.isdir(path):
        raise BundleError(f"{label} is not a directory: {path}")


def _require_critical_file(base, rel, label):
    full = os.path.join(base, rel)
    try:
        st = os.lstat(full)
    except OSError:
        raise BundleError(f"{label} missing required file: {rel}") from None
    if stat.S_ISLNK(st.st_mode):
        raise BundleError(f"{label} required file must not be a symlink: {rel}")
    if not stat.S_ISREG(st.st_mode):
        raise BundleError(f"{label} required path is not a regular file: {rel}")


def _validate_arc_path(arc):
    if not arc or arc.startswith("/"):
        raise BundleError(f"unsafe relative path: {arc!r}")
    if "\\" in arc:
        raise BundleError(f"path contains a backslash: {arc!r}")
    parts = arc.split("/")
    if any(p in ("", ".", "..") for p in parts):
        raise BundleError(f"unsafe relative path: {arc!r}")
    try:
        pb = arc.encode("utf-8")
    except UnicodeEncodeError:
        raise BundleError(f"path is not valid UTF-8: {arc!r}") from None
    if len(pb) >= MAX_PATH_BYTES:
        raise BundleError(
            f"path too long ({len(pb)} bytes, max {MAX_PATH_BYTES - 1}): {arc}"
        )
    return pb


def _walk_error(error):
    raise BundleError(f"cannot read directory tree: {error}")


def _collect_entries(base, prefix, label):
    entries = []
    for dirpath, dirnames, filenames in os.walk(base, onerror=_walk_error):
        dirnames.sort()
        filenames.sort()
        for d in dirnames:
            full = os.path.join(dirpath, d)
            if os.path.islink(full):
                raise BundleError(f"{label} contains a symlink: {full}")
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            try:
                st = os.lstat(full)
            except OSError as e:
                raise BundleError(f"cannot stat {full}: {e}") from None
            if stat.S_ISLNK(st.st_mode):
                raise BundleError(f"{label} contains a symlink: {full}")
            if not stat.S_ISREG(st.st_mode):
                raise BundleError(f"{label} contains a non-regular file: {full}")
            rel = os.path.relpath(full, base).replace(os.sep, "/")
            arc = prefix.rstrip("/") + "/" + rel
            pb = _validate_arc_path(arc)
            if st.st_size > MAX_FILE_SIZE:
                raise BundleError(
                    f"file too large ({st.st_size} bytes, max {MAX_FILE_SIZE}): {arc}"
                )
            entries.append((arc, pb, full, st.st_size))
    return entries


def collect_bundle_entries(jre_dir, jdkpatch_dir):
    _check_base(jre_dir, "--jre")
    _check_base(jdkpatch_dir, "--jdkpatch")
    _require_critical_file(jre_dir, "lib/server/libjvm.prx", "--jre")
    _require_critical_file(jre_dir, "lib/modules", "--jre")
    _require_critical_file(jdkpatch_dir, "jdk/net/BsdSocketOptions.class", "--jdkpatch")
    _require_critical_file(
        jdkpatch_dir, "base/sun/net/dns/ResolverConfigurationImpl.class", "--jdkpatch"
    )
    _require_critical_file(
        jdkpatch_dir, "base/java/net/MulticastSocket.class", "--jdkpatch"
    )
    _require_critical_file(
        jdkpatch_dir, "desktop/sun/font/PlatformFontInfo.class", "--jdkpatch"
    )

    entries = _collect_entries(jre_dir, "jre/25", "--jre")
    entries += _collect_entries(jdkpatch_dir, "jdkpatch", "--jdkpatch")
    present = {e[0] for e in entries}
    missing = [p for p in CRITICAL_PATHS if p not in present]
    if missing:
        raise BundleError("bundle missing required file(s): " + ", ".join(missing))
    return entries


def write_bundle(entries, out_path):
    out_abs = os.path.abspath(out_path)
    out_dir = os.path.dirname(out_abs)
    if os.path.isdir(out_abs):
        raise BundleError(f"output path is a directory: {out_path}")

    fd = None
    tmp = None
    try:
        os.makedirs(out_dir, exist_ok=True)
        fd, tmp = tempfile.mkstemp(prefix=".tessel-bundle-", suffix=".tmp", dir=out_dir)
        with os.fdopen(fd, "wb") as out:
            fd = None
            out.write(MAGIC)
            for _arc, pb, full, size in entries:
                out.write(struct.pack("<IQ", len(pb), size))
                out.write(pb)
                copied = 0
                with open(full, "rb") as src:
                    while True:
                        chunk = src.read(COPY_CHUNK)
                        if not chunk:
                            break
                        out.write(chunk)
                        copied += len(chunk)
                if copied != size:
                    raise BundleError(
                        f"file size changed while bundling ({copied} != {size}): {full}"
                    )
            out.flush()
            os.fsync(out.fileno())
        os.chmod(tmp, 0o644)
        os.replace(tmp, out_abs)
        tmp = None
        return out_abs
    except BundleError:
        raise
    except OSError as e:
        raise BundleError(f"failed writing bundle: {e}") from None
    finally:
        if fd is not None:
            try:
                os.close(fd)
            except OSError:
                pass
        if tmp is not None:
            try:
                os.unlink(tmp)
            except OSError:
                pass


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--jre", required=True)
    ap.add_argument("--jdkpatch", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args(argv)
    try:
        entries = collect_bundle_entries(a.jre, a.jdkpatch)
        out_path = write_bundle(entries, a.out)
    except BundleError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    print(
        f"wrote {a.out}: {len(entries)} files, {os.path.getsize(out_path)} bytes"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
