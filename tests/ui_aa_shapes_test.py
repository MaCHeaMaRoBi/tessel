#!/usr/bin/env python3
"""Source checks for anti-aliased circles/shapes and crisp repeated headers."""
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
    makefile = read("Makefile")

    # Analytic rounded-rectangle coverage drives fills, gradients and outlines;
    # the old integer stair-step corner helper is gone.
    assert "corner_inset" not in ui
    cov = between(ui, "static unsigned char round_rect_coverage(",
                  "static unsigned char circle_coverage(")
    assert "sqrtf(ax * ax + ay * ay)" in cov
    assert "const float sdf = outside + inside - (float)r;" in cov
    assert "const float cov = 0.5f - sdf;" in cov
    assert "SHAPE_MASK_MAX_R = 128" in ui

    corner = between(ui, "void draw_round_corner_mask(",
                     "void draw_round_stroke_corner_mask(")
    assert "round_rect_coverage(ox + xx, oy + yy, w, h, r)" in corner
    assert "draw_alpha_mask(mask, r, r, x + ox, y + oy, col);" in corner
    score = between(ui, "void draw_round_stroke_corner_mask(",
                    "void round_rect(")
    assert "round_rect_coverage(lx - t, ly - t, iw, ih, r2)" in score
    assert "mask[yy * r + xx] = oc > ic ? (unsigned char)(oc - ic) : 0;" in score
    assert "draw_alpha_mask(mask, r, r, x + ox, y + oy, col);" in score

    rr = between(ui, "void round_rect(int x, int y, int w, int h, int r, Color col)",
                 "void round_rect_vgrad(")
    assert rr.count("draw_round_corner_mask(") == 4
    assert "rect(x, y + r, w, h - 2 * r, col);" in rr
    assert "corner_inset" not in rr

    vg = between(ui, "void round_rect_vgrad(",
                 "// True outline (does not rely on the background colour).")
    assert vg.count("draw_alpha_mask(") == 4
    assert "round_rect_coverage(xx, i, w, h, r)" in vg
    assert "round_rect_coverage(w - r + xx, i, w, h, r)" in vg
    assert "for (int i = r; i < h - r; i++)" in vg

    sr = between(ui, "void stroke_round_rect(",
                 "void panel(int x, int y, int w, int h, int r, Color fill")
    assert sr.count("draw_round_stroke_corner_mask(") == 4
    assert "rect(x + r, y, w - 2 * r, t, col);" in sr
    assert "rect(x, y + r, t, h - 2 * r, col);" in sr

    # Every filled and stroked circle uses analytic coverage + alpha mask
    # instead of integer span/row loops.
    fc = between(ui, "void fill_circle(int cx, int cy, int r, Color col)",
                 "// Anti-aliased ring (outer radius r, thickness t)")
    assert "circle_coverage((float)r, d)" in fc
    assert "draw_alpha_mask(mask, n, n, cx - r, cy - r, col);" in fc
    audio = between(ui, "void draw_arc(int cx, int cy, int R, int thick, int offset, Color col,",
                    "void draw_backdrop_region(")
    assert "4 subpixel x positions" in ui[:ui.index("void draw_arc(")]
    assert "sqrt(rem)" in audio
    assert "draw_alpha_mask(col_mask, 1, n, x, a, col);" in audio
    assert "rect(x, fi0, 1, fi1 - fi0, col);" in audio
    assert "isqrt_i" not in ui
    assert "corner_inset" not in ui
    assert "isqrt_i" not in fc and "rect(" not in fc
    sc = between(ui, "void stroke_circle(int cx, int cy, int r, int t, Color col)",
                 "void line(int x0, int y0, int x1, int y1")
    assert "circle_coverage((float)r, d)" in sc
    assert "circle_coverage((float)ri, d)" in sc
    assert "oc > ic ? (unsigned char)(oc - ic) : 0" in sc
    assert "draw_alpha_mask(mask, n, n, cx - r, cy - r, col);" in sc
    assert "isqrt_i" not in sc and "rect(" not in sc
    # Controller glyph rings now use the same universal circle path.
    glyphs = between(ui, "void glyph_cross(", "static LucideIcon icon_for_action(")
    assert glyphs.count("stroke_circle(") == 4
    assert "stroke_circle_aa" not in ui

    # Header wordmark/subtitle are normal alpha-blended text; repeated frames
    # used to compound coverage because their backdrop was never repainted.
    dyn = between(ui, "inline void LauncherUI::draw_dynamic(",
                  "inline void LauncherUI::draw_loading(")
    rep = dyn.index("draw_backdrop_region(LEFT_X - 24, 16, 760, 132);")
    hdr = dyn.index("draw_header(m);")
    assert rep < hdr
    assert "repeated frames never compound glyph edge coverage" in dyn
    # Opaque panels directly over the static backdrop reset their AA corners
    # each frame too, preventing slow corner-edge buildup.
    corner_reset = between(ui, "void repaint_panel_corners(",
                           "// App icon mark:")
    assert corner_reset.count("draw_backdrop_region(") == 4
    header = between(ui, "void draw_header(const UiModel &m)",
                     "// ---- left column")
    assert header.index("repaint_panel_corners(px, 46, pw, 48, 24);") < \
           header.index("panel(px, 46, pw, 48, 24, surface_lo(), border(), 1);")
    shell = between(ui, "void panel_shell()",
                    "// ---- home")
    assert shell.index("repaint_panel_corners(RIGHT_X, PANEL_Y, RIGHT_W, PANEL_H, 28);") < \
           shell.index("panel(RIGHT_X, PANEL_Y, RIGHT_W, PANEL_H, 28, surface(), border(), 1);")
    footer = between(ui, "void draw_footer(const UiModel &m)",
                     "void draw_right_panel(const UiModel &m)")
    assert footer.index("repaint_panel_corners(LEFT_X, FOOTER_Y, FOOTER_W, FOOTER_H, 24);") < \
           footer.index("panel(LEFT_X, FOOTER_Y, FOOTER_W, FOOTER_H, 24, surface_lo(), border(), 1);")

    # Two-tone wordmark stays unchanged (normal text, no fake bold/scaling).
    word = between(ui, "void text_tessel_word(int x, int cy, int px)",
                   "static size_t utf8_prefix_within(")
    assert 'static const char prefix[] = "tes";' in word
    assert 'static const char suffix[] = "sel";' in word
    assert "theme_color(tessel_theme::wordmark_prefix)" in word
    assert "theme_color(tessel_theme::wordmark_suffix)" in word
    assert "x + text_w(prefix, px)" in word

    assert "python3 tests/ui_aa_shapes_test.py" in makefile
    assert "tests/ui_aa_shapes_test.py" in makefile
    print("ui_aa_shapes_test OK")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as exc:
        print(f"ui_aa_shapes_test FAILED: {exc}", file=sys.stderr)
        sys.exit(1)
