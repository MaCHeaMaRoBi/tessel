#!/usr/bin/env python3
"""Source contract for Scene2D frame-buffer count initialization.

The OpenOrbis sample Scene2D constructor leaves frameBufferCount and
activeFrameBufferIdx uninitialized. The launcher must bind both before Init()
so text/frame-buffer bounds checks never read stale heap contents.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main():
    main_cpp = (ROOT / "src" / "main.cpp").read_text()
    dtor = (ROOT / "src" / "scene2d_dtor.cpp").read_text()
    ext_h = (ROOT / "src" / "scene2d_ext.h").read_text()

    assert "scene2d_ext.h" in main_cpp
    assert "tessel_scene2d_prepare" in ext_h
    new_pos = main_cpp.index("Scene2D *scene = new Scene2D(W, H, 4);")
    prep_pos = main_cpp.index("tessel_scene2d_prepare(scene, 2)", new_pos)
    init_pos = main_cpp.index("scene->Init(0xC000000, 2)", new_pos)
    assert new_pos < prep_pos < init_pos, "Scene2D state must be bound before Init()"
    assert "scene->frameBufferCount = frameBufferCount;" in dtor
    assert "scene->activeFrameBufferIdx = 0;" in dtor
    assert "scene2d_ext.h" in dtor
    print("scene2d_state_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"scene2d_state_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
