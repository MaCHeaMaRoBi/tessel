#!/usr/bin/env python3
"""Check the launcher/loading Tessel wordmark matches the brand kit.

Brand kit notes: the wordmark is "tes" in Mist (#F2FFF6) and "sel" in Lime
(#C6FF3D). Both the launcher header and the loading-screen lockup must use the
two-tone helper, not a single-colour "tessel" string.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    ui = (ROOT / "src/launcher_ui.h").read_text()
    theme = (ROOT / "src/tessel_theme.h").read_text()
    brand = (ROOT / "assets/branding/tessel/BRAND_NOTES.md").read_text()
    wordmark = (ROOT / "assets/branding/tessel/svg/wordmark_dark.svg").read_text()

    assert "Lime #C6FF3D" in brand and "Mist #F2FFF6" in brand
    assert 'fill="#F2FFF6"' in wordmark and 'fill="#C6FF3D"' in wordmark
    assert "inline constexpr Rgb wordmark_prefix = text;" in theme
    assert "inline constexpr Rgb wordmark_suffix = lime;" in theme

    assert "void text_tessel_word(int x, int cy, int px)" in ui
    assert 'static const char prefix[] = "tes";' in ui
    assert 'static const char suffix[] = "sel";' in ui
    assert "theme_color(tessel_theme::wordmark_prefix)" in ui
    assert "theme_color(tessel_theme::wordmark_suffix)" in ui

    header = ui[ui.index("void draw_header(") : ui.index("void draw_header(") + 2000]
    loading = ui[ui.index("inline void LauncherUI::draw_loading(") :]
    assert "text_tessel_word(" in header
    assert 'text_vc("tessel"' not in header
    assert "text_tessel_word(" in loading
    assert "text_vc(word," not in loading

    print("brand_wordmark_test OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
