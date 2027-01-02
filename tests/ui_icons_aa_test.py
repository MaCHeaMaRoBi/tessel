#!/usr/bin/env python3
"""Source checks for anti-aliased launcher icons, rings and warning gating."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


def between(text, start, end):
    i = text.index(start)
    j = text.index(end, i)
    return text[i:j]


def main():
    ui = read("src/launcher_ui.h")
    tr_h = read("src/text_render.h")
    tr_cpp = read("src/text_render.cpp")
    preview = read("src/preview_scene2d.h")
    makefile = read("Makefile")
    notices = read("THIRD_PARTY_NOTICES.md")

    # Icons draw exact pre-rendered alpha bitmaps at integer positions and
    # never scale vectors or draw aliased primitives at runtime.
    icon_fn = between(ui, "void draw_lucide_icon(", "void stroke_circle_aa(")
    assert "const LucideBitmap *bmp = lucide_bitmap(id, sz);" in icon_fn
    assert "if (!bmp || !bmp->alpha) return;" in icon_fn
    assert "draw_alpha_mask(bmp->alpha, bmp->size, bmp->size, x, y, col);" in icon_fn
    assert "float scale" not in icon_fn
    assert "line(" not in icon_fn
    assert "fill_circle(" not in icon_fn
    assert "stroke_circle(cx" not in icon_fn
    assert "0.5f" not in icon_fn

    # Alpha-mask drawing uses the same coverage blend as text on PS4 and host.
    assert "void tessel_draw_alpha_mask(Scene2D *scene, const unsigned char *alpha," in tr_h
    am = between(tr_cpp, "void tessel_draw_alpha_mask(Scene2D *scene,",
                 "bool tessel_blit_rgba_scaled(")
    assert "div255_u16(fr * a + dr * ia + 127u)" in am
    assert "div255_u16(fgg * a + dg * ia + 127u)" in am
    assert "div255_u16(fb_c * a + db * ia + 127u)" in am
    assert "0x80000000u | (dr << 16) | (dg << 8) | db" in am
    assert "for (int sy = y0 - y; sy < y1 - y; sy++)" in am
    assert "void DrawAlphaMask(const unsigned char *alpha, int mw, int mh," in preview
    prev_am = between(preview, "void DrawAlphaMask(", "};")
    assert "(fr * a + dr * ia + 127u) / 255u" in prev_am
    assert "0x80000000u | (dr << 16) | (dg << 8) | db" in prev_am
    draw_am = between(ui, "void draw_alpha_mask(const unsigned char *alpha,",
                      "// Exact-size pre-rasterized Lucide alpha masks")
    assert "s->DrawAlphaMask(alpha, w, h, x, y, col);" in draw_am
    assert "tessel_draw_alpha_mask(s, alpha, w, h, x, y, col);" in draw_am

    # Controller-button rings use the same anti-aliased alpha blend while
    # preserving the existing radius, thickness and symbol geometry.
    ring = between(ui, "void stroke_circle_aa(", "void glyph_cross(")
    assert "unsigned char mask[65 * 65];" in ring
    assert "sqrtf(dx * dx + dy * dy)" in ring
    assert "draw_alpha_mask(mask, n, n, cx - r, cy - r, col);" in ring
    glyphs = between(ui, "void glyph_cross(", "static LucideIcon icon_for_action(")
    assert glyphs.count("stroke_circle_aa(") == 4
    assert "stroke_circle(" not in glyphs.replace("stroke_circle_aa(", "")
    assert "int a = r * 32 / 100;" in glyphs and "int t = imax(2, r / 8);" in glyphs
    assert "r * 30 / 100, imax(2, r / 7)" in glyphs
    assert "int a = r * 46 / 100;" in glyphs and "int t = imax(3, r / 5);" in glyphs

    # Native controller warning appears only while row item 16 is selected.
    detail = between(ui, "void draw_profile_detail(const UiModel &m)",
                     "void draw_profile_fabric_api(")
    item_pos = detail.index("int item = profile_detail_row_item(m.sel, &p);")
    warn_pos = detail.index(
        "if (profile_native_controller_available(&p) && item == 16) {")
    assert item_pos < warn_pos
    warn = detail[warn_pos:]
    assert "Native controller needs a controller mod (for example Legacy4J)." in warn
    assert "Without one, the PS4 pad will not work in game. Touchpad still opens the keyboard." in warn
    assert detail.count("Native controller needs a controller mod") == 1

    assert "pre-rasterized anti-aliased alpha masks" in notices
    assert "even whole-pixel stroke widths" in notices
    assert "python3 tests/ui_icons_aa_test.py" in makefile
    assert "tests/ui_icons_aa_test.py" in makefile
    print("ui_icons_aa_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"ui_icons_aa_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
