#!/usr/bin/env python3
"""Round 18 checks: pinned Lucide home-screen icons and license."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def main():
    ui = read("src/launcher_ui.h")
    icons = read("src/lucide_icons.h")
    notices = read("THIRD_PARTY_NOTICES.md")
    makefile = read("Makefile")

    # Pinned release + exactly the five icons needed by the Home rows.
    names = sorted(p.name for p in (ROOT / "third_party/lucide/icons").glob("*.svg"))
    assert names == [
        "circle-user-round.svg",
        "layers.svg",
        "library.svg",
        "play.svg",
        "settings.svg",
    ], names
    assert "Lucide v1.97.0" in icons
    assert "https://github.com/lucide-icons/lucide/releases/tag/1.97.0" in icons
    assert "Lucide v1.97.0" in notices
    assert "ISC License" in notices and "The MIT License (MIT)" in notices
    assert "Copyright (c) 2026 Lucide Icons and Contributors" in notices
    for name in ("play", "layers", "circle-user-round", "library", "settings"):
        assert name in notices
    assert (ROOT / "third_party/lucide/LICENSE").exists()

    # Converted geometry is compiled into the launcher and drawn only on Home.
    assert "LUCIDE_PLAY" in icons and "LUCIDE_SETTINGS" in icons
    assert "LUCIDE_ICON_NONE" in icons and "LUCIDE_ICON_COUNT" in icons
    assert "static const LucideIconData LUCIDE_ICON_DATA[LUCIDE_ICON_COUNT]" in icons
    assert '#include "lucide_icons.h"' in ui
    assert "home_lucide_icon" in ui and "draw_lucide_icon" in ui
    assert "m.page == P_HOME) ? home_lucide_icon(i)" in ui
    assert "LUCIDE_ICON_NONE" in ui
    assert "src/lucide_icons.h" in makefile
    assert "tests/round18_icons_test.py" in makefile
    # No runtime SVG/XML parser or new library dependency.
    assert "tinyxml" not in icons.lower() and "nanosvg" not in icons.lower()
    assert "<svg" not in icons
    print("round18_icons_test OK")


if __name__ == "__main__":
    main()
