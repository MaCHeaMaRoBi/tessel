#!/usr/bin/env python3
"""Host self-check for the java.base DNS resolver configuration patch.

Compiles and probes java/sun/net/dns/ResolverConfigurationImpl.java when a
host JDK is available (CI skips the runtime probe if javac is unavailable),
and checks the source contract used by the package runtime.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "java" / "sun" / "net" / "dns" / "ResolverConfigurationImpl.java"


def check_source():
    assert SRC.is_file(), "missing DNS resolver patch source"
    text = SRC.read_text(encoding="utf-8")
    for needle in [
        "package sun.net.dns;",
        "public final class ResolverConfigurationImpl extends ResolverConfiguration",
        "/data/tessel/dns.conf",
        "/etc/resolv.conf",
        "nameservers()",
        "searchlist()",
        "options()",
    ]:
        assert needle in text, f"DNS resolver patch source missing {needle!r}"


def check_compile_and_probe():
    javac = shutil.which("javac")
    java = shutil.which("java")
    if not javac or not java:
        print("dns_patch_test: host JDK unavailable, skipped runtime probe")
        return
    with tempfile.TemporaryDirectory(prefix="tessel_dns_patch_test_") as tmp:
        tmp = Path(tmp)
        classes = tmp / "classes"
        classes.mkdir()
        src_root = SRC.parents[3]  # java/
        r = subprocess.run(
            [javac, "--patch-module", f"java.base={src_root}", "-d", str(classes), str(SRC)],
            capture_output=True,
            text=True,
            timeout=60,
        )
        assert r.returncode == 0, r.stderr
        cls = classes / "sun" / "net" / "dns" / "ResolverConfigurationImpl.class"
        assert cls.is_file(), "DNS resolver patch class not compiled"
        probe = tmp / "DnsPatchProbe.java"
        probe.write_text(
            "import sun.net.dns.ResolverConfiguration;\n"
            "public class DnsPatchProbe {\n"
            "  public static void main(String[] a) {\n"
            "    ResolverConfiguration c = ResolverConfiguration.open();\n"
            "    System.out.println(c.nameservers());\n"
            "  }\n"
            "}\n",
            encoding="utf-8",
        )
        r = subprocess.run(
            [
                javac,
                "--add-exports", "java.base/sun.net.dns=ALL-UNNAMED",
                "-cp", str(classes),
                "-d", str(classes),
                str(probe),
            ],
            capture_output=True,
            text=True,
            timeout=60,
        )
        assert r.returncode == 0, r.stderr
        dns_file = tmp / "dns.conf"
        dns_file.write_text(
            "# comment\nnameserver 62.210.38.117\n8.8.8.8\nnameserver 62.210.38.117\n",
            encoding="utf-8",
        )
        r = subprocess.run(
            [
                java,
                "--patch-module", f"java.base={classes}",
                "--add-exports", "java.base/sun.net.dns=ALL-UNNAMED",
                f"-Dtessel.dns.config={dns_file}",
                "-cp", str(classes),
                "DnsPatchProbe",
            ],
            capture_output=True,
            text=True,
            timeout=60,
        )
        assert r.returncode == 0, r.stderr
        assert "[62.210.38.117, 8.8.8.8]" in r.stdout, r.stdout


def main():
    check_source()
    check_compile_and_probe()
    print("dns_patch_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
