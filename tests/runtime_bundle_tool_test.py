#!/usr/bin/env python3
"""Host self-check for tools/make_runtime_bundle.py.

Exercises bundle creation, format/path/size validation, symlink/backslash
rejection, and atomic failure behavior using temporary fixture trees.
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPT = os.path.join(ROOT, "tools", "make_runtime_bundle.py")
MAGIC = b"TESSELB1"
MAX_FILE_SIZE = 512 * 1024 * 1024


def write_file(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    mode = "wb" if isinstance(data, bytes) else "w"
    with open(path, mode) as f:
        f.write(data)


def make_jre(base):
    write_file(os.path.join(base, "lib", "server", "libjvm.prx"), b"JVM")
    write_file(os.path.join(base, "lib", "modules"), b"MODULES")
    write_file(os.path.join(base, "release"), "JAVA_VERSION=25\n")


def make_jdkpatch(base, name="jdk/net/BsdSocketOptions.class"):
    write_file(os.path.join(base, name), b"PATCH")
    write_file(
        os.path.join(base, "base/sun/net/dns/ResolverConfigurationImpl.class"),
        b"DNS",
    )
    write_file(
        os.path.join(base, "base/java/net/MulticastSocket.class"),
        b"MCAST",
    )
    write_file(
        os.path.join(base, "desktop/sun/font/PlatformFontInfo.class"),
        b"FONT",
    )


def run_tool(jre, jdkpatch, out):
    return subprocess.run(
        [sys.executable, SCRIPT, "--jre", jre, "--jdkpatch", jdkpatch, "--out", out],
        capture_output=True,
        text=True,
        timeout=30,
    )


def parse_bundle(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:8] == MAGIC, "bad magic"
    pos = 8
    entries = {}
    while pos < len(data):
        assert pos + 12 <= len(data), "truncated header"
        path_len, size = struct.unpack_from("<IQ", data, pos)
        pos += 12
        assert pos + path_len <= len(data), "truncated path"
        name = data[pos:pos + path_len].decode("utf-8")
        pos += path_len
        assert pos + size <= len(data), "truncated data"
        assert name not in entries, f"duplicate entry {name}"
        entries[name] = data[pos:pos + size]
        pos += size
    assert pos == len(data), "trailing bytes"
    return entries


def no_temp_files(directory):
    if not os.path.isdir(directory):
        return
    leftovers = [n for n in os.listdir(directory) if ".tessel-bundle-" in n]
    assert not leftovers, f"temporary files left behind: {leftovers}"


def test_success_and_determinism(tmp):
    jre = os.path.join(tmp, "jre")
    patch = os.path.join(tmp, "jdkpatch")
    make_jre(jre)
    make_jdkpatch(patch)
    out1 = os.path.join(tmp, "nested", "out1.bundle")
    out2 = os.path.join(tmp, "out2.bundle")
    r1 = run_tool(jre, patch, out1)
    assert r1.returncode == 0, r1.stderr
    assert "wrote " in r1.stdout
    entries = parse_bundle(out1)
    assert entries["jre/25/lib/server/libjvm.prx"] == b"JVM"
    assert entries["jre/25/lib/modules"] == b"MODULES"
    assert entries["jre/25/release"] == b"JAVA_VERSION=25\n"
    assert entries["jdkpatch/jdk/net/BsdSocketOptions.class"] == b"PATCH"
    assert entries["jdkpatch/base/sun/net/dns/ResolverConfigurationImpl.class"] == b"DNS"
    assert entries["jdkpatch/base/java/net/MulticastSocket.class"] == b"MCAST"
    assert entries["jdkpatch/desktop/sun/font/PlatformFontInfo.class"] == b"FONT"
    assert len(entries) == 7
    no_temp_files(os.path.dirname(out1))

    r2 = run_tool(jre, patch, out2)
    assert r2.returncode == 0, r2.stderr
    with open(out1, "rb") as f1, open(out2, "rb") as f2:
        assert f1.read() == f2.read(), "bundle output is not deterministic"


def test_missing_inputs_fail_without_output(tmp):
    jre = os.path.join(tmp, "jre")
    patch = os.path.join(tmp, "jdkpatch")
    make_jre(jre)
    make_jdkpatch(patch)
    out = os.path.join(tmp, "outdir", "bundle")
    preexisting_old = os.path.join(tmp, "old_out")
    write_file(preexisting_old, b"KEEP")

    cases = [
        ("missing jre dir", os.path.join(tmp, "nope"), patch),
        ("missing jdkpatch dir", jre, os.path.join(tmp, "nope2")),
    ]
    for label, j, p in cases:
        r = run_tool(j, p, out)
        assert r.returncode != 0, label
        assert "Traceback" not in r.stderr, label
        assert "error:" in r.stderr, label
        assert not os.path.exists(out), f"{label}: output created"

    # Missing critical jre file.
    jre2 = os.path.join(tmp, "jre_missing_jvm")
    make_jre(jre2)
    os.unlink(os.path.join(jre2, "lib", "server", "libjvm.prx"))
    r = run_tool(jre2, patch, preexisting_old)
    assert r.returncode != 0
    assert "libjvm.prx" in r.stderr
    with open(preexisting_old, "rb") as f:
        assert f.read() == b"KEEP", "pre-existing bundle was modified on failure"
    no_temp_files(tmp)

    # Missing critical lib/modules file.
    jre3 = os.path.join(tmp, "jre_missing_modules")
    make_jre(jre3)
    os.unlink(os.path.join(jre3, "lib", "modules"))
    r = run_tool(jre3, patch, out)
    assert r.returncode != 0
    assert "lib/modules" in r.stderr
    assert not os.path.exists(out)

    # Missing critical jdkpatch file.
    patch2 = os.path.join(tmp, "patch_missing")
    os.makedirs(os.path.join(patch2, "jdk", "net"))
    r = run_tool(jre, patch2, out)
    assert r.returncode != 0
    assert "BsdSocketOptions.class" in r.stderr
    assert not os.path.exists(out)

    # Missing critical java.base DNS patch file.
    patch3 = os.path.join(tmp, "patch_missing_base")
    make_jdkpatch(patch3)
    os.unlink(os.path.join(patch3, "base", "sun", "net", "dns", "ResolverConfigurationImpl.class"))
    r = run_tool(jre, patch3, out)
    assert r.returncode != 0
    assert "ResolverConfigurationImpl.class" in r.stderr
    assert not os.path.exists(out)

    # Missing critical java.base MulticastSocket patch file.
    patch4 = os.path.join(tmp, "patch_missing_multicast")
    make_jdkpatch(patch4)
    os.unlink(os.path.join(patch4, "base", "java", "net", "MulticastSocket.class"))
    r = run_tool(jre, patch4, out)
    assert r.returncode != 0
    assert "MulticastSocket.class" in r.stderr
    assert not os.path.exists(out)

    # Missing critical java.desktop PlatformFontInfo patch file.
    patch5 = os.path.join(tmp, "patch_missing_desktop")
    make_jdkpatch(patch5)
    os.unlink(os.path.join(patch5, "desktop", "sun", "font", "PlatformFontInfo.class"))
    r = run_tool(jre, patch5, out)
    assert r.returncode != 0
    assert "PlatformFontInfo.class" in r.stderr
    assert not os.path.exists(out)


def test_symlink_and_backslash_rejected(tmp):
    jre = os.path.join(tmp, "jre_symlink")
    patch = os.path.join(tmp, "patch")
    make_jre(jre)
    make_jdkpatch(patch)
    link = os.path.join(jre, "release-link")
    os.symlink("release", link)
    out = os.path.join(tmp, "out_symlink")
    r = run_tool(jre, patch, out)
    assert r.returncode != 0
    assert "symlink" in r.stderr
    assert not os.path.exists(out)

    if os.name != "nt":
        jre2 = os.path.join(tmp, "jre_backslash")
        make_jre(jre2)
        write_file(os.path.join(jre2, "lib", "bad\\name.txt"), b"x")
        out2 = os.path.join(tmp, "out_backslash")
        r = run_tool(jre2, patch, out2)
        assert r.returncode != 0
        assert "backslash" in r.stderr
        assert not os.path.exists(out2)


def test_size_and_path_limits(tmp):
    jre = os.path.join(tmp, "jre_size")
    patch = os.path.join(tmp, "patch")
    make_jre(jre)
    make_jdkpatch(patch)
    huge = os.path.join(jre, "lib", "huge.bin")
    with open(huge, "wb") as f:
        f.truncate(MAX_FILE_SIZE + 1)
    out = os.path.join(tmp, "out_size")
    r = run_tool(jre, patch, out)
    assert r.returncode != 0
    assert "too large" in r.stderr
    assert not os.path.exists(out)
    os.unlink(huge)

    jre2 = os.path.join(tmp, "jre_longpath")
    make_jre(jre2)
    deep = jre2
    for _ in range(6):
        deep = os.path.join(deep, "d" * 63)
    write_file(os.path.join(deep, "x"), b"x")
    out2 = os.path.join(tmp, "out_longpath")
    r = run_tool(jre2, patch, out2)
    assert r.returncode != 0
    assert "too long" in r.stderr
    assert not os.path.exists(out2)


def test_atomic_replace_and_write_failure(tmp):
    jre = os.path.join(tmp, "jre_ok")
    patch = os.path.join(tmp, "patch_ok")
    make_jre(jre)
    make_jdkpatch(patch)
    out = os.path.join(tmp, "replace_target")
    write_file(out, b"OLD-BUNDLE")
    r = run_tool(jre, patch, out)
    assert r.returncode == 0, r.stderr
    entries = parse_bundle(out)
    assert entries["jre/25/lib/modules"] == b"MODULES"
    no_temp_files(tmp)

    if hasattr(os, "geteuid") and os.geteuid() != 0:
        jre2 = os.path.join(tmp, "jre_unreadable")
        make_jre(jre2)
        bad = os.path.join(jre2, "lib", "unreadable.bin")
        write_file(bad, b"secret")
        os.chmod(bad, 0)
        out2 = os.path.join(tmp, "atomic_target")
        write_file(out2, b"KEEP-ATOMIC")
        try:
            r = run_tool(jre2, patch, out2)
            assert r.returncode != 0
            with open(out2, "rb") as f:
                assert f.read() == b"KEEP-ATOMIC"
            no_temp_files(tmp)
        finally:
            os.chmod(bad, 0o644)

    # Output path that is a directory fails cleanly.
    r = run_tool(jre, patch, tmp)
    assert r.returncode != 0
    assert "error:" in r.stderr
    assert "Traceback" not in r.stderr


def main():
    with tempfile.TemporaryDirectory(prefix="tessel_bundle_tool_test_") as tmp:
        test_success_and_determinism(tmp)
        test_missing_inputs_fail_without_output(tmp)
        test_symlink_and_backslash_rejected(tmp)
        test_size_and_path_limits(tmp)
        test_atomic_replace_and_write_failure(tmp)
    print("runtime_bundle_tool self-check OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
