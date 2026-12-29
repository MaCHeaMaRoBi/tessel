#!/usr/bin/env python3
"""Round 16 docs/Controls page checks for in-game D-pad Left pick block."""
from pathlib import Path

root = Path(__file__).resolve().parent.parent


def read(rel):
    return (root / rel).read_text()


def main():
    ui = read("src/launcher_ui.h")
    readme = read("README.md")
    controls = ui[ui.index("void draw_controls(const UiModel &m)"):
                  ui.index("void draw_footer(const UiModel &m)")]
    assert "Menus: L2 (hold) = Shift quick-move; D-pad Left moves the cursor." in controls
    assert "Gameplay: D-pad Left = pick block (middle click); Circle = sneak." in controls
    assert controls.count("D-pad Left = pick block (middle click)") == 2
    # Menus table stays unchanged while in-game table documents pick block.
    assert "| D-pad Up / Down / Left / Right | Move the cursor up / down / left / right |" in readme
    assert "| D-pad right / left | Open chat (`T`) · Pick block (middle click) |" in readme
    assert "D-pad Left = pick block in gameplay" in readme
    # What's New block for 1.23 documents the mapping and scope.
    wn = readme[readme.index("### 🆕 What's new in 1.23"):
                readme.index("## ✅ Supported versions")]
    assert "D-pad Left sends a middle click (pick block)" in wn
    assert "in-world gameplay only" in wn
    assert "USB mouse is not released" in wn
    assert "only `libSDL3.so` was rebuilt natively" in wn
    print("round16_pickblock_test OK")


if __name__ == "__main__":
    main()
