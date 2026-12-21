#!/usr/bin/env python3
"""Validate the embedded JVM exit-hook class bytes (src/tessel_exit_hook_class.h)."""
import re
import struct
import sys
from pathlib import Path


def load_bytes():
    header = Path("src/tessel_exit_hook_class.h").read_text()
    m = re.search(r"tessel_exit_hook_class\[\] = \{(.*?)\};", header, re.S)
    assert m, "embedded class array missing"
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", m.group(1)))


def parse(data):
    assert data[:4] == b"\xca\xfe\xba\xbe", "bad class magic"
    minor, major = struct.unpack(">HH", data[4:8])
    assert minor == 0 and 52 <= major <= 69, (minor, major)
    p = 10
    count = struct.unpack(">H", data[8:10])[0]

    def u1():
        nonlocal p
        v = data[p]; p += 1; return v

    def u2():
        nonlocal p
        v = struct.unpack(">H", data[p:p + 2])[0]; p += 2; return v

    def u4():
        nonlocal p
        v = struct.unpack(">I", data[p:p + 4])[0]; p += 4; return v

    cp = [None] * count
    i = 1
    while i < count:
        tag = u1()
        if tag == 1:
            n = u2()
            cp[i] = ("Utf8", data[p:p + n].decode("utf-8"))
            p += n
        elif tag in (3, 4):
            cp[i] = (tag, u4())
        elif tag in (5, 6):
            cp[i] = (tag, u4() << 32 | u4())
            i += 1
        elif tag in (7, 8, 16, 19, 20):
            cp[i] = (tag, u2())
        elif tag in (9, 10, 11, 12, 17, 18):
            cp[i] = (tag, u2(), u2())
        elif tag == 15:
            cp[i] = (tag, u1(), u2())
        else:
            raise AssertionError(f"unknown constant pool tag {tag}")
        i += 1

    def utf(idx):
        assert cp[idx][0] == "Utf8"
        return cp[idx][1]

    def class_name(idx):
        assert cp[idx][0] == 7
        return utf(cp[idx][1])

    access, this_class, super_class = u2(), u2(), u2()
    assert access & 0x0001, "class not public"
    assert class_name(this_class) == "tessel/ExitHook"
    assert class_name(super_class) == "java/lang/Object"
    n_ifaces = u2()
    ifaces = [class_name(u2()) for _ in range(n_ifaces)]
    assert "java/lang/Runnable" in ifaces, ifaces

    def skip_attrs():
        nonlocal p
        for _ in range(u2()):
            u2()
            n = u4()
            p += n

    for _ in range(u2()):
        u2(); u2(); u2(); skip_attrs()
    methods = []
    for _ in range(u2()):
        macc, name, desc = u2(), u2(), u2()
        skip_attrs()
        methods.append((macc, utf(name), utf(desc)))
    assert any(name == "run" and desc == "()V" and (acc & 0x0100) and (acc & 0x0001)
               for acc, name, desc in methods), methods
    assert any(name == "<init>" and desc == "()V" for _, name, desc in methods), methods
    skip_attrs()
    assert p == len(data), (p, len(data))


def main():
    data = load_bytes()
    parse(data)
    print(f"exit_hook_class_test OK ({len(data)} bytes)")


if __name__ == "__main__":
    sys.exit(main())
