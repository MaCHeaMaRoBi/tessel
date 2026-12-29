#!/usr/bin/env python3
"""Source contract checks for Round 14 launcher UI text and wiring."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    ui = read("src/launcher_ui.h")
    readme = read("README.md")
    controls = ui[ui.index("void draw_controls(const UiModel &m)"):
                  ui.index("void draw_footer(const UiModel &m)")]
    assert "L2 (hold) = Shift quick-move" in controls
    assert "D-pad Left moves the cursor" in controls
    assert "Circle = sneak" in controls
    assert "L2 (hold) | Shift" in readme
    assert "D-pad Up / Down / Left / Right | Move the cursor up / down / left / right" in readme
    assert "Cross / Circle | Jump / fly up · Sneak / fly down (`Shift`)" in readme
    print("round14_ui_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"round14_ui_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
