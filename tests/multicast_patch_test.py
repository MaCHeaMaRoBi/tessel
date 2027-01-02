#!/usr/bin/env python3
"""Host self-check for the java.base MulticastSocket Orbis patch.

Checks the source contract used by the package runtime, compiles the patch
against a host JDK 25 when available, and runs a small join/leave probe.
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "java" / "java" / "net" / "MulticastSocket.java"


def check_source():
    assert SRC.is_file(), "missing MulticastSocket patch source"
    text = SRC.read_text(encoding="utf-8")
    for needle in [
        "Copyright (c) 1995, 2024, Oracle and/or its affiliates. All rights reserved.",
        "GNU General Public License version 2 only",
        'subject to the "Classpath" exception',
        "SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0",
        "Modified for Tessel's Orbis OpenJDK runtime",
        "package java.net;",
        "public class MulticastSocket extends DatagramSocket",
        "final MulticastSocket delegate()",
        "MulticastSocket(MulticastSocket delegate)",
        "public MulticastSocket() throws IOException",
        "public MulticastSocket(int port) throws IOException",
        "public MulticastSocket(SocketAddress bindaddr) throws IOException",
        "public void setTTL(byte ttl) throws IOException",
        "public void setTimeToLive(int ttl) throws IOException",
        "public byte getTTL() throws IOException",
        "public int getTimeToLive() throws IOException",
        "public void joinGroup(InetAddress mcastaddr) throws IOException",
        "public void leaveGroup(InetAddress mcastaddr) throws IOException",
        "public void joinGroup(SocketAddress mcastaddr, NetworkInterface netIf)",
        "public void leaveGroup(SocketAddress mcastaddr, NetworkInterface netIf)",
        "public void setInterface(InetAddress inf) throws SocketException",
        "public InetAddress getInterface() throws SocketException",
        "public void setNetworkInterface(NetworkInterface netIf)",
        "public NetworkInterface getNetworkInterface() throws SocketException",
        "public void setLoopbackMode(boolean disable) throws SocketException",
        "public boolean getLoopbackMode() throws SocketException",
        "public void send(DatagramPacket p, byte ttl) throws IOException",
        "joinedGroups",
        "NetworkInterface.getDefault()",
        "NetworkInterface.getNetworkInterfaces()",
        "supportsMulticast()",
        "isPointToPoint()",
        'new NetworkInterface("0.0.0.0", 0,',
        "InetAddress.getByAddress(new byte[] {0, 0, 0, 0})",
        "catch (Throwable ignored)",
        "delegate().joinGroup(addr, netIf)",
        "delegate().leaveGroup(addr, netIf)",
        "delegate().getNetworkInterface()",
    ]:
        assert needle in text, f"MulticastSocket patch source missing {needle!r}"
    assert "SPDX-License-Identifier: GPL-3.0-only" not in text


def check_compile_and_probe():
    javac = shutil.which("javac")
    java = shutil.which("java")
    if not javac or not java:
        print("multicast_patch_test: host JDK unavailable, skipped runtime probe")
        return
    with tempfile.TemporaryDirectory(prefix="tessel_multicast_patch_test_") as tmp:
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
        cls = classes / "java" / "net" / "MulticastSocket.class"
        assert cls.is_file(), "MulticastSocket patch class not compiled"
        probe = tmp / "MulticastPatchProbe.java"
        probe.write_text(
            "import java.net.InetAddress;\n"
            "import java.net.InetSocketAddress;\n"
            "import java.net.MulticastSocket;\n"
            "import java.net.NetworkInterface;\n"
            "public class MulticastPatchProbe {\n"
            "  public static void main(String[] args) throws Exception {\n"
            "    InetAddress group = InetAddress.getByName(\"224.0.2.60\");\n"
            "    MulticastSocket s = new MulticastSocket(0);\n"
            "    try {\n"
            "      s.joinGroup(group);\n"
            "      NetworkInterface ni = s.getNetworkInterface();\n"
            "      if (ni == null) throw new AssertionError(\"null network interface\");\n"
            "      if (!ni.getInetAddresses().hasMoreElements())\n"
            "        throw new AssertionError(\"interface has no addresses\");\n"
            "      s.leaveGroup(group);\n"
            "    } finally { s.close(); }\n"
            "    MulticastSocket s2 = new MulticastSocket(new InetSocketAddress(0));\n"
            "    try {\n"
            "      InetSocketAddress sa = new InetSocketAddress(group, 0);\n"
            "      s2.joinGroup(sa, null);\n"
            "      if (s2.getNetworkInterface() == null)\n"
            "        throw new AssertionError(\"null network interface (socket address)\");\n"
            "      s2.leaveGroup(sa, null);\n"
            "    } finally { s2.close(); }\n"
            "    System.out.println(\"MulticastPatchProbe OK\");\n"
            "  }\n"
            "}\n",
            encoding="utf-8",
        )
        r = subprocess.run(
            [javac, "-cp", str(classes), "-d", str(classes), str(probe)],
            capture_output=True,
            text=True,
            timeout=60,
        )
        assert r.returncode == 0, r.stderr
        r = subprocess.run(
            [
                java,
                "--patch-module", f"java.base={classes}",
                "-cp", str(classes),
                "MulticastPatchProbe",
            ],
            capture_output=True,
            text=True,
            timeout=60,
        )
        assert r.returncode == 0, r.stderr
        assert "MulticastPatchProbe OK" in r.stdout, r.stdout


def main():
    check_source()
    check_compile_and_probe()
    print("multicast_patch_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
